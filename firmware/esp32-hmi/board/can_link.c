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
static StaticQueue_t queue_state;
static uint8_t queue_storage[sizeof(tv4_can_heartbeat)];
static QueueHandle_t snapshot_queue;

static uint32_t clock_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void worker(void *unused)
{
    (void)unused;
    tv4_can_heartbeat link = {0};
    uint32_t previous_poll = clock_ms();
    uint32_t dropped = 0, overrun = 0;
    bool had_link = false;
    for (;;) {
        uint32_t now = clock_ms();
        twai_status_info_t status;
        if (twai_get_status_info(&status) != ESP_OK) {
            link = (tv4_can_heartbeat){0};
        } else if (status.state != TWAI_STATE_RUNNING) {
            link = (tv4_can_heartbeat){0};
            if (status.state == TWAI_STATE_BUS_OFF)
                (void)twai_initiate_recovery();
            else if (status.state == TWAI_STATE_STOPPED)
                (void)twai_start();
        } else if (now - previous_poll >= DISCARD_AFTER_MS || status.msgs_to_rx > 1 ||
                   status.rx_missed_count != dropped || status.rx_overrun_count != overrun) {
            /* Legacy TWAI frames have no receive timestamp. Discard buffered
             * frames after a scheduling stall or RX overflow, never re-age them. */
            link = (tv4_can_heartbeat){0};
            (void)twai_clear_receive_queue();
            dropped = status.rx_missed_count;
            overrun = status.rx_overrun_count;
        } else {
            twai_message_t frame;
            if (twai_receive(&frame, 0) == ESP_OK &&
                !frame.extd && !frame.rtr && frame.identifier == TV4_CAN_HEARTBEAT_ID) {
                if (tv4_can_heartbeat_valid(frame.data, frame.data_length_code))
                    tv4_can_heartbeat_observe(&link, frame.data[1], now);
                else
                    link = (tv4_can_heartbeat){0};
            }
        }
        /* Clear expired state even with no traffic, so a clock wrap cannot
         * make a heartbeat from a previous 49-day interval current again. */
        if (link.seen && now - link.last_ms >= TV4_CAN_HEARTBEAT_TIMEOUT_MS)
            link = (tv4_can_heartbeat){0};
        xQueueOverwrite(snapshot_queue, &link);
        bool online = tv4_can_heartbeat_online(&link, now);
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
    /* Normal mode permits ACK, but there is no data transmit path or TX queue. */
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
        .acceptance_mask = ~(0x7ffu << 21),
        .single_filter = true,
    };
    if (twai_driver_install(&general, &timing, &filter) != ESP_OK)
        return false;

    bool mapped = board_rev12_select_can(true) == ESP_OK;
    bool started = mapped && twai_start() == ESP_OK;
    if (started) {
        snapshot_queue = xQueueCreateStatic(1, sizeof(tv4_can_heartbeat),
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
    tv4_can_heartbeat link;
    return snapshot_queue && xQueuePeek(snapshot_queue, &link, 0) == pdTRUE &&
           tv4_can_heartbeat_online(&link, clock_ms());
}
