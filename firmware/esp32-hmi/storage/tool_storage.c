#include "tool_storage.h"

#ifdef ESP_PLATFORM
#include "tool_record.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <string.h>

typedef struct {
    uint8_t bytes[TOOL_RECORD_SIZE];
} packed_tools;

static const char *const tag = "tool_storage";
static const char *const name = "tv4_tools";
static const char *const key = "table";
static QueueHandle_t requests;
static QueueHandle_t results;

static esp_err_t read_record(packed_tools *stored, tool_store_result *result)
{
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK)
        return err;
    nvs_handle_t handle;
    err = nvs_open(name, NVS_READONLY, &handle);
    if (err == ESP_OK) {
        size_t size = sizeof(stored->bytes);
        err = nvs_get_blob(handle, key, stored->bytes, &size);
        nvs_close(handle);
        if (err == ESP_OK) {
            if (!tool_record_read(stored->bytes, size, &result->tools))
                return ESP_ERR_INVALID_STATE;
            result->status = TOOL_STORE_LOADED;
        }
    }
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        result->status = TOOL_STORE_EMPTY;
        return ESP_OK;
    }
    return err;
}

static esp_err_t write_record(const packed_tools *record)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(name, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_blob(handle, key, record->bytes, sizeof(record->bytes));
        if (err == ESP_OK)
            err = nvs_commit(handle);
        nvs_close(handle);
    }
    return err;
}

static void worker(void *arg)
{
    (void)arg;
    tool_store_result result = {.status = TOOL_STORE_INVALID};
    packed_tools stored;
    esp_err_t err = read_record(&stored, &result);
    xQueueOverwrite(results, &result);
    if (err != ESP_OK) {
        ESP_LOGW(tag, "Tool table unavailable: %s", esp_err_to_name(err));
        vTaskDelete(NULL);
        return;
    }

    bool have_stored = result.status == TOOL_STORE_LOADED;
    for (;;) {
        packed_tools request;
        if (xQueueReceive(requests, &request, portMAX_DELAY) != pdTRUE)
            continue;
        bool same = have_stored && memcmp(request.bytes, stored.bytes, sizeof(request.bytes)) == 0;
        err = same ? ESP_OK : write_record(&request);
        have_stored = err == ESP_OK;
        if (have_stored)
            stored = request;
        else
            ESP_LOGW(tag, "Tool table was not committed: %s", esp_err_to_name(err));
        result = (tool_store_result){.status = have_stored ? TOOL_STORE_SAVED : TOOL_STORE_WRITE_FAILED};
        xQueueOverwrite(results, &result);
    }
}

bool tool_storage_start(void)
{
    if (results)
        return false;
    requests = xQueueCreate(1, sizeof(packed_tools));
    results = xQueueCreate(1, sizeof(tool_store_result));
    if (requests && results && xTaskCreate(worker, "tools_nvs", 4096, NULL, 1, NULL) == pdPASS)
        return true;
    if (requests)
        vQueueDelete(requests);
    if (results)
        vQueueDelete(results);
    requests = results = NULL;
    return false;
}

bool tool_storage_submit(const tools_t *tools)
{
    packed_tools record;
    return requests && tool_record_write(tools, record.bytes) &&
           xQueueSend(requests, &record, 0) == pdTRUE;
}

bool tool_storage_poll(tool_store_result *result)
{
    return results && result && xQueueReceive(results, result, 0) == pdTRUE;
}

#else
/* The host renderer uses RAM and never touches the user's tool data. */
bool tool_storage_start(void) { return false; }
bool tool_storage_submit(const tools_t *tools) { (void)tools; return false; }
bool tool_storage_poll(tool_store_result *result) { (void)result; return false; }
#endif
