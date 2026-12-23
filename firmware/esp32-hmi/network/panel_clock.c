#include "panel_clock.h"
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
/* Dedicated diagnostics have their own network schedule and memory windows. */
#if defined(ESP_PLATFORM) && CONFIG_TV4_BOARD_REV12 && \
    !CONFIG_TV4_OTA_MEMORY_BENCH && !CONFIG_TV4_UTC_TLS_BENCH && !CONFIG_TV4_OTA_MEMORY_DIAGNOSTICS
#include "panel_time.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "lwip/dns.h"
#include "lwip/tcpip.h"
#include "lwip/udp.h"
#include <stdbool.h>
#include <string.h>

enum { NTP_PORT = 123, REPLY_TIMEOUT_SECONDS = 3, DNS_DEADLINE_SECONDS = 8,
       RETRY_SECONDS = 70, REFRESH_SECONDS = 3600 };
static const char time_server[] = "time.cloudflare.com";
static portMUX_TYPE clock_lock = portMUX_INITIALIZER_UNLOCKED;
static panel_time_sample_t last_sample;
static uint64_t next_query, reply_deadline;
static bool query_in_flight, timeout_queued;
/* These fields belong exclusively to the lwIP core. */
static struct udp_pcb *client;
static uint64_t dns_deadline;
static uint8_t request_token[TV4_NTP_TOKEN_SIZE];

static uint64_t uptime(void) {
    return (uint64_t)(esp_timer_get_time() / 1000000);
}

static void finish(uint64_t utc) {
    uint64_t now = uptime();
    taskENTER_CRITICAL(&clock_lock);
    if (utc) last_sample = (panel_time_sample_t){.utc_seconds = utc, .uptime_seconds = now};
    next_query = now + (utc ? REFRESH_SECONDS : RETRY_SECONDS);
    reply_deadline = 0;
    timeout_queued = false;
    query_in_flight = false;
    taskEXIT_CRITICAL(&clock_lock);
}

static void close_client(uint64_t utc) {
    udp_remove(client);
    client = NULL;
    finish(utc);
}

static bool reply_expired(uint64_t now) {
    taskENTER_CRITICAL(&clock_lock);
    bool expired = reply_deadline && now >= reply_deadline;
    taskEXIT_CRITICAL(&clock_lock);
    return expired;
}

static void expire_reply(void *unused) {
    (void)unused;
    if (client && reply_expired(uptime())) close_client(0);
}

static void received(void *unused, struct udp_pcb *pcb, struct pbuf *p,
                     const ip_addr_t *address, u16_t port) {
    (void)unused;
    uint8_t reply[TV4_NTP_PACKET_SIZE];
    uint64_t utc = 0;
    if (!reply_expired(uptime()) && port == NTP_PORT && ip_addr_cmp(address, &pcb->remote_ip) && p->tot_len == sizeof(reply) &&
        pbuf_copy_partial(p, reply, sizeof(reply), 0) == sizeof(reply)) {
        utc = panel_time_from_reply(reply, sizeof(reply), request_token);
    }
    pbuf_free(p);
    if (utc) close_client(utc);
}

static void resolved(const char *name, const ip_addr_t *address, void *unused) {
    (void)name;
    (void)unused;
    if (!address || uptime() >= dns_deadline) { finish(0); return; }

    client = udp_new_ip_type(IPADDR_TYPE_V4);
    if (!client) { finish(0); return; }
    uint8_t request[TV4_NTP_PACKET_SIZE] = {0x23}; /* Version 4, client mode. */
    esp_fill_random(request_token, sizeof(request_token));
    memcpy(request + 40, request_token, sizeof(request_token));
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, sizeof(request), PBUF_RAM);
    if (!p) { close_client(0); return; }

    err_t sent = pbuf_take(p, request, sizeof(request));
    if (sent == ERR_OK) sent = udp_connect(client, address, NTP_PORT);
    if (sent == ERR_OK) {
        udp_recv(client, received, NULL);
        sent = udp_send(client, p);
    }
    pbuf_free(p);
    if (sent != ERR_OK) { close_client(0); return; }
    uint64_t deadline = uptime() + REPLY_TIMEOUT_SECONDS;
    taskENTER_CRITICAL(&clock_lock);
    reply_deadline = deadline;
    taskEXIT_CRITICAL(&clock_lock);
}

static void start_query(void *unused) {
    (void)unused;
    dns_deadline = uptime() + DNS_DEADLINE_SECONDS;
    ip_addr_t address;
    err_t status = dns_gethostbyname_addrtype(time_server, &address, resolved, NULL, LWIP_DNS_ADDRTYPE_IPV4);
    if (status == ERR_OK) resolved(time_server, &address, NULL);
    else if (status != ERR_INPROGRESS) finish(0);
}

void panel_clock_tick(bool online) {
    uint64_t now = uptime();
    taskENTER_CRITICAL(&clock_lock);
    bool due = online && !query_in_flight && now >= next_query;
    bool expire = reply_deadline && now >= reply_deadline && !timeout_queued;
    if (due) query_in_flight = true;
    if (expire) timeout_queued = true;
    taskEXIT_CRITICAL(&clock_lock);
    if (due && tcpip_try_callback(start_query, NULL) != ERR_OK) finish(0);
    if (expire && tcpip_try_callback(expire_reply, NULL) != ERR_OK) {
        taskENTER_CRITICAL(&clock_lock);
        timeout_queued = false;
        taskEXIT_CRITICAL(&clock_lock);
    }
}

uint64_t panel_clock_read(void) {
    taskENTER_CRITICAL(&clock_lock);
    panel_time_sample_t sample = last_sample;
    taskEXIT_CRITICAL(&clock_lock);
    return panel_time_at(sample, uptime());
}
#else
void panel_clock_tick(bool online) { (void)online; }
uint64_t panel_clock_read(void) { return 0; }
#endif
