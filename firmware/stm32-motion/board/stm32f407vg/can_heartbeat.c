#include "can_heartbeat.h"
#include "heartbeat.h"
#include "registers.h"

/* RM0090 bxCAN1 on APB1, GPIOB AF9 on PB8/RX and PB9/TX. */
#define RCC_APB1ENR UINT32_C(0x40023840)
#define GPIOB(offset) (UINT32_C(0x40020400) + (offset))
#define CAN1(offset) (UINT32_C(0x40006400) + (offset))
#define BIT(n) (UINT32_C(1) << (n))

static uint8_t sequence;
static uint32_t last_tx_ms;

/* SWD observability; counters never influence IWDG or the machine state. */
static volatile struct {
    uint32_t queued;
    uint32_t acknowledged;
    uint32_t failed;
    uint32_t error_status;
} can_health;

static void update(uint32_t address, uint32_t mask, uint32_t value)
{
    tv4_bench_write32(address, (tv4_bench_read32(address) & ~mask) | value);
}

bool tv4_f407_can_start(void)
{
    update(RCC_APB1ENR, BIT(25), BIT(25));
    (void)tv4_bench_read32(RCC_APB1ENR);
    /* Init request, single-shot TX, automatic recovery after bus-off. */
    tv4_bench_write32(CAN1(0), BIT(0) | BIT(4) | BIT(6));
    for (unsigned attempt = 0; attempt < 16000; ++attempt) {
        if ((tv4_bench_read32(CAN1(4)) & 3u) != 1u)
            continue;
        /* HSI 16 MHz / 2 / 16 TQ, sample at 14 of 16 TQ. */
        _Static_assert(16000000 / 2 == TV4_CAN_QUANTA_HZ,
                       "CAN1 bit timing requires HSI and APB1 /1");
        tv4_bench_write32(CAN1(0x1c), ((TV4_CAN_SJW - 1u) << 24) |
                          ((TV4_CAN_TSEG2 - 1u) << 20) | ((TV4_CAN_TSEG1 - 1u) << 16) | 1u);
        update(TV4_RCC_AHB1ENR, BIT(1), BIT(1));
        (void)tv4_bench_read32(TV4_RCC_AHB1ENR);
        update(GPIOB(0x24), 0xffu, 0x99u);
        update(GPIOB(0x04), BIT(8) | BIT(9), 0);
        update(GPIOB(0x0c), 15u << 16, 1u << 18); /* TX recessive pull-up. */
        update(GPIOB(0), 15u << 16, 10u << 16);
        update(CAN1(0), BIT(0), 0);
        return true;
    }
    update(RCC_APB1ENR, BIT(25), 0);
    return false;
}

void tv4_f407_can_poll(uint32_t now_ms)
{
    uint32_t esr = tv4_bench_read32(CAN1(0x18));
    uint32_t tsr = tv4_bench_read32(CAN1(8));
    can_health.error_status = esr;
    if (tsr & BIT(0)) {
        tv4_bench_write32(CAN1(8), BIT(0));
        if (tsr & BIT(1))
            ++can_health.acknowledged;
        else
            ++can_health.failed;
    }
    if (now_ms - last_tx_ms < TV4_CAN_HEARTBEAT_PERIOD_MS ||
        (esr & BIT(2)) || !(tsr & BIT(26)) ||
        (tv4_bench_read32(CAN1(4)) & 3u))
        return;

    last_tx_ms = now_ms;
    tv4_bench_write32(CAN1(0x184), TV4_CAN_HEARTBEAT_SIZE);
    tv4_bench_write32(CAN1(0x188),
                      TV4_CAN_HEARTBEAT_VERSION | ((uint32_t)sequence++ << 8));
    tv4_bench_write32(CAN1(0x18c), 0);
    tv4_bench_write32(CAN1(0x180), ((uint32_t)TV4_CAN_HEARTBEAT_ID << 21) | BIT(0));
    ++can_health.queued;
}
