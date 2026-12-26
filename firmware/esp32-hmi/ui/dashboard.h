#pragma once
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#include "lvgl.h"
#include <stdint.h>
typedef enum { DASHBOARD_PREVIEW, DASHBOARD_DEVICE } dashboard_source;
void dashboard_create(dashboard_source source);
void dashboard_update(void);
/* LVGL owner only. UTC zero shows monotonic uptime instead of a calendar. */
void dashboard_set_device_time(uint64_t uptime_seconds,uint64_t utc_seconds);
/* LVGL owner only. Physical CAN status is independent of the simulation model. */
void dashboard_set_controller_link(bool online);
/* Report only a successful Wi-Fi status snapshot from the owner task. */
void dashboard_set_wifi_link(bool online);

#include "model.h"
/* Called only by LVGL owner; returns an independent copy. */
model_t dashboard_snapshot(void);

/* LVGL-owner task only; same bounded ingress used by buttons and input faults. */
bool dashboard_post_event(event_t event);

typedef enum { VIEW_HOME, VIEW_DIAGNOSTICS, VIEW_LOG, VIEW_TOOLS, VIEW_WIFI,
    VIEW_SETTINGS, VIEW_FIRMWARE, VIEW_PROGRAM, VIEW_THREADS, VIEW_PARTS,
#if CONFIG_TV4_CL57_BENCH
    VIEW_CL57,
#endif
    VIEW_COUNT } dashboard_view_t;
/* Owner-only requests; navigation callback queues the requested view. */
bool dashboard_set_view(dashboard_view_t view);
dashboard_view_t dashboard_get_view(void);

#include "firmware_info.h"
/* LVGL owner only, after dashboard_create; copies/validates local display metadata. NULL clears it.
 * Never a release verifier, peer status, worker request or install permission. */
void dashboard_set_firmware_info(const firmware_info_t *info);

#include "diagnostics.h"
/* Owner-only instrumentation; resources are sampled in app_main, not callbacks. */
diagnostics_t *dashboard_diagnostics(void);

#if CONFIG_TV4_CL57_BENCH
bool dashboard_drive_healthy(void);
#endif
