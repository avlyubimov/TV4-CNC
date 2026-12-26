#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Standard data frames, DLC 8, little endian. Separate from heartbeat v1. */
enum {
#if defined(CONFIG_TV4_CL57_60RPM) && CONFIG_TV4_CL57_60RPM
    CL57_REQUEST_ID=0x6e3, CL57_STATUS_ID=0x6e4, CL57_VERSION=0xc2,
    CL57_MAX_HZ=2000, CL57_HZ_BITS=11,
#else
    CL57_REQUEST_ID=0x6e1, CL57_STATUS_ID=0x6e2, CL57_VERSION=0xc1,
    CL57_MAX_HZ=1000, CL57_HZ_BITS=10,
#endif
    CL57_MIN_HZ=100, CL57_DEFAULT_HZ=400,
    CL57_PULSES_PER_REV=2000, CL57_REPORT_MS=40, CL57_LEASE_MS=150
};
typedef enum {
    CL57_STOP, CL57_KEEP, CL57_ARM, CL57_START, CL57_FORWARD, CL57_REVERSE, CL57_BRAKE
} cl57_op;
typedef enum {
    CL57_SYNC, CL57_IDLE, CL57_ARMED, CL57_RUN, CL57_BRAKING, CL57_DIR_WAIT, CL57_FAULT
} cl57_phase;
typedef struct {
    cl57_phase phase;
    bool reverse, timer;
    uint16_t hz, ticket;
    uint32_t pulses;
} cl57_status;
typedef struct {
    cl57_op op;
    uint16_t ticket, hz;
    uint8_t sequence;
} cl57_command;

static inline uint16_t cl57_read16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1]<<8));
}
static inline void cl57_write16(uint8_t *p,uint16_t value)
{
    p[0]=(uint8_t)value;
    p[1]=(uint8_t)(value>>8);
}
static inline void cl57_pack_command(uint8_t *p,cl57_command cmd)
{
    p[0]=CL57_VERSION;
    p[1]=(uint8_t)cmd.op;
    cl57_write16(p+2,cmd.ticket);
    cl57_write16(p+4,cmd.hz);
    p[6]=cmd.sequence;
    p[7]=0;
}
static inline bool cl57_unpack_command(const uint8_t *p,unsigned length,cl57_command *cmd)
{
    if(!p || length!=8 || p[0]!=CL57_VERSION || p[1]>CL57_BRAKE || p[7])return false;
    uint16_t hz=cl57_read16(p+4);
    if(hz<CL57_MIN_HZ || hz>CL57_MAX_HZ)return false;
    *cmd=(cl57_command){(cl57_op)p[1],cl57_read16(p+2),hz,p[6]};
    return true;
}
static inline void cl57_pack_status(uint8_t *p,const cl57_status *s)
{
    /* C2 uses a distinct CAN ID and the old marker bit for one more Hz bit. */
    uint16_t state=(uint16_t)((CL57_HZ_BITS==10?0x8000u:0u) |
                             ((unsigned)s->phase<<(CL57_HZ_BITS+2)) |
                             ((unsigned)s->reverse<<(CL57_HZ_BITS+1)) |
                             ((unsigned)s->timer<<CL57_HZ_BITS) | s->hz);
    cl57_write16(p,state);
    cl57_write16(p+2,s->ticket);
    cl57_write16(p+4,(uint16_t)s->pulses);
    cl57_write16(p+6,(uint16_t)(s->pulses>>16));
}
static inline bool cl57_unpack_status(const uint8_t *p,unsigned length,cl57_status *s)
{
    if(!p || length!=8)return false;
    uint16_t flags=cl57_read16(p);
    cl57_phase phase=(cl57_phase)((flags>>(CL57_HZ_BITS+2))&7u);
    unsigned hz=flags&((1u<<CL57_HZ_BITS)-1u);
    bool active=(flags&(1u<<CL57_HZ_BITS))!=0;
    if((CL57_HZ_BITS==10 && !(flags&0x8000u)) || phase>CL57_FAULT || active!=(hz!=0) ||
       (hz && (hz<CL57_MIN_HZ || hz>CL57_MAX_HZ)) ||
       (active && phase!=CL57_RUN && phase!=CL57_BRAKING))return false;
    *s=(cl57_status){phase,(flags&(1u<<(CL57_HZ_BITS+1)))!=0,active,(uint16_t)hz,cl57_read16(p+2),
        cl57_read16(p+4)|((uint32_t)cl57_read16(p+6)<<16)};
    return true;
}
