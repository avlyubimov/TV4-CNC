#include "program_storage.h"

#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif

#if defined(ESP_PLATFORM) && CONFIG_TV4_PROGRAM_SD
#include "rev12.h"
#include "driver/spi_master.h"
#include "driver/sdspi_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <string.h>

static const char *const tag = "program_sd";
static const char *const mount_path = "/tv4-sd";
static QueueHandle_t mailbox;
static program_request pending;
static bool busy; /* LVGL owner only. */
static bool cleanup_failed; /* Only the single worker uses this, before publishing its result. */

/* Supply initial clocks with the expander-managed card select inactive.
 * SPI2 belongs to this reader for the duration of an operation. */
static esp_err_t idle_clocks(void)
{
    const spi_device_interface_config_t options = {
        .clock_speed_hz = 400000, .spics_io_num = -1, .queue_size = 1,
    };
    spi_device_handle_t device;
    esp_err_t err = spi_bus_add_device(SPI2_HOST, &options, &device);
    if (err != ESP_OK)
        return err;
    _Alignas(4) uint8_t ones[12];
    memset(ones, 0xff, sizeof(ones));
    spi_transaction_t clocks = {.length = 80, .tx_buffer = ones};
    err = spi_device_polling_transmit(device, &clocks);
    esp_err_t removed = spi_bus_remove_device(device);
    return err == ESP_OK ? removed : err;
}

static void read_card(const program_request *request, program_result *result)
{
    *result = (program_result){.kind = request->kind, .status = PROGRAM_CARD_ERROR};
    if (cleanup_failed) {
        result->status = PROGRAM_RESTART_REQUIRED;
        return;
    }

    spi_bus_config_t bus = {
        .mosi_io_num = 11, .sclk_io_num = 12, .miso_io_num = 13,
        .quadwp_io_num = -1, .quadhd_io_num = -1,
        .data4_io_num = -1, .data5_io_num = -1, .data6_io_num = -1, .data7_io_num = -1,
    };
    esp_err_t err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK)
        return;

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI2_HOST;
    host.max_freq_khz = 4000;
    host.command_timeout_ms = 500;
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = SPI2_HOST;
    slot.gpio_cs = SDSPI_SLOT_NO_CS;
    const esp_vfs_fat_mount_config_t mount = {.format_if_mount_failed = false, .max_files = 1};
    sdmmc_card_t *card = NULL;
    err = board_rev12_select_sd(false);
    if (err == ESP_OK)
        err = idle_clocks();
    if (err == ESP_OK)
        err = board_rev12_select_sd(true);
    if (err == ESP_OK)
        err = esp_vfs_fat_sdspi_mount(mount_path, &host, &slot, &mount, &card);
    if (err == ESP_OK) {
        program_read_files(mount_path, request, result);
        /* CSD is available until unmount. Avoid scanning the FAT for free clusters. */
        if (result->kind == PROGRAM_LIST && result->status == PROGRAM_OK &&
            card && card->csd.capacity > 0 && card->csd.sector_size > 0)
            result->list.card_bytes = (uint64_t)card->csd.capacity * (uint64_t)card->csd.sector_size;
    } else
        ESP_LOGW(tag, "Card read unavailable: %s", esp_err_to_name(err));

    esp_err_t unmount = card ? esp_vfs_fat_sdcard_unmount(mount_path, card) : ESP_OK;
    esp_err_t deselect = board_rev12_select_sd(false);
    esp_err_t release = spi_bus_free(SPI2_HOST);
    if (unmount != ESP_OK || deselect != ESP_OK || release != ESP_OK) {
        cleanup_failed = true;
        result->status = PROGRAM_RESTART_REQUIRED;
        ESP_LOGE(tag, "Card cleanup: unmount=%s deselect=%s SPI=%s",
                 esp_err_to_name(unmount), esp_err_to_name(deselect), esp_err_to_name(release));
    }
}

static void worker(void *arg)
{
    (void)arg;
    program_result result;
    read_card(&pending, &result);
    xQueueOverwrite(mailbox, &result);
    vTaskDelete(NULL);
}

bool program_storage_available(void) { return true; }

bool program_storage_request(const program_request *request)
{
    if (!request || busy)
        return false;
    if (!mailbox)
        mailbox = xQueueCreate(1, sizeof(program_result));
    if (!mailbox)
        return false;
    pending = *request;
    busy = xTaskCreate(worker, "program_sd", 6144, NULL, 1, NULL) == pdPASS;
    return busy;
}

bool program_storage_poll(program_result *result)
{
    if (!mailbox || !result || xQueueReceive(mailbox, result, 0) != pdTRUE)
        return false;
    busy = false;
    return true;
}
#else
bool program_storage_available(void) { return false; }
bool program_storage_request(const program_request *request) { (void)request; return false; }
bool program_storage_poll(program_result *result) { (void)result; return false; }
#endif
