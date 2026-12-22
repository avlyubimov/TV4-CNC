#pragma once

#include "program_files.h"

/* LVGL owner. Mount, directory and file I/O occur only in the worker. */
bool program_storage_available(void);
bool program_storage_request(const program_request *request);
bool program_storage_poll(program_result *result);
