#include "tool_record.h"

static void put_word(uint8_t *bytes, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        bytes[i] = (uint8_t)(value >> (8 * i));
}

static int32_t get_word(const uint8_t *bytes)
{
    uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i)
        value |= (uint32_t)bytes[i] << (8 * i);
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

bool tool_record_write(const tools_t *tools, uint8_t out[TOOL_RECORD_SIZE])
{
    if (!tools || !out || tools->active >= TOOL_COUNT)
        return false;
    for (unsigned i = 0; i < TOOL_COUNT; ++i)
        if (!tools_geometry_valid(&tools->geometry[i]))
            return false;

    put_word(out, 1);
    put_word(out + 4, tools->active);
    for (unsigned i = 0; i < TOOL_COUNT; ++i) {
        uint8_t *row = out + 8 + 12 * i;
        const tool_geometry_t *g = &tools->geometry[i];
        put_word(row, (uint32_t)g->x_um);
        put_word(row + 4, (uint32_t)g->z_um);
        put_word(row + 8, (uint32_t)g->radius_um);
    }
    return true;
}

bool tool_record_read(const uint8_t *bytes, size_t size, tools_t *tools)
{
    if (!bytes || !tools || size != TOOL_RECORD_SIZE || get_word(bytes) != 1)
        return false;
    unsigned active = (unsigned)get_word(bytes + 4);
    if (active >= TOOL_COUNT)
        return false;

    tools_t loaded = {.active = active};
    for (unsigned i = 0; i < TOOL_COUNT; ++i) {
        const uint8_t *row = bytes + 8 + 12 * i;
        loaded.geometry[i] = (tool_geometry_t){
            .x_um = get_word(row), .z_um = get_word(row + 4), .radius_um = get_word(row + 8),
        };
        if (!tools_geometry_valid(&loaded.geometry[i]))
            return false;
    }
    *tools = loaded;
    return true;
}
