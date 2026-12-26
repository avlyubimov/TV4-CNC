/* Private extension compiled into can_link.c only for the CL57 bench. */
#include "cl57_link.h"
typedef struct {
    uint32_t received;
    cl57_status sample;
    bool valid;
} cl57_observation;
typedef struct {
    uint32_t issued;
    cl57_command intent;
} cl57_reply;
static StaticQueue_t report_state,reply_state;
static uint8_t report_storage[sizeof(cl57_observation)],reply_storage[sizeof(cl57_reply)];
static QueueHandle_t reports,replies;
static cl57_observation latest;
static uint16_t selected_hz=CL57_DEFAULT_HZ;
static cl57_op pending_op;
static bool have_op,owner_ready,permit;
static uint32_t intent_time,last_owner,reply_at;
static uint8_t tx_sequence;
static uint16_t last_ticket;
static bool replied;

static void bench_receive(const twai_message_t *frame,uint32_t now)
{
    cl57_observation obs={.received=now};
    obs.valid=frame->identifier==CL57_STATUS_ID && cl57_unpack_status(frame->data,frame->data_length_code,&obs.sample);
    xQueueOverwrite(reports,&obs);
}

static void bench_worker_send(bool link_ok)
{
    if(!link_ok) {
        cl57_observation invalid={0};
        xQueueOverwrite(reports,&invalid);
        xQueueReset(replies);
        return;
    }
    cl57_reply reply;
    if(xQueueReceive(replies,&reply,0)!=pdTRUE || clock_ms()-reply.issued>=60)return;
    twai_message_t tx={0};
    tx.identifier=CL57_REQUEST_ID;
    tx.data_length_code=8;
    tx.ss=1; /* Single shot. A dropped command expires, it is never queued for recovery. */
    cl57_pack_command(tx.data,reply.intent);
    if(twai_transmit(&tx,0)!=ESP_OK) {
        cl57_observation invalid={0};
        xQueueOverwrite(reports,&invalid);
    }
}

bool tv4_cl57_snapshot(cl57_status *out)
{
    if(!out || !latest.valid || clock_ms()-latest.received>=100u)return false;
    *out=latest.sample;
    return true;
}

void tv4_cl57_request(cl57_op op,uint16_t hz)
{
    if(op==CL57_STOP) {
        have_op=true;
        pending_op=CL57_STOP;
        permit=false;
        if(replies)xQueueReset(replies);
        return;
    }
    if(!owner_ready || !latest.valid || clock_ms()-latest.received>=100u)return;
    if(hz>=CL57_MIN_HZ && hz<=CL57_MAX_HZ)selected_hz=hz;
    if(op==CL57_KEEP || have_op)return;
    if((op==CL57_ARM && latest.sample.phase!=CL57_IDLE) ||
       (op==CL57_START && latest.sample.phase!=CL57_ARMED))return;
    pending_op=op;
    intent_time=clock_ms();
    have_op=true;
}

void tv4_cl57_ui_tick(bool visible,bool healthy)
{
    cl57_observation obs;
    bool available=reports && replies && xQueuePeek(reports,&obs,0)==pdTRUE;
    uint32_t now=clock_ms();
    if(!available ||
       !obs.valid || now-obs.received>=100u || !tv4_hmi_can_online()) {
        latest.valid=owner_ready=permit=replied=have_op=false;
        if(replies)xQueueReset(replies);
        return;
    }
    latest=obs;
    bool fresh=now-last_owner<100u;
    last_owner=now;
    owner_ready=visible && healthy && fresh;
    if(!visible && obs.sample.phase==CL57_IDLE && !obs.sample.timer && !permit && !have_op) {
        /* Keep the idle session alive at the controller report rate. */
        if(replied && obs.sample.ticket==last_ticket && now-reply_at<80u)return;
    } else if(!owner_ready || obs.sample.phase==CL57_SYNC ||
       (have_op && pending_op!=CL57_STOP && now-intent_time>=100u)) {
        tv4_cl57_request(CL57_STOP,selected_hz);
    }
    if(replied && obs.sample.ticket==last_ticket && now-reply_at<80u &&
       !(have_op && pending_op==CL57_STOP))return;

    cl57_op op=have_op?pending_op:CL57_KEEP;
    if(replied && obs.sample.ticket==last_ticket)op=CL57_STOP;
    if(!permit && op!=CL57_ARM && (obs.sample.phase==CL57_RUN ||
       obs.sample.phase==CL57_BRAKING || obs.sample.phase==CL57_ARMED))op=CL57_STOP;
    if(obs.sample.phase==CL57_IDLE && op!=CL57_ARM)permit=false;
    if(op==CL57_ARM)permit=true;
    if(op==CL57_STOP)permit=false;
    cl57_reply reply={.issued=now,
        .intent={.op=op,.ticket=obs.sample.ticket,.hz=selected_hz,.sequence=++tx_sequence}};
    xQueueOverwrite(replies,&reply);
    last_ticket=obs.sample.ticket;
    reply_at=now;
    have_op=false;
    replied=true;
}
