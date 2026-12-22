#include <assert.h>
#include "can_heartbeat.h"
#include "heartbeat.h"
#include "registers.h"

enum {
    GPIOB_BASE = 0x40020400,
    CAN1_BASE = 0x40006400,
    CAN1_CLK = 0x40023840,
    TX_FREE = 1u << 26,
    TX_SUCCESS = 3,
    TX_DONE = 1,
    BUS_OFF = 4,
};

static uint32_t gpio[10], rcc_ahb, rcc_apb;
static uint32_t mcr, msr, tsr, esr, btr, tir, dlc, low, high;
static unsigned sent;

uint32_t tv4_bench_test_read32(uint32_t address)
{
    switch (address) {
    case TV4_RCC_AHB1ENR: return rcc_ahb;
    case CAN1_CLK: return rcc_apb;
    case GPIOB_BASE: case GPIOB_BASE+4: case GPIOB_BASE+0x0c: case GPIOB_BASE+0x24:
        return gpio[(address-GPIOB_BASE)/4];
    case CAN1_BASE: return mcr;
    case CAN1_BASE+4: return msr;
    case CAN1_BASE+8: return tsr;
    case CAN1_BASE+0x18: return esr;
    default: assert(!"unexpected register read");return 0;
    }
}

void tv4_bench_test_write32(uint32_t address, uint32_t value)
{
    switch (address) {
    case TV4_RCC_AHB1ENR: rcc_ahb=value;break;
    case CAN1_CLK: rcc_apb=value;break;
    case GPIOB_BASE: case GPIOB_BASE+4: case GPIOB_BASE+0x0c: case GPIOB_BASE+0x24:
        gpio[(address-GPIOB_BASE)/4]=value;break;
    case CAN1_BASE: mcr=value;msr=value&1u;break;
    case CAN1_BASE+8: assert(value==TX_DONE);tsr&=~(uint32_t)TX_SUCCESS;break;
    case CAN1_BASE+0x1c: assert((msr&1u)==1);btr=value;break;
    case CAN1_BASE+0x180: assert(tsr&TX_FREE);tir=value;tsr=0;++sent;break;
    case CAN1_BASE+0x184: dlc=value;break;
    case CAN1_BASE+0x188: low=value;break;
    case CAN1_BASE+0x18c: high=value;break;
    default: assert(!"unexpected register write");
    }
}

int main(void)
{
    gpio[0]=UINT32_C(0xaaaaaaaa);
    gpio[1]=UINT32_C(0xffffffff);
    gpio[3]=UINT32_C(0xffffffff);
    gpio[9]=UINT32_C(0xffffffff);
    assert(tv4_f407_can_start());
    assert(rcc_ahb == (1u<<1) && rcc_apb == (1u<<25));
    assert(gpio[0]==UINT32_C(0xaaaaaaaa) && gpio[1]==UINT32_C(0xfffffcff));
    assert(gpio[3]==UINT32_C(0xfff4ffff) && gpio[9]==UINT32_C(0xffffff99));
    assert(btr==UINT32_C(0x001c0001) && mcr==0x50);

    tsr=TX_FREE;
    tv4_f407_can_poll(99);
    assert(sent==0);
    tv4_f407_can_poll(100);
    assert(sent==1 && low==1 && high==0 && dlc==4);
    assert(tir==(((uint32_t)TV4_CAN_HEARTBEAT_ID<<21)|1u));
    tv4_f407_can_poll(200);
    assert(sent==1); /* An occupied mailbox is never overwritten. */
    tsr=TX_FREE|TX_DONE;
    esr=BUS_OFF;
    tv4_f407_can_poll(300);
    assert(sent==1 && tsr==TX_FREE);
    esr=0;
    tv4_f407_can_poll(400);
    assert(sent==2 && low==0x0101);
    tsr=TX_FREE|TX_SUCCESS;
    tv4_f407_can_poll(401);
    assert(sent==2 && tsr==TX_FREE);
    tv4_f407_can_poll(500);
    assert(sent==3 && low==0x0201);
    return 0;
}
