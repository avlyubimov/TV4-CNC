#include "can_link.h"
#include "heartbeat.h"
#include "rev12.h"
#include "driver/twai.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

enum { POLL_MS = 10, DISCARD_AFTER_MS = 50, WORKER_STACK_BYTES = 3072 };
static const char *const TAG = "can_link";
typedef struct {
    tv4_can_heartbeat link;
    diag_can_snapshot diagnostics;
} can_snapshot;
static StaticQueue_t queue_state;
static uint8_t queue_storage[sizeof(can_snapshot)];
static QueueHandle_t snapshot_queue;

static uint32_t clock_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

#if CONFIG_TV4_CL57_BENCH
#include "cl57_link.inc"
#endif

static void copy_driver_diagnostics(diag_can_snapshot *snapshot, const twai_status_info_t *status)
{
    switch (status->state) {
    case TWAI_STATE_RUNNING: snapshot->state = DIAG_CAN_RUNNING; break;
    case TWAI_STATE_STOPPED: snapshot->state = DIAG_CAN_STOPPED; break;
    case TWAI_STATE_BUS_OFF: snapshot->state = DIAG_CAN_BUS_OFF; break;
    case TWAI_STATE_RECOVERING: snapshot->state = DIAG_CAN_RECOVERING; break;
    default: snapshot->state = DIAG_CAN_UNAVAILABLE; break;
    }
    snapshot->bus_errors = status->bus_error_count;
    snapshot->rx_errors = status->rx_error_counter;
    snapshot->rx_missed = status->rx_missed_count;
    snapshot->rx_overruns = status->rx_overrun_count;
}

static void worker(void *unused)
{
    (void)unused;
    can_snapshot snapshot = {0};
    tv4_can_heartbeat *link = &snapshot.link;
    uint32_t previous_poll = clock_ms();
    uint32_t dropped = 0, overrun = 0;
    bool had_link = false;
    for (;;) {
        uint32_t now = clock_ms();
        twai_status_info_t status;
        bool driver_available = twai_get_status_info(&status) == ESP_OK;
        if (driver_available)
            copy_driver_diagnostics(&snapshot.diagnostics, &status);
        else
            snapshot.diagnostics.state = DIAG_CAN_UNAVAILABLE;
        if (!driver_available) {
            *link = (tv4_can_heartbeat){0};
        } else if (status.state != TWAI_STATE_RUNNING) {
            *link = (tv4_can_heartbeat){0};
            if (status.state == TWAI_STATE_BUS_OFF)
                (void)twai_initiate_recovery();
            else if (status.state == TWAI_STATE_STOPPED)
                (void)twai_start();
        } else if (now - previous_poll >= DISCARD_AFTER_MS || status.msgs_to_rx >
#if CONFIG_TV4_CL57_BENCH
                   2 ||
#else
                   1 ||
#endif
                   status.rx_missed_count != dropped || status.rx_overrun_count != overrun) {
            /* Legacy TWAI frames have no receive timestamp. Discard buffered
             * frames after a scheduling stall or RX overflow, never re-age them. */
            *link = (tv4_can_heartbeat){0};
            (void)twai_clear_receive_queue();
            dropped = status.rx_missed_count;
            overrun = status.rx_overrun_count;
        } else {
            twai_message_t frame;
#if CONFIG_TV4_CL57_BENCH
            for(unsigned n=0;n<status.msgs_to_rx;n++) {
                if(twai_receive(&frame,0)!=ESP_OK || frame.extd || frame.rtr) {
                    *link=(tv4_can_heartbeat){0};
                    break;
                }
                if(frame.identifier==CL57_STATUS_ID) {
                    bench_receive(&frame,now);
                    continue;
                }
                if(frame.identifier!=TV4_CAN_HEARTBEAT_ID)continue;
#else
            if (twai_receive(&frame, 0) == ESP_OK &&
                !frame.extd && !frame.rtr && frame.identifier == TV4_CAN_HEARTBEAT_ID) {
#endif
                if (tv4_can_heartbeat_valid(frame.data, frame.data_length_code)) {
                    diag_increment(&snapshot.diagnostics.heartbeat_frames);
                    tv4_can_heartbeat_observe(link, frame.data[1], now);
                } else {
                    diag_increment(&snapshot.diagnostics.invalid_frames);
                    *link = (tv4_can_heartbeat){0};
                }
            }
        }
        /* Clear expired state even with no traffic, so a clock wrap cannot
         * make a heartbeat from a previous 49-day interval current again. */
        if (link->seen && now - link->last_ms >= TV4_CAN_HEARTBEAT_TIMEOUT_MS)
            *link = (tv4_can_heartbeat){0};
        xQueueOverwrite(snapshot_queue, &snapshot);
        bool online = tv4_can_heartbeat_online(link, now);
#if CONFIG_TV4_CL57_BENCH
        bench_worker_send(online);
#endif
        if (online != had_link) {
            ESP_LOGI(TAG, "F407 heartbeat %s", online ? "up" : "lost");
            had_link = online;
        }
        previous_poll = now;
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

bool tv4_hmi_can_start(void)
{
#if CONFIG_TV4_CL57_BENCH
    reports=xQueueCreateStatic(1,sizeof(cl57_observation),report_storage,&report_state);
    replies=xQueueCreateStatic(1,sizeof(cl57_reply),reply_storage,&reply_state);
    if(!reports || !replies)return false;
#endif
    /* Both configurations have no driver TX queue. Only the bench can send data. */
    twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(20, 19, TWAI_MODE_NORMAL);
    general.tx_queue_len = 0;
    general.rx_queue_len = 4;
    const twai_timing_config_t timing = {
        .clk_src = TWAI_CLK_SRC_DEFAULT,
        .quanta_resolution_hz = TV4_CAN_QUANTA_HZ,
        .tseg_1 = TV4_CAN_TSEG1, .tseg_2 = TV4_CAN_TSEG2, .sjw = TV4_CAN_SJW,
    };
    const twai_filter_config_t filter = {
        .acceptance_code = (uint32_t)TV4_CAN_HEARTBEAT_ID << 21,
#if CONFIG_TV4_CL57_BENCH
        .acceptance_mask = ~(0x7ffu << 21) | ((TV4_CAN_HEARTBEAT_ID ^ (uint32_t)CL57_STATUS_ID) << 21),
#else
        .acceptance_mask = ~(0x7ffu << 21),
#endif
        .single_filter = true,
    };
    if (twai_driver_install(&general, &timing, &filter) != ESP_OK)
        return false;

    bool mapped = board_rev12_select_can(true) == ESP_OK;
    bool started = mapped && twai_start() == ESP_OK;
    if (started) {
        snapshot_queue = xQueueCreateStatic(1, sizeof(can_snapshot),
                                            queue_storage, &queue_state);
        if (snapshot_queue && xTaskCreate(worker, "can_link", WORKER_STACK_BYTES,
                                          NULL, 4, NULL) == pdPASS)
            return true;
        (void)twai_stop();
    }
    if (board_rev12_select_can(false) != ESP_OK)
        ESP_LOGE(TAG, "USB/CAN selector did not return to USB");
    (void)twai_driver_uninstall();
    snapshot_queue = NULL;
    return false;
}

bool tv4_hmi_can_online(void)
{
    can_snapshot snapshot;
    return snapshot_queue && xQueuePeek(snapshot_queue, &snapshot, 0) == pdTRUE &&
           tv4_can_heartbeat_online(&snapshot.link, clock_ms());
}

diag_can_snapshot tv4_hmi_can_diagnostics(void)
{
    can_snapshot snapshot;
    if (snapshot_queue && xQueuePeek(snapshot_queue, &snapshot, 0) == pdTRUE)
        return snapshot.diagnostics;
    return (diag_can_snapshot){.state = DIAG_CAN_UNAVAILABLE};
}
