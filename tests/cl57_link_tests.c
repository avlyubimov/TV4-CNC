#include <assert.h>
#include <string.h>
#include "cl57_drive.h"
#include "cl57_link.h"

/* Exercise the production LVGL-to-worker mailbox and command lease end to end
 * with a synthetic clock and TWAI endpoint on the host. */
typedef struct { uint8_t data[8]; uint32_t identifier; unsigned data_length_code,ss; } twai_message_t;
typedef struct { uint8_t bytes[64]; size_t length; bool pending; } test_mailbox;
typedef test_mailbox StaticQueue_t;
typedef test_mailbox *QueueHandle_t;
enum { pdTRUE=1, ESP_OK=0 };
static uint32_t stamp;
static bool link=true,drop;
static cl57_drive controller;

static uint32_t clock_ms(void){return stamp;}
static bool tv4_hmi_can_online(void){return link;}
static void xQueueOverwrite(QueueHandle_t q,const void *payload)
{
    memcpy(q->bytes,payload,q->length);
    q->pending=true;
}
static void xQueueReset(QueueHandle_t q){q->pending=false;}
static int xQueuePeek(QueueHandle_t q,void *data,unsigned wait)
{
    assert(wait==0);
    if(!q->pending)return 0;
    memcpy(data,q->bytes,q->length);
    return pdTRUE;
}
static int xQueueReceive(QueueHandle_t q,void *data,unsigned wait)
{
    int available=xQueuePeek(q,data,wait);
    q->pending=false;
    return available;
}
static int twai_transmit(const twai_message_t *frame,unsigned deadline)
{
    assert(deadline==0 && frame->ss && frame->identifier==CL57_REQUEST_ID);
    if(drop)return -1;
    cl57_command command;
    assert(cl57_unpack_command(frame->data,frame->data_length_code,&command));
    cl57_receive(&controller,&command,stamp);
    return ESP_OK;
}

#include "cl57_link.inc"

static void advance(unsigned delta)
{
    for(unsigned i=0;i<delta;i++) {
        cl57_tick(&controller,++stamp);
        controller.status.timer=controller.ramp!=0;
        controller.status.hz=controller.ramp;
    }
}
static void cycle(bool page,bool healthy)
{
    advance(40);
    twai_message_t frame={.identifier=CL57_STATUS_ID,.data_length_code=8};
    cl57_pack_status(frame.data,&controller.status);
    bench_receive(&frame,stamp);
    tv4_cl57_ui_tick(page,healthy);
    bench_worker_send(link);
}
static void start_run(void)
{
    cycle(true,true);
    cycle(true,true);
    assert(controller.status.phase==CL57_IDLE);
    tv4_cl57_request(CL57_ARM,400);
    cycle(true,true);
    assert(controller.status.phase==CL57_ARMED);
    cycle(true,true);
    tv4_cl57_request(CL57_START,400);
    cycle(true,true);
    assert(controller.status.phase==CL57_RUN);
    for(unsigned n=0;n<10;n++)cycle(true,true);
    assert(controller.ramp==400);
}
int main(void)
{
    report_state.length=sizeof(cl57_observation);
    reply_state.length=sizeof(cl57_reply);
    assert(sizeof(report_storage)<=sizeof(report_state.bytes) && sizeof(reply_storage)<=sizeof(reply_state.bytes));
    reports=&report_state;
    replies=&reply_state;
    cl57_init(&controller,17,0);
    start_run();
    tv4_cl57_request(CL57_KEEP,1000);
    for(unsigned n=0;n<18;n++)cycle(true,true);
    assert(controller.ramp==1000 && controller.status.hz==1000);
    tv4_cl57_request(CL57_KEEP,CL57_MAX_HZ);
    /* The changed target is delivered after the first report. */
    cycle(true,true);
    for(unsigned n=1;n<=(CL57_MAX_HZ-1000u)/40u;n++) {
        cycle(true,true);
        unsigned expected=1000+40*n;
        assert(controller.ramp==expected);
    }
    cycle(true,true);
    assert(controller.ramp==CL57_MAX_HZ && controller.status.hz==CL57_MAX_HZ);
    for(unsigned id=0x6e2;id<=0x6e8;id+=2) {
        if(id==CL57_STATUS_ID)continue;
        twai_message_t wrong={.identifier=id,.data_length_code=8};
        cl57_pack_status(wrong.data,&controller.status);
        bench_receive(&wrong,stamp);
        tv4_cl57_ui_tick(true,true);
        cl57_status stale;
        assert(!tv4_cl57_snapshot(&stale) && !reply_state.pending);
    }
    advance(CL57_LEASE_MS);
    assert(!controller.ramp && controller.status.phase==CL57_SYNC);
    start_run();
    cycle(false,true);
    assert(controller.ramp==0);
    start_run();
    cycle(true,false);
    assert(controller.ramp==0);
    start_run();
    link=false;
    cycle(true,true);
    advance(CL57_LEASE_MS);
    assert(controller.ramp==0 && controller.status.phase==CL57_SYNC);
    link=true;
    for(unsigned n=0;n<9;n++)cycle(true,true);
    assert(!controller.ramp && controller.status.phase==CL57_IDLE);
    start_run();
    advance(100);
    cycle(true,true);
    assert(!controller.ramp);
    start_run();
    drop=true;
    for(unsigned n=0;n<5;n++)cycle(true,true);
    assert(!controller.ramp && controller.status.phase==CL57_SYNC);
    drop=false;
    cycle(true,true);
    cycle(true,true);
    assert(controller.status.phase==CL57_IDLE);
    tv4_cl57_request(CL57_ARM,400);
    cycle(true,true);
    cycle(true,true);
    tv4_cl57_request(CL57_START,400);
    tv4_cl57_request(CL57_STOP,0);
    cycle(true,true);
    assert(!controller.ramp && controller.status.phase==CL57_IDLE);
    /* ARM must wait for a fresh idle report after STOP. */
    tv4_cl57_request(CL57_ARM,400);
    cycle(true,true);
    assert(controller.status.phase==CL57_IDLE);
    tv4_cl57_request(CL57_ARM,400);
    cycle(true,true);
    assert(controller.status.phase==CL57_ARMED);
    for(unsigned n=0;n<126;n++)cycle(true,true);
    assert(controller.status.phase==CL57_IDLE);
    tv4_cl57_request(CL57_START,400);
    cycle(true,true);
    assert(!controller.ramp);
    return 0;
}
