#ifndef TV4_CAN_HEARTBEAT_H
#define TV4_CAN_HEARTBEAT_H

#include <stdbool.h>
#include <stdint.h>

/* Isolated Rev 1.2 / F407VG link. These are diagnostic parameters, not a command ABI. */
enum {
    TV4_CAN_HEARTBEAT_ID = 0x6e0,
    TV4_CAN_HEARTBEAT_SIZE = 4,
    TV4_CAN_HEARTBEAT_VERSION = 1,
    TV4_CAN_HEARTBEAT_PERIOD_MS = 100,
    TV4_CAN_HEARTBEAT_TIMEOUT_MS = 500,
    TV4_CAN_HEARTBEAT_BITRATE = 500000,
    TV4_CAN_TSEG1 = 13,
    TV4_CAN_TSEG2 = 2,
    TV4_CAN_SJW = 1,
    TV4_CAN_QUANTA_HZ = TV4_CAN_HEARTBEAT_BITRATE * (1 + TV4_CAN_TSEG1 + TV4_CAN_TSEG2),
};

static inline bool tv4_can_heartbeat_valid(const uint8_t *bytes, unsigned size)
{
    return bytes && size == TV4_CAN_HEARTBEAT_SIZE &&
           bytes[0] == TV4_CAN_HEARTBEAT_VERSION && bytes[2] == 0 && bytes[3] == 0;
}

typedef struct {
    uint32_t last_ms;
    uint8_t sequence;
    bool seen;
    bool confirmed;
} tv4_can_heartbeat;

static inline bool tv4_can_heartbeat_online(const tv4_can_heartbeat *link, uint32_t now_ms)
{
    return link->confirmed && now_ms - link->last_ms < TV4_CAN_HEARTBEAT_TIMEOUT_MS;
}

static inline void tv4_can_heartbeat_observe(tv4_can_heartbeat *link, uint8_t sequence,
                                              uint32_t now_ms)
{
    bool fresh = link->seen && now_ms - link->last_ms < TV4_CAN_HEARTBEAT_TIMEOUT_MS;
    uint8_t delta = (uint8_t)(sequence - link->sequence);
    if (fresh && delta == 0)
        return; /* Duplicate traffic cannot extend the deadline. */
    link->confirmed = fresh && delta == 1;
    link->sequence = sequence;
    link->last_ms = now_ms;
    link->seen = true;
}

#endif
