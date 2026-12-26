#include "cl57_board.h"
#include "cl57_drive.h"
#include "registers.h"
#include "bench.h"

/* RM0090: HSI / APB1 at 16 MHz. TIM4_CH1 is PB6/AF2, only CH1 is routed.
 * TIM4 and CH1 are exclusively owned by this single-axis bench profile. */
#define BIT(n) (UINT32_C(1)<<(n))
#define GPIOB(o) (UINT32_C(0x40020400)+(o))
#define T4(o) (UINT32_C(0x40000800)+(o))
#define CAN(o) (UINT32_C(0x40006400)+(o))
enum {
    STEP=6, DIR=7, TIM4_IRQ=30, TIMER_HZ=1000000, LOW_US=20,
    PINS=BIT(STEP)|BIT(DIR), GPIO_MASK=15u<<12, IDLE_MODE=5u<<12,
    CNT_ENABLE=1, ONE_PULSE=8, PRELOAD=128
};
static cl57_drive drive;
static volatile uint32_t emitted;
static volatile uint32_t active_hz, next_hz, buffered_hz;
static volatile uint32_t last_owner_ms;
static volatile bool owner_stalled;
static uint32_t previous_edge_ms;
static unsigned frozen_ticks;
static uint32_t last_report;
static bool initialized;
volatile cl57_status cl57_diagnostics;

static void modify(uint32_t addr,uint32_t mask,uint32_t bits)
{
    tv4_bench_write32(addr,(tv4_bench_read32(addr)&~mask)|bits);
}

void cl57_pins_idle(void)
{
    modify(TV4_RCC_AHB1ENR,BIT(1),BIT(1));
    (void)tv4_bench_read32(TV4_RCC_AHB1ENR);
    /* Load the released latch and open drain BEFORE switching either mode. */
    tv4_bench_write32(GPIOB(0x18),PINS);
    modify(GPIOB(4),PINS,PINS);
    modify(GPIOB(0x0c),GPIO_MASK,IDLE_MODE);
    modify(GPIOB(0x20),0xffu<<24,2u<<24);
    modify(GPIOB(0),GPIO_MASK,IDLE_MODE);
}

void cl57_inhibit(void)
{
    tv4_bench_diag.motion_outputs=0;
    if(!initialized)return;
    tv4_bench_write32(GPIOB(0x18),BIT(STEP));
    modify(GPIOB(0),3u<<12,1u<<12);
    tv4_bench_write32(T4(0),0);
    tv4_bench_write32(T4(0x0c),0);
    active_hz=next_hz=buffered_hz=0;
}

void cl57_board_init(uint32_t boots)
{
    cl57_init(&drive,(uint16_t)(boots*997u),0);
    modify(0x40023840u,BIT(2),BIT(2));
    (void)tv4_bench_read32(0x40023840u);
    /* The application does not freeze the watchdog while STEP is enabled. */
    modify(TV4_DBG_APB1_FZ,BIT(12),0);
    tv4_bench_diag.debug_halt_freeze=0;
    /* PA/PB alternate functions, including CAN1 on PB8/9, are untouched. */
    modify(0x40023820u,BIT(2),BIT(2));
    modify(0x40023820u,BIT(2),0);
    tv4_bench_write32(T4(0x28),15);  /* PSC: 1 MHz */
    tv4_bench_write32(T4(0x18),0x78); /* PWM2 + OC1PE */
    tv4_bench_write32(T4(0x20),3);    /* CC1E + CC1P: sink only at end of period */
    tv4_bench_write32(T4(0),PRELOAD);
    tv4_bench_write32(0xe000e100u,BIT(TIM4_IRQ));

    /* bxCAN filter bank zero, FIFO0: standard data commands only. */
    tv4_bench_write32(CAN(0x200),(14u<<8)|1u);
    modify(CAN(0x21c),1,0);
    modify(CAN(0x204),1,0);
    modify(CAN(0x20c),1,1);
    modify(CAN(0x214),1,0);
    tv4_bench_write32(CAN(0x240),(uint32_t)CL57_REQUEST_ID<<21);
    tv4_bench_write32(CAN(0x244),0xffe00006u);
    modify(CAN(0x21c),1,1);
    modify(CAN(0x200),1,0);
    initialized=true;
}

static uint32_t period_us(uint32_t hz)
{
    /* C3 rounds the period up to avoid nominal overspeed on the 1 MHz grid.
     * Preserve C1/C2 timer quantization exactly. */
    return (TIMER_HZ+(CL57_C3?hz-1u:hz/2u))/hz;
}

static void set_period(uint32_t hz)
{
    uint32_t period=period_us(hz);
    tv4_bench_write32(T4(0x2c),period-1u);
    tv4_bench_write32(T4(0x34),period-LOW_US);
}

/* UEV follows the trailing edge. Write only preloaded ARR/CCR so frequency
 * changes cannot tear a pulse. No software edge timing or CAN wait in the interrupt. */
void cl57_timer_irq(void)
{
    if(!(tv4_bench_read32(T4(0x10))&1u))return;
    tv4_bench_write32(T4(0x10),0);
    ++emitted;
    active_hz=buffered_hz;
    if(!(tv4_bench_read32(T4(0))&CNT_ENABLE))return;
    /* The timer owner must progress even if the CPU is still servicing IRQs.
     * A frozen SysTick cannot silently make an old lease perpetual. */
    uint32_t stamp=tv4_bench_diag.ticks_ms;
    frozen_ticks=stamp==previous_edge_ms?frozen_ticks+1u:0u;
    previous_edge_ms=stamp;
    if(stamp-last_owner_ms>12u || frozen_ticks>3u) {
        tv4_bench_write32(T4(0),PRELOAD);
        owner_stalled=true;
        return;
    }
    buffered_hz=next_hz;
    if(buffered_hz)set_period(buffered_hz);
}

static void timer_command(uint32_t hz)
{
    uint32_t cr=tv4_bench_read32(T4(0));
    if(!hz) {
        if(cr&CNT_ENABLE) {
            /* Freeze a final in-flight low at its natural end. Early in the
             * released interval we can detach immediately, without a new edge. */
            tv4_bench_write32(T4(0),cr|ONE_PULSE);
            uint32_t count=tv4_bench_read32(T4(0x24));
            if(count+100u>=tv4_bench_read32(T4(0x34)))return;
        }
        if(active_hz) {
            modify(GPIOB(0),3u<<12,1u<<12);
            tv4_bench_write32(T4(0),PRELOAD);
            tv4_bench_write32(T4(0x0c),0);
            if(tv4_bench_read32(T4(0x10))&1u)cl57_timer_irq();
            active_hz=next_hz=buffered_hz=0;
        }
        return;
    }
    next_hz=hz;
    if(cr&CNT_ENABLE)return;
    set_period(hz);
    tv4_bench_write32(T4(0x14),1); /* UG with GPIO released, CNT=0, PWM2 idle. */
    tv4_bench_write32(T4(0x10),0);
    tv4_bench_write32(T4(0x0c),1);
    active_hz=buffered_hz=hz;
    frozen_ticks=0;
    modify(GPIOB(0),3u<<12,2u<<12);
    tv4_bench_write32(T4(0),PRELOAD|CNT_ENABLE);
}

static void receive_one(uint32_t now)
{
    uint32_t pending=tv4_bench_read32(CAN(0x0c));
    if(!(pending&3u))return;
    uint32_t header=tv4_bench_read32(CAN(0x1b0));
    uint32_t length=tv4_bench_read32(CAN(0x1b4))&15u;
    uint32_t words[2]={tv4_bench_read32(CAN(0x1b8)),tv4_bench_read32(CAN(0x1bc))};
    tv4_bench_write32(CAN(0x0c),BIT(5)|BIT(4)|BIT(3));
    cl57_command command;
    if((pending&0x1bu)!=1u || header!=((uint32_t)CL57_REQUEST_ID<<21) ||
       !cl57_unpack_command((const uint8_t *)words,length,&command)) {
        cl57_trip(&drive);
        return;
    }
    cl57_receive(&drive,&command,now);
}

static void send_status(uint32_t now)
{
    uint32_t tsr=tv4_bench_read32(CAN(8));
    if(tsr&BIT(8))tv4_bench_write32(CAN(8),BIT(8));
    if(now-last_report<CL57_REPORT_MS || !(tsr&BIT(27)))return;
    last_report=now;
    uint32_t words[2];
    cl57_pack_status((uint8_t *)words,&drive.status);
    tv4_bench_write32(CAN(0x194),8);
    tv4_bench_write32(CAN(0x198),words[0]);
    tv4_bench_write32(CAN(0x19c),words[1]);
    tv4_bench_write32(CAN(0x190),((uint32_t)CL57_STATUS_ID<<21)|1u);
}

void cl57_board_poll(uint32_t now)
{
    last_owner_ms=now;
    bool online=!(tv4_bench_read32(CAN(0x18))&BIT(2)) &&
                !(tv4_bench_read32(CAN(4))&3u);
    cl57_tick(&drive,now);
    if(owner_stalled || !online || (tv4_bench_read32(CAN(0x0c))&0x18u)) {
        owner_stalled=false;
        cl57_trip(&drive);
        for(unsigned i=0;i<3 && (tv4_bench_read32(CAN(0x0c))&3u);i++)
            tv4_bench_write32(CAN(0x0c),BIT(5)|BIT(4)|BIT(3));
    } else receive_one(now);

    timer_command(drive.ramp);
    drive.status.timer=(tv4_bench_read32(T4(0))&CNT_ENABLE)!=0;
    uint32_t frequency=active_hz;
    if(CL57_C3 && frequency)frequency=TIMER_HZ/period_us(frequency);
    drive.status.hz=drive.status.timer?(uint16_t)frequency:0;
    drive.status.pulses=emitted;
    tv4_bench_diag.motion_outputs=drive.status.timer?1u:0u;
    if(!drive.status.timer) {
        tv4_bench_write32(GPIOB(0x18),drive.status.reverse?BIT(DIR+16):BIT(DIR));
    }
    cl57_diagnostics=drive.status;
    /* An OPM stop with a last low still in progress has not reached idle yet. */
    if(online && (!drive.status.timer || drive.ramp))send_status(now);
}
