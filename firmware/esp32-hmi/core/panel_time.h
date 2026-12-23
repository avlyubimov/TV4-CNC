#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

enum { TV4_NTP_PACKET_SIZE = 48, TV4_NTP_TOKEN_SIZE = 8 };

typedef struct {
    uint64_t utc_seconds;
    uint64_t uptime_seconds;
} panel_time_sample_t;

/* Display-only UTC input. Zero represents unavailable time. */
uint64_t panel_time_from_reply(const uint8_t *packet, size_t length,
                               const uint8_t token[TV4_NTP_TOKEN_SIZE]);
uint64_t panel_time_at(panel_time_sample_t sample, uint64_t uptime_seconds);
bool panel_time_almaty(uint64_t utc_seconds, struct tm *local);
