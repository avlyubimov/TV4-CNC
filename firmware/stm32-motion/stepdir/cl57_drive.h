#pragma once
#include "../../../protocol/can/cl57.h"
typedef struct {
    cl57_status status;
    uint32_t last_rx, last_tick, idle_since, dir_since, armed_since;
    uint16_t target, ramp;
    uint8_t sequence;
    bool pending_reverse;
} cl57_drive;

void cl57_init(cl57_drive *d,uint16_t ticket,uint32_t now);
void cl57_trip(cl57_drive *d);
void cl57_tick(cl57_drive *d,uint32_t now);
void cl57_receive(cl57_drive *d,const cl57_command *cmd,uint32_t now);
