#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bench.h"
#include "cl57_board.h"
#include "cl57_drive.h"
#include "registers.h"

/* Register-level fixture for the actual board adapter. No peripheral access. */
enum { B=0x40020400, T=0x40000800, C=0x40006400 };
static uint32_t gpio[10],timer[24],can[148],ahb,apb,reset,freeze,irq,now;
volatile tv4_bench_diagnostics tv4_bench_diag;
extern volatile cl57_status cl57_diagnostics;
static bool gpio_released;
static unsigned edges;

static uint32_t *reg(uint32_t a)
{
    if(a>=B && a<B+sizeof(gpio))return &gpio[(a-B)/4];
    if(a>=T && a<T+sizeof(timer))return &timer[(a-T)/4];
    if(a>=C && a<C+sizeof(can))return &can[(a-C)/4];
    switch(a) {
    case TV4_RCC_AHB1ENR:return &ahb;
    case TV4_DBG_APB1_FZ:return &freeze;
    case 0x40023840:return &apb;
    case 0x40023820:return &reset;
    case 0xe000e100:return &irq;
    default:assert(!"access outside the bench");return NULL;
    }
}
uint32_t tv4_bench_test_read32(uint32_t a){return *reg(a);}
uint16_t tv4_bench_test_read16(uint32_t a){(void)a;assert(false);return 0;}
void tv4_bench_test_write32(uint32_t addr,uint32_t value)
{
    if(addr==B+0x18) {
        if(value==0xc0)gpio_released=true;
        if(value&(1u<<23))assert(!(timer[0]&1u));
        gpio[5]=(gpio[5]|(value&0xffffu))&~(value>>16);
    }
    if(addr==B) {
        assert(gpio_released && (gpio[1]&0xc0)==0xc0);
        assert((value&0xf0000u)==0xa0000u);
    }
    if(addr==C+12 && (value&32u))value=0;
    *reg(addr)=value;
}
static void poll_at(uint32_t t)
{
    now=t;
    tv4_bench_diag.ticks_ms=t;
    cl57_board_poll(t);
}
static uint8_t seq;
static void send_op(cl57_op op,uint16_t hz)
{
    uint8_t payload[8];
    cl57_pack_command(payload,(cl57_command){op,cl57_diagnostics.ticket,hz,++seq});
    can[0x1b0/4]=(uint32_t)CL57_REQUEST_ID<<21;
    can[0x1b4/4]=8;
    memcpy(&can[0x1b8/4],payload,8);
    can[3]=1;
    poll_at(now);
}
static void update_edge(void)
{
    assert(timer[0]&1u);
    timer[0x24/4]=0;
    timer[0x10/4]=1;
    if(timer[0]&8u)timer[0]&=~1u;
    cl57_timer_irq();
    edges++;
}

static void track(unsigned duration,unsigned setpoint)
{
    for(unsigned i=0;i<duration;i++) {
        poll_at(now+1u);
        if(i%40u==0u)send_op(CL57_KEEP,(uint16_t)setpoint);
        if(timer[0]&1u) {
            unsigned ticks=timer[0x2c/4]+1u;
            unsigned remaining=1000;
            while(remaining && (timer[0]&1u)) {
                assert(ticks>=1000000u/CL57_MAX_HZ && ticks<=10000 && timer[0x34/4]+20u==ticks);
                unsigned elapsed=timer[0x24/4];
                assert(elapsed<ticks);
                if(remaining<ticks-elapsed) {
                    timer[0x24/4]+=remaining;
                    break;
                }
                remaining-=ticks-elapsed;
                update_edge();
                ticks=timer[0x2c/4]+1u;
            }
        }
    }
}

static void faults_and_order(void)
{
    cl57_drive d;
    uint32_t t=UINT32_MAX-4u;
    cl57_init(&d,65535,t);
    cl57_command c={CL57_START,65535,400,0};
    cl57_receive(&d,&c,t);
    assert(d.status.phase==CL57_SYNC && d.ramp==0);
    c.op=CL57_STOP;
    c.sequence=254;
    cl57_receive(&d,&c,t);
    assert(d.status.phase==CL57_IDLE && d.status.ticket==0);
    c=(cl57_command){CL57_ARM,d.status.ticket,400,255};
    cl57_tick(&d,t+6);
    cl57_receive(&d,&c,t+6);
    assert(d.status.phase==CL57_ARMED);
    c=(cl57_command){CL57_START,d.status.ticket,400,0};
    cl57_receive(&d,&c,t+7);
    assert(d.ramp==100);
    cl57_receive(&d,&c,t+8);
    assert(!d.ramp && d.status.phase==CL57_SYNC);
    c=(cl57_command){CL57_STOP,0,400,1};
    cl57_receive(&d,&c,t+9);
    c=(cl57_command){CL57_ARM,d.status.ticket,400,2};
    cl57_receive(&d,&c,t+10);
    c=(cl57_command){CL57_START,d.status.ticket,400,3};
    cl57_receive(&d,&c,t+11);
    assert(d.status.phase==CL57_RUN);
    cl57_tick(&d,t+30);
    assert(!d.ramp && d.status.phase==CL57_SYNC);
}

static void codec(void)
{
    uint8_t bytes[8];
    cl57_command decoded;
    for(unsigned hz=0;hz<3100;hz++) {
        cl57_pack_command(bytes,(cl57_command){CL57_START,0x1234,(uint16_t)hz,0xff});
        assert(cl57_unpack_command(bytes,8,&decoded)==(hz>=100 && hz<=CL57_MAX_HZ));
    }
    for(unsigned n=0;n<16;n++)if(n!=8)assert(!cl57_unpack_command(bytes,n,&decoded));
    cl57_pack_command(bytes,(cl57_command){CL57_ARM,0x1234,400,99});
    bytes[7]=1;
    assert(!cl57_unpack_command(bytes,8,&decoded));
    bytes[7]=0;
    bytes[1]=0xff;
    assert(!cl57_unpack_command(bytes,8,&decoded));
    cl57_status s={.phase=CL57_RUN,.reverse=true,.timer=true,.hz=1000,.ticket=65535,.pulses=0xf1234567};
    cl57_status parsed;
    cl57_pack_status(bytes,&s);
    assert(cl57_unpack_status(bytes,8,&parsed));
    assert(parsed.hz==1000 && parsed.ticket==65535 && parsed.pulses==s.pulses && parsed.reverse && parsed.timer);
    for(unsigned hz=100;hz<=CL57_MAX_HZ;hz++) {
        s.hz=(uint16_t)hz;
        s.reverse=(hz&1u)!=0;
        cl57_pack_status(bytes,&s);
        assert(cl57_unpack_status(bytes,8,&parsed) && parsed.hz==hz && parsed.reverse==s.reverse);
        assert(parsed.timer && parsed.phase==CL57_RUN && parsed.pulses==s.pulses);
    }
    for(unsigned v=0xc1;v<=0xc3;v++) {
        cl57_pack_command(bytes,(cl57_command){CL57_START,0,400,1});
        bytes[0]=(uint8_t)v;
        assert(cl57_unpack_command(bytes,8,&decoded)==(v==CL57_VERSION));
    }
    if(CL57_C3) {
        for(unsigned phase=CL57_SYNC;phase<=CL57_FAULT;phase++) {
            s=(cl57_status){.phase=(cl57_phase)phase,.reverse=true,.ticket=123,.pulses=0xffffffffu};
            cl57_pack_status(bytes,&s);
            assert(cl57_unpack_status(bytes,8,&parsed) && parsed.phase==s.phase && !parsed.timer &&
                   parsed.reverse && parsed.ticket==123 && parsed.pulses==s.pulses);
        }
        s=(cl57_status){.phase=CL57_IDLE,.timer=true,.hz=3000};
        cl57_pack_status(bytes,&s);
        assert(!cl57_unpack_status(bytes,8,&parsed));
        s.phase=CL57_BRAKING;
        cl57_pack_status(bytes,&s);
        assert(cl57_unpack_status(bytes,8,&parsed) && parsed.phase==CL57_BRAKING && parsed.hz==3000);
        unsigned accepted=0;
        for(unsigned word=0;word<=65535;word++) {
            cl57_write16(bytes,(uint16_t)word);
            if(!cl57_unpack_status(bytes,8,&parsed))continue;
            assert(parsed.timer==(parsed.hz!=0) && parsed.hz<=CL57_MAX_HZ);
            assert(parsed.phase<=CL57_FAULT);
            cl57_pack_status(bytes,&parsed);
            assert(cl57_read16(bytes)==word);
            accepted++;
        }
        assert(accepted==2u*(CL57_FAULT+1u)+4u*(CL57_MAX_HZ-CL57_MIN_HZ+1u));
    }
    cl57_pack_status(bytes,&s);
    /* Reject a running timer without a rate, or an out-of-range rate.
     * At 2000 Hz bit 10 used to alias the timer bit in the C1 layout. */
    s.hz=0;
    cl57_pack_status(bytes,&s);
    assert(!cl57_unpack_status(bytes,8,&parsed));
    s.hz=CL57_MAX_HZ+1;
    cl57_pack_status(bytes,&s);
    assert(!cl57_unpack_status(bytes,8,&parsed));
    s.hz=CL57_MAX_HZ;
    cl57_pack_status(bytes,&s);
    bytes[1]=0xffu;
    assert(!cl57_unpack_status(bytes,8,&parsed));
    assert(!cl57_unpack_status(bytes,7,&parsed));
}

int main(void)
{
    codec();
    faults_and_order();
    gpio[0]=0xa0000;
    gpio[9]=0x99;
    can[2]=1u<<27;
    cl57_pins_idle();
    cl57_board_init(1);
    assert((gpio[0]&0xff000u)==0xa5000u && gpio[5]==0xc0 && gpio[9]==0x99u);
    assert(gpio[8]==2u<<24 && timer[0x28/4]==15 && timer[0x18/4]==0x78);
    assert(timer[0x20/4]==3 && irq==(1u<<30) && !(timer[0]&1u));
    assert(can[0x240/4]==((uint32_t)CL57_REQUEST_ID<<21));
    assert(can[0x244/4]==0xffe00006u);
    assert(CL57_REQUEST_ID==(CL57_C3?0x6e7:CL57_MAX_HZ==2000?0x6e3:0x6e1));
    assert(CL57_STATUS_ID==(CL57_C3?0x6e8:CL57_MAX_HZ==2000?0x6e4:0x6e2));
    poll_at(1);
    assert(cl57_diagnostics.phase==CL57_SYNC && !cl57_diagnostics.timer);
    send_op(CL57_STOP,400);
    for(unsigned n=0;n<10;n++)poll_at(now+1);
    send_op(CL57_ARM,400);
    assert(!cl57_diagnostics.timer && cl57_diagnostics.phase==CL57_ARMED);
    send_op(CL57_START,400);
    assert(cl57_diagnostics.timer && cl57_diagnostics.hz==100 && (gpio[0]&0xf000u)==0x6000u);
    track(380,400);
    assert(timer[0x2c/4]==2499 && timer[0x34/4]==2480);
    assert(cl57_diagnostics.hz==400);
    track(720,1000);
    assert(timer[0x2c/4]==999 && timer[0x34/4]==980 && cl57_diagnostics.hz==1000);
    if(CL57_MAX_HZ>=2000) {
        track(1100,2000);
        assert(timer[0x2c/4]==499 && timer[0x34/4]==480 && cl57_diagnostics.hz==2000);
        unsigned at_speed=edges;
        track(1000,2000);
        assert(edges-at_speed==2000);
    }
    if(CL57_C3) {
        track(1100,3000);
        assert(timer[0x2c/4]==333 && timer[0x34/4]==314 && cl57_diagnostics.hz==2994);
        unsigned at_speed=edges;
        track(334,3000);
        assert(edges-at_speed==1000);
        send_op(CL57_BRAKE,3000);
        track(3000,3000);
        assert(!cl57_diagnostics.timer && cl57_diagnostics.phase==CL57_IDLE);
        unsigned after_brake=edges;
        track(400,3000);
        assert(edges==after_brake && !cl57_diagnostics.timer);
        send_op(CL57_ARM,3000);
        send_op(CL57_START,3000);
        track(3050,3000);
        assert(cl57_diagnostics.hz==2994);
        send_op(CL57_STOP,3000);
        if(timer[0]&1u)update_edge();
        poll_at(now+1);
        assert(!cl57_diagnostics.timer && !cl57_diagnostics.hz);
        unsigned after_stop=edges;
        track(400,3000);
        assert(edges==after_stop && cl57_diagnostics.phase==CL57_IDLE);
        send_op(CL57_ARM,3000);
        send_op(CL57_START,3000);
        track(3050,3000);
        assert(cl57_diagnostics.hz==2994);
    }
    send_op(CL57_REVERSE,CL57_MAX_HZ);
    assert(!cl57_diagnostics.reverse && cl57_diagnostics.phase==CL57_BRAKING);
    track(CL57_MAX_HZ-40u,CL57_MAX_HZ);
    assert(cl57_diagnostics.phase==CL57_IDLE && !cl57_diagnostics.timer && cl57_diagnostics.reverse);
    assert((gpio[5]&0xc0u)==0x40 && cl57_diagnostics.pulses==edges);
    unsigned stopped=edges;
    track(500,1000);
    assert(!cl57_diagnostics.timer && edges==stopped);
    send_op(CL57_ARM,400);
    send_op(CL57_START,400);
    track(CL57_MAX_HZ+100u,CL57_MAX_HZ);
    assert(cl57_diagnostics.hz==(CL57_C3?2994:CL57_MAX_HZ));
    for(unsigned i=0;i<CL57_LEASE_MS;i++)poll_at(now+1);
    assert(!cl57_diagnostics.timer && cl57_diagnostics.phase==CL57_SYNC);
    send_op(CL57_KEEP,400);
    assert(!cl57_diagnostics.timer);
    send_op(CL57_STOP,400);
    send_op(CL57_ARM,400);
    send_op(CL57_START,400);
    assert(cl57_diagnostics.timer);
    timer[0x24/4]=timer[0x34/4]+1;
    send_op(CL57_STOP,400);
    assert(timer[0]&8u);
    update_edge();
    poll_at(now+1);
    assert(!cl57_diagnostics.timer && cl57_diagnostics.pulses==edges);
    send_op(CL57_ARM,400);
    send_op(CL57_START,400);
    can[6]=4;
    poll_at(now+1);
    assert(!cl57_diagnostics.timer && cl57_diagnostics.phase==CL57_SYNC);
    can[6]=0;
    send_op(CL57_STOP,400);
    send_op(CL57_ARM,400);
    send_op(CL57_START,400);
    can[3]=0x18;
    poll_at(now+1);
    assert(!cl57_diagnostics.timer);
    cl57_inhibit();
    assert(!(timer[0]&1u) && (gpio[5]&0x40));
    puts("PASS CL57 bxCAN, PWM register model, link expiry, ramp, direction, edge count and inhibit");
}
