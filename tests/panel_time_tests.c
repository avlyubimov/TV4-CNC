#include "panel_time.h"
#include <assert.h>
#include <string.h>

static void server_reply(uint8_t packet[TV4_NTP_PACKET_SIZE],
                         const uint8_t token[TV4_NTP_TOKEN_SIZE], uint64_t utc) {
    memset(packet, 0, TV4_NTP_PACKET_SIZE);
    packet[0] = 0x24; /* Version 4, server mode. */
    packet[1] = 2;
    memcpy(packet + 24, token, TV4_NTP_TOKEN_SIZE);
    uint32_t seconds = (uint32_t)(utc + UINT64_C(2208988800));
    for (unsigned i = 0; i < 4; i++) {
        packet[32 + i] = packet[40 + i] = (uint8_t)(seconds >> (24 - i * 8));
    }
    packet[36] = packet[44] = 1; /* Nonzero fraction at the era boundary. */
}

int main(void) {
    const uint8_t nonce[TV4_NTP_TOKEN_SIZE] = {0xd1, 0x2a, 3, 4, 5, 6, 7, 8};
    uint8_t packet[TV4_NTP_PACKET_SIZE];
    const uint64_t midnight_almaty = UINT64_C(1798052400); /* 2026-12-23 19:00 UTC. */
    server_reply(packet, nonce, midnight_almaty);
    assert(panel_time_from_reply(packet, sizeof(packet), nonce) == midnight_almaty);
    assert(!panel_time_from_reply(packet, sizeof(packet) - 1, nonce));
    packet[24] ^= 1;
    assert(!panel_time_from_reply(packet, sizeof(packet), nonce));
    packet[24] ^= 1;
    packet[0] = 0xe4;
    assert(!panel_time_from_reply(packet, sizeof(packet), nonce));
    packet[0] = 0x23;
    assert(!panel_time_from_reply(packet, sizeof(packet), nonce));
    packet[0] = 0x14;
    assert(!panel_time_from_reply(packet, sizeof(packet), nonce));
    packet[0] = 0x24;
    packet[1] = 0; /* Kiss-of-death. */
    assert(!panel_time_from_reply(packet, sizeof(packet), nonce));
    packet[1] = 16;
    assert(!panel_time_from_reply(packet, sizeof(packet), nonce));
    packet[1] = 2;
    memset(packet + 40, 0, TV4_NTP_TOKEN_SIZE);
    assert(!panel_time_from_reply(packet, sizeof(packet), nonce));
    server_reply(packet, nonce, UINT64_C(1672531200)); /* Before 2024. */
    assert(!panel_time_from_reply(packet, sizeof(packet), nonce));
    server_reply(packet, nonce, UINT64_C(2085978496)); /* NTP era wrap. */
    assert(panel_time_from_reply(packet, sizeof(packet), nonce) == UINT64_C(2085978496));

    assert(!panel_time_at((panel_time_sample_t){0}, 1000));
    panel_time_sample_t sample = {.utc_seconds = midnight_almaty - 1, .uptime_seconds = 100};
    assert(panel_time_at(sample, 101) == midnight_almaty);
    assert(!panel_time_at(sample, 99));
    assert(!panel_time_at(sample, sample.uptime_seconds + 86400));
    assert(!panel_time_at(sample, UINT64_MAX));

    struct tm almaty;
    assert(panel_time_almaty(midnight_almaty - 1, &almaty));
    assert(almaty.tm_mday == 23 && almaty.tm_hour == 23 && almaty.tm_min == 59);
    assert(panel_time_almaty(midnight_almaty, &almaty));
    assert(almaty.tm_year == 126 && almaty.tm_mon == 11 && almaty.tm_mday == 24);
    assert(almaty.tm_hour == 0 && almaty.tm_min == 0);
    assert(!panel_time_almaty(0, &almaty));
    return 0;
}
