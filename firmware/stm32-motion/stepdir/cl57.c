#include "cl57_drive.h"

enum { DIR_GUARD_MS=5, RAMP_HZ_PER_MS=1 };

void cl57_init(cl57_drive *d,uint16_t ticket,uint32_t now)
{
    *d=(cl57_drive){.status={.ticket=ticket},.target=CL57_DEFAULT_HZ,
        .last_tick=now,.idle_since=now,.dir_since=now};
}

void cl57_trip(cl57_drive *d)
{
    if(d->status.phase!=CL57_SYNC)++d->status.ticket;
    d->status.phase=CL57_SYNC;
    d->pending_reverse=d->status.reverse;
    d->ramp=0;
}

void cl57_tick(cl57_drive *d,uint32_t now)
{
    uint32_t dt=now-d->last_tick;
    d->last_tick=now;
    if(dt>10 || (d->status.phase!=CL57_SYNC && now-d->last_rx>=CL57_LEASE_MS)) {
        cl57_trip(d);
        return;
    }
    if(d->status.phase==CL57_ARMED && now-d->armed_since>=5000u)
        d->status.phase=CL57_IDLE;
    if(d->status.timer)d->idle_since=now;
    if(d->status.phase==CL57_DIR_WAIT) {
        if(!d->status.timer && now-d->idle_since>=DIR_GUARD_MS) {
            d->status.reverse=d->pending_reverse;
            d->dir_since=now;
            d->status.phase=CL57_IDLE;
        }
        return;
    }
    if(d->status.phase!=CL57_RUN && d->status.phase!=CL57_BRAKING)return;
    unsigned step=dt*RAMP_HZ_PER_MS;
    unsigned target=d->status.phase==CL57_RUN?d->target:CL57_MIN_HZ;
    if(d->ramp<target)
        d->ramp=(uint16_t)(target-d->ramp<step?target:d->ramp+step);
    else if(d->ramp>target)
        d->ramp=(uint16_t)(d->ramp-target<step?target:d->ramp-step);
    else if(d->status.phase==CL57_BRAKING && d->status.hz<=CL57_MIN_HZ) {
        d->ramp=0;
        d->status.phase=CL57_DIR_WAIT;
    }
}

/* One accepted intent per fresh challenge. A repeated CAN frame never
 * renews the lease. STOP is unconditional and clears any delayed reversal. */
void cl57_receive(cl57_drive *d,const cl57_command *c,uint32_t now)
{
    if(c->hz<CL57_MIN_HZ || c->hz>CL57_MAX_HZ) {
        cl57_trip(d);
        return;
    }
    if(c->op==CL57_STOP) {
        cl57_trip(d);
        d->status.phase=CL57_IDLE;
    } else {
        if(c->ticket!=d->status.ticket || c->sequence!=(uint8_t)(d->sequence+1u) ||
           now-d->last_rx>=CL57_LEASE_MS ||
           d->status.phase==CL57_SYNC) {
            cl57_trip(d);
            return;
        }
        switch(c->op) {
        case CL57_KEEP: break;
        case CL57_ARM:
            if(d->status.phase!=CL57_IDLE || d->status.timer || now-d->dir_since<DIR_GUARD_MS)
                goto reject;
            d->armed_since=now;
            d->status.phase=CL57_ARMED;
            break;
        case CL57_START:
            if(d->status.phase!=CL57_ARMED || d->status.timer || now-d->dir_since<DIR_GUARD_MS)
                goto reject;
            d->status.phase=CL57_RUN;
            d->ramp=CL57_MIN_HZ;
            break;
        case CL57_FORWARD:
        case CL57_REVERSE:
            d->pending_reverse=c->op==CL57_REVERSE;
            if(d->pending_reverse!=d->status.reverse) {
                d->status.phase=d->ramp?CL57_BRAKING:CL57_DIR_WAIT;
                d->idle_since=now;
            }
            break;
        case CL57_BRAKE:
            if(d->status.phase==CL57_RUN)d->status.phase=CL57_BRAKING;
            else if(d->status.phase==CL57_ARMED)d->status.phase=CL57_IDLE;
            break;
        default: goto reject;
        }
    }
    d->target=c->hz;
    d->sequence=c->sequence;
    d->last_rx=now;
    ++d->status.ticket;
    return;
reject:
    cl57_trip(d);
}
