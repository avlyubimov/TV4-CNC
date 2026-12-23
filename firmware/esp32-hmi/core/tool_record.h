#pragma once

#include <stddef.h>
#include "tools.h"

/* V1 is fourteen 32-bit little-endian words. Runtime revision is never saved. */
enum { TOOL_RECORD_SIZE = (2 + 3 * TOOL_COUNT) * 4 };
bool tool_record_write(const tools_t *tools, uint8_t out[TOOL_RECORD_SIZE]);
bool tool_record_read(const uint8_t *bytes, size_t size, tools_t *tools);
