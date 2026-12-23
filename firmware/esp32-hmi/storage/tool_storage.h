#pragma once

#include "tools.h"

typedef enum {
    TOOL_STORE_LOADED, TOOL_STORE_EMPTY, TOOL_STORE_INVALID,
    TOOL_STORE_SAVED, TOOL_STORE_WRITE_FAILED,
} tool_store_status;

typedef struct {
    tool_store_status status;
    tools_t tools;
} tool_store_result;

/* LVGL owner only. NVS operations run in a separate task. */
bool tool_storage_start(void);
bool tool_storage_submit(const tools_t *tools);
bool tool_storage_poll(tool_store_result *result);
