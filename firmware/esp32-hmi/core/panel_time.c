#include "panel_time.h"
#include <string.h>

#define UTC_FIRST UINT64_C(1704067200) /* 2024-01-01 */
#define UTC_END UINT64_C(4102444800)   /* 2100-01-01 */
#define NTP_EPOCH UINT64_C(2208988800)
#define HOLDOVER_SECONDS UINT64_C(86400)

static bool supported_utc(uint64_t seconds) {
    return seconds >= UTC_FIRST && seconds < UTC_END;
}

uint64_t panel_time_from_reply(const uint8_t *packet, size_t length,
                               const uint8_t token[TV4_NTP_TOKEN_SIZE]) {
    if (length != TV4_NTP_PACKET_SIZE) return 0;
    unsigned version = (packet[0] >> 3) & 7u;
    if ((packet[0] >> 6) == 3 || (packet[0] & 7u) != 4 ||
        (version != 3 && version != 4) || packet[1] == 0 || packet[1] > 15 ||
        memcmp(packet + 24, token, TV4_NTP_TOKEN_SIZE) != 0) return 0;

    const uint8_t zero[TV4_NTP_TOKEN_SIZE] = {0};
    if (memcmp(packet + 32, zero, sizeof(zero)) == 0 ||
        memcmp(packet + 40, zero, sizeof(zero)) == 0) return 0;

    uint64_t seconds = ((uint32_t)packet[40] << 24) | ((uint32_t)packet[41] << 16) |
                       ((uint32_t)packet[42] << 8) | packet[43];
    /* The supported range spans the 2036 wrap and fits in one NTP era. */
    if (seconds < NTP_EPOCH + UTC_FIRST) seconds += UINT64_C(1) << 32;
    seconds -= NTP_EPOCH;
    return supported_utc(seconds) ? seconds : 0;
}

uint64_t panel_time_at(panel_time_sample_t sample, uint64_t uptime_seconds) {
    if (!supported_utc(sample.utc_seconds) || uptime_seconds < sample.uptime_seconds) return 0;
    uint64_t elapsed = uptime_seconds - sample.uptime_seconds;
    if (elapsed >= HOLDOVER_SECONDS || !supported_utc(sample.utc_seconds + elapsed)) return 0;
    return sample.utc_seconds + elapsed;
}

bool panel_time_almaty(uint64_t utc_seconds, struct tm *local) {
    if (!supported_utc(utc_seconds)) return false;
    /* Kazakhstan unified civil time at UTC+05:00 in March 2024. */
    time_t shifted = (time_t)(utc_seconds + 5u * 3600u);
    return gmtime_r(&shifted, local) != NULL;
}
