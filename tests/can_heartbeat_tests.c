#include <assert.h>
#include <stddef.h>
#include "heartbeat.h"

int main(void)
{
    uint8_t frame[] = {1, 42, 0, 0};
    assert(tv4_can_heartbeat_valid(frame, sizeof(frame)));
    assert(!tv4_can_heartbeat_valid(frame, 3));
    assert(!tv4_can_heartbeat_valid(NULL, 4));
    frame[2] = 1;
    assert(!tv4_can_heartbeat_valid(frame, sizeof(frame)));
    frame[2] = 0;
    frame[0] = 2;
    assert(!tv4_can_heartbeat_valid(frame, sizeof(frame)));

    tv4_can_heartbeat link = {0};
    assert(!tv4_can_heartbeat_online(&link, 0));
    tv4_can_heartbeat_observe(&link, 254, 100);
    assert(!tv4_can_heartbeat_online(&link, 100));
    tv4_can_heartbeat_observe(&link, 255, 200);
    tv4_can_heartbeat_observe(&link, 0, 300);
    assert(tv4_can_heartbeat_online(&link, 300));
    tv4_can_heartbeat_observe(&link, 0, 700);
    assert(tv4_can_heartbeat_online(&link, 799));
    assert(!tv4_can_heartbeat_online(&link, 800));

    tv4_can_heartbeat_observe(&link, 1, 800);
    assert(!tv4_can_heartbeat_online(&link, 800));
    tv4_can_heartbeat_observe(&link, 2, 900);
    assert(tv4_can_heartbeat_online(&link, 900));
    tv4_can_heartbeat_observe(&link, 4, 1000);
    assert(!tv4_can_heartbeat_online(&link, 1000));
    tv4_can_heartbeat_observe(&link, 5, 1100);
    assert(tv4_can_heartbeat_online(&link, 1100));

    link = (tv4_can_heartbeat){0};
    tv4_can_heartbeat_observe(&link, 9, UINT32_MAX - 150);
    tv4_can_heartbeat_observe(&link, 10, UINT32_MAX - 50);
    assert(tv4_can_heartbeat_online(&link, 448));
    assert(!tv4_can_heartbeat_online(&link, 449));
    return 0;
}
