#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#include "dashboard.h"
#if CONFIG_TV4_CL57_BENCH
#include "cl57_link.h"
#endif
#include "model.h"
#include "strings.h"
#include "tools_view.h"
#include "wifi_view.h"
#include "firmware_view.h"
#include "program_storage.h"
#include "panel_time.h"
#include "profile_preview.h"
#include "part_catalog.h"
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#ifdef ESP_PLATFORM
#include "esp_system.h"
#endif
LV_FONT_DECLARE(tv4_ru_20);
LV_FONT_DECLARE(tv4_digits_32);
static model_t model, rendered;
static diagnostics_t diagnostics;
static bool device_panel;
static lv_obj_t *panel_clock,*clock_caption;
static uint64_t displayed_time_minutes;
static bool displayed_wall_clock;
diagnostics_t *dashboard_diagnostics(void) { return &diagnostics; }
static bool view_valid;
static dashboard_view_t view, pending_view;
static bool view_requested;
static lv_obj_t *home_objects[96], *navigation[6], *diag_panel, *log_panel, *tools_panel, *wifi_panel;
static lv_obj_t *settings_panel;
enum { THREADS_PER_PAGE = 4, THREAD_VARIANTS = 4, THREAD_TURN_OPTIONS = 3 };
typedef enum {
    THREAD_METRIC, THREAD_UNIFIED, THREAD_PIPE, THREAD_TRAPEZOID,
    THREAD_BSPT, THREAD_NPT, THREAD_GROUPS,
} thread_group;
static lv_obj_t *threads_panel, *threads_tabs[THREAD_GROUPS], *threads_sizes[THREADS_PER_PAGE];
static lv_obj_t *threads_previous, *threads_next, *threads_page_label;
static lv_obj_t *threads_designation, *threads_pitch, *threads_travel, *threads_options;
static lv_obj_t *threads_variants[THREAD_VARIANTS], *threads_turn_buttons[THREAD_TURN_OPTIONS];
static const unsigned threads_turns[] = {1, 5, 10};
static unsigned threads_group, threads_page, threads_size, threads_variant, threads_turn_index;
static bool threads_dirty,threads_show_profile;
static lv_obj_t *threads_profile_button,*threads_calculator,*threads_profile_graph,*threads_profile_caption;
static profile_outline thread_outline;
enum { PARTS_PER_PAGE=4, CONE_OPTIONS=3 };
static lv_obj_t *parts_panel,*parts_buttons[PARTS_PER_PAGE],*parts_tabs[PART_GROUPS];
static lv_obj_t *parts_previous,*parts_next,*parts_page_label,*parts_shape,*parts_dimensions;
static lv_obj_t *parts_header,*parts_source,*parts_cone_controls,*parts_view_toggle;
static lv_obj_t *parts_lengths[CONE_OPTIONS],*parts_diameters[CONE_OPTIONS],*parts_small_label,*parts_length_label;
static const unsigned cone_diameters[]={20,30,40};
static const unsigned cone_lengths[]={20,40,60};
static const unsigned morse_lengths[]={10,20,30};
static unsigned parts_index,parts_page,parts_length,parts_diameter,parts_morse_length;
static part_group parts_group;
static bool parts_dirty,parts_end_view;
static profile_outline parts_outline;
enum { PROGRAM_FILES_BACK = PROGRAM_LIST_CAPACITY + 1, PROGRAM_FILES_NEXT,
       PROGRAM_TEXT_FIRST, PROGRAM_TEXT_BACK, PROGRAM_TEXT_NEXT, PROGRAM_TOGGLE_PLOT, PROGRAM_PARENT, PROGRAM_SOURCE, PROGRAM_FIND, PROGRAM_OPEN_LINE, PROGRAM_PICK, PROGRAM_ROW_PICK, PROGRAM_SEARCH, PROGRAM_MATCH };
enum { PROGRAM_HISTORY = 16 };
static lv_obj_t *program_panel,*program_refresh,*program_status_text,*program_title,*program_progress;
static lv_obj_t *program_show_plot,*program_text_panel,*program_graph_panel,*program_graph_title,*program_graph;
static bool program_showing_plot;
static uint32_t program_row_lines[PROGRAM_ROWS],program_source_line,program_tapped_line;
enum { PROGRAM_ROW_TOP=31, PROGRAM_ROW_STEP=18 };
static lv_obj_t *program_graph_legend,*program_problem_panel,*program_problem_title,*program_problem_line,*program_problem_hint;
static program_cursor program_issue;
enum { PLOT_WIDTH = 399, PLOT_HEIGHT = 159, PLOT_MARGIN = 20 };
static struct { lv_point_precise_t pixel; gcode_plot_point source; } program_plot_points[GCODE_PLOT_POINTS];
/* Zero is the overview. Other selections are the last point of a block. */
static unsigned program_plot_count,program_selected,program_pick;
static unsigned program_block_start(void) {
    unsigned start=program_selected;
    while(start>1 && program_plot_points[start-1].source.line==program_plot_points[start].source.line)
        --start;
    return start;
}
static program_cursor plot_source_cursor(void) {
    if(!program_selected)return program_issue;
    const gcode_plot_point *target=&program_plot_points[program_selected].source;
    return (program_cursor){.offset=target->offset,.line=target->line};
}

static lv_obj_t *program_buttons[PROGRAM_LIST_CAPACITY],*program_lines[PROGRAM_ROWS],*program_numbers[PROGRAM_ROWS];
static lv_obj_t *program_pagers[PROGRAM_TEXT_NEXT-PROGRAM_FILES_BACK+1];
static lv_obj_t *program_parent,*program_location,*program_range;
static program_item program_items[PROGRAM_LIST_CAPACITY];
static char program_directory[PROGRAM_DIRECTORY_SIZE],pending_program_directory[PROGRAM_DIRECTORY_SIZE];
static char program_name[PROGRAM_NAME_SIZE];
static unsigned program_count,program_history_count,pending_program_action;
static int program_intent;
static char program_filter[PROGRAM_FILTER_SIZE],pending_filter[PROGRAM_FILTER_SIZE];
static lv_obj_t *program_filter_button,*program_find,*line_panel,*line_digits,*line_open,*line_hint;
static unsigned long requested_line;
static unsigned line_length;
static bool by_block;
static lv_obj_t *seek_modes[2];
static bool program_busy,program_available,program_list_previous,program_list_next,program_text_next;
static program_cursor program_first,program_next,program_history[PROGRAM_HISTORY];
static program_file_stamp program_stamp;
static firmware_view_t firmware_view;
static firmware_info_t firmware_info;
void dashboard_set_firmware_info(const firmware_info_t *info) {
    if(info)firmware_info_set(&firmware_info,info->build,sizeof(info->build),
        info->sdk,sizeof(info->sdk),info->source,info->profile);
    else firmware_info_reset(&firmware_info);
    firmware_view_update(&firmware_view,&firmware_info);
}
static lv_obj_t *home_tool_id,*home_tool_name,*home_tool_code,*home_tool_radius;
enum { JOURNAL_PAGE_SIZE = 8 };
static unsigned home_count, log_page, log_pages;
static bool log_links_only;
static lv_obj_t *log_all, *log_links, *log_previous, *log_next;
static lv_obj_t *diag_state, *diag_fault, *diag_channel, *diag_frames, *diag_heap, *diag_latency;
static lv_obj_t *log_summary, *log_page_label;
static lv_obj_t *log_time[JOURNAL_PAGE_SIZE], *log_event[JOURNAL_PAGE_SIZE], *log_reason[JOURNAL_PAGE_SIZE];
static uint32_t metrics_revision, rendered_metrics, measured_fps, free_bytes;
static bool metrics_valid;
static lv_obj_t *resource_panel,*diag_left,*diag_right,*resource_lines[5];
enum { CAN_COUNTERS=6 };
typedef enum { DIAG_OVERVIEW, DIAG_RESOURCES, DIAG_CAN } diagnostics_page;
static diagnostics_page diag_page,requested_diag_page;
static bool diag_page_requested;
static lv_obj_t *diag_fixture,*diag_can_panel,*diag_can_state_label,*diag_can_link_label;
static lv_obj_t *diag_toggles[2],*diag_can_values[CAN_COUNTERS];
static void diag_page_request(lv_event_t *event) {
    requested_diag_page=(diagnostics_page)(uintptr_t)lv_event_get_user_data(event);
    diag_page_requested=true;
}

static lv_obj_t *override_slider, *override_value;
static bool override_pending;
static unsigned pending_override;
static lv_obj_t *frame_control,*coordinate_frame,*zero_targets[2],*zero_all_button,*zero_dialog;
static bool zero_requested,zero_close;
static event_t zero_action;
static lv_obj_t *status, *x_value, *z_value;
static lv_obj_t *can_badge, *controller_link;
static bool controller_online, wifi_online;
static lv_obj_t *increments[4], *rpm_value, *speed_value, *manual_rate_value;
LV_FONT_DECLARE(tv4_ru_14);
LV_FONT_DECLARE(tv4_ru_12);
LV_FONT_DECLARE(tv4_button_12);
LV_FONT_DECLARE(tv4_bold_24);
LV_IMAGE_DECLARE(tv4_icon_home);
LV_IMAGE_DECLARE(tv4_icon_code);
LV_IMAGE_DECLARE(tv4_icon_tool);
LV_IMAGE_DECLARE(tv4_icon_sliders);
LV_IMAGE_DECLARE(tv4_icon_pulse);
LV_IMAGE_DECLARE(tv4_icon_file);
LV_IMAGE_DECLARE(tv4_icon_layers);
LV_IMAGE_DECLARE(tv4_icon_wifi);
LV_IMAGE_DECLARE(tv4_icon_alert);
/* Only the LVGL owner consumes this bounded queue; callbacks never perform I/O. */
static event_t queue[8];
static unsigned read_pos, write_pos, used;
static event_t pending_fault;
static uint32_t dropped_events;
static uint32_t event_ms[8], touch_latency_ms;
static uint32_t render_start_ms, render_ms, frames, log_ms;
static void render_event(lv_event_t *ev) {
    if(lv_event_get_code(ev)==LV_EVENT_REFR_START) render_start_ms=lv_tick_get();
    if(lv_event_get_code(ev)==LV_EVENT_REFR_READY) {
        render_ms=lv_tick_elaps(render_start_ms); frames++;
        diagnostics_render(&diagnostics,render_ms);
    }
}
bool dashboard_post_event(event_t event) {
#if CONFIG_TV4_CL57_BENCH
    if(event==EV_STOP || event==EV_EMERGENCY || event==EV_DISCONNECT ||
       event==EV_TOUCH_FAULT || event==EV_DISPLAY_FAULT)
        tv4_cl57_request(CL57_STOP,0);
#endif
    if(event<EV_STEP || event>EV_ZERO_WORK_ALL) { pending_fault=EV_INVALID_FAULT; dropped_events++; return false; }
    if(used==8) { pending_fault=EV_QUEUE_FAULT; dropped_events++; diag_increment(&diagnostics.record.queue_drops); return false; }
    queue[write_pos]=event; event_ms[write_pos]=lv_tick_get();
    write_pos=(write_pos+1)%8; used++; return true;
}
/* Coalesce drag events; callbacks only capture the requested value. */
static void override_changed(lv_event_t *ev) {
    pending_override=(unsigned)lv_slider_get_value(lv_event_get_target(ev));
    override_pending=true;
}
static void request_zero(lv_event_t *ev) {
    zero_action=(event_t)(uintptr_t)lv_event_get_user_data(ev);zero_requested=true;
}
static void zero_decision(lv_event_t *ev) {
    if((uintptr_t)lv_event_get_user_data(ev))dashboard_post_event(zero_action);
    zero_close=true;
}
static void click(lv_event_t *ev) {
    dashboard_post_event((event_t)(uintptr_t)lv_event_get_user_data(ev));
}
static lv_obj_t *label(lv_obj_t *parent, const char *text, int x,int y,int w) {
    lv_obj_t *o=lv_label_create(parent); lv_label_set_text(o,text);
    lv_obj_set_pos(o,x,y); lv_obj_set_width(o,w); return o;
}
static lv_obj_t *panel(lv_obj_t *parent,int x,int y,int w,int h,uint32_t color) {
    lv_obj_t *o=lv_obj_create(parent); lv_obj_remove_style_all(o);
    lv_obj_set_pos(o,x,y); lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_bg_color(o,lv_color_hex(color),0);
    lv_obj_set_style_bg_grad_color(o,lv_color_hex(0x060e12),0);
    lv_obj_set_style_bg_grad_dir(o,LV_GRAD_DIR_VER,0);
    lv_obj_set_style_radius(o,8,0);
    lv_obj_set_style_border_width(o,1,0);
    lv_obj_set_style_border_color(o,lv_color_hex(0x344752),0);
    lv_obj_set_style_shadow_color(o,lv_color_hex(0x000000),0);
    lv_obj_set_style_shadow_width(o,10,0);
    lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE); return o;
}
static void line(lv_obj_t *p,int x,int y,int w,int h) {
    lv_obj_t *o=panel(p,x,y,w,h,0x344650);
    lv_obj_set_style_radius(o,0,0); lv_obj_set_style_shadow_width(o,0,0);
}
static void muted(lv_obj_t *o) { lv_obj_set_style_text_color(o,lv_color_hex(0xc1d6e8),0); }
static void icon(lv_obj_t *p,const lv_image_dsc_t *src,int x,int y,int size) {
    lv_obj_t *o=lv_image_create(p); lv_image_set_src(o,src);
    lv_obj_set_pos(o,x,y); lv_image_set_scale(o,size*256/24);
    lv_image_set_pivot(o,0,0);
}
static lv_obj_t *button(lv_obj_t *root,string_id id,int e,int x,int y,int w,int h,bool active) {
    lv_obj_t *b=lv_button_create(root); lv_obj_remove_style_all(b);
    lv_obj_set_pos(b,x,y); lv_obj_set_size(b,w,h);
    lv_obj_set_style_radius(b,7,0); lv_obj_set_style_bg_opa(b,LV_OPA_COVER,0);
    lv_obj_set_style_bg_color(b,lv_color_hex(e==EV_STOP?0xfc193d:active?0x009fff:0x354451),0);
    lv_obj_set_style_bg_grad_color(b,lv_color_hex(e==EV_STOP?0xa50017:active?0x0052bb:0x111c25),0);
    lv_obj_set_style_bg_grad_dir(b,LV_GRAD_DIR_VER,0);
    lv_obj_set_style_border_width(b,1,0);
    lv_obj_set_style_border_color(b,lv_color_hex(active?0x27d3ff:0x657d91),0);
    lv_obj_set_style_shadow_color(b,lv_color_hex(active?0x009cff:0x000000),0);
    lv_obj_set_style_shadow_width(b,active?12:(h<=34?8:13),0);
    lv_obj_set_style_shadow_offset_y(b,active?0:(h<=34?2:5),0);
    lv_obj_set_style_shadow_opa(b,active?LV_OPA_50:LV_OPA_90,0);
    lv_obj_set_style_bg_color(b,lv_color_hex(0x1486b0),LV_STATE_PRESSED);
    lv_obj_set_style_text_color(b,lv_color_hex(0xffffff),0);
    lv_obj_set_style_text_font(b,&tv4_button_12,0);
    lv_obj_set_style_shadow_width(b,3,LV_STATE_PRESSED);
    lv_obj_set_style_shadow_offset_y(b,1,LV_STATE_PRESSED);
    lv_obj_t *l=lv_label_create(b); lv_label_set_text(l,tr(0,id)); lv_obj_center(l);
    /* Thin inset highlight gives the bezel a lit top edge without a bitmap. */
    lv_obj_t *highlight=lv_obj_create(b); lv_obj_remove_style_all(highlight);
    lv_obj_set_pos(highlight,5,1); lv_obj_set_size(highlight,w-10,1);
    lv_obj_set_style_bg_color(highlight,lv_color_hex(active?0x8de6ff:0xb5c8d9),0);
    lv_obj_set_style_bg_opa(highlight,active?LV_OPA_70:LV_OPA_30,0);
    lv_obj_remove_flag(highlight,LV_OBJ_FLAG_CLICKABLE);
    if(e>=0) lv_obj_add_event_cb(b,click,LV_EVENT_CLICKED,(void *)(uintptr_t)e);
    else lv_obj_remove_flag(b,LV_OBJ_FLAG_CLICKABLE);
    return b;
}
static void update_zero_dialog(void) {
    if(zero_close || view!=VIEW_HOME || model.mode!=SIMULATION || model.connected) {
        if(zero_dialog) { lv_obj_delete(zero_dialog);zero_dialog=NULL; }
        zero_requested=false;zero_close=false;return;
    }
    if(!zero_requested || zero_dialog)return;
    zero_requested=false;
    zero_dialog=panel(lv_layer_top(),89,56,705,347,0x101f2d);
    lv_obj_set_style_text_font(zero_dialog,&tv4_ru_12,0);
    lv_obj_set_style_text_color(zero_dialog,lv_color_hex(0xf1f7ff),0);
    string_id id=zero_action==EV_ZERO_WORK_X?S_ZERO_WORK_X:zero_action==EV_ZERO_WORK_Z?S_ZERO_WORK_Z:S_ZERO_WORK_ALL;
    lv_obj_t *title=label(zero_dialog,tr(NULL,id),24,80,657);
    lv_obj_set_style_text_font(title,&tv4_ru_20,0);lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_t *note=label(zero_dialog,tr(NULL,S_WORK_ZERO_NOTE),24,140,657);
    lv_obj_set_style_text_align(note,LV_TEXT_ALIGN_CENTER,0);
    string_id ids[]={S_CANCEL,S_ACCEPT};
    for(unsigned i=0;i<2;i++) {
        lv_obj_t *b=button(zero_dialog,ids[i],-1,105+(int)i*275,230,220,44,i==1);
        lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(b,zero_decision,LV_EVENT_CLICKED,(void *)(uintptr_t)i);
    }
}
static const char *fault_text(fault_t fault) {
    static const string_id ids[]={S_FAULT_NONE,S_FAULT_EMERGENCY,S_FAULT_PROTOCOL,S_FAULT_QUEUE,S_FAULT_TOUCH,S_FAULT_DISPLAY,S_FAULT_INVALID};
    return tr(0,(unsigned)fault<sizeof(ids)/sizeof(*ids)?ids[fault]:S_FAULT_INVALID);
}
static const char *state_text(hmi_mode_t mode) {
    switch(mode) {
    case DISCONNECTED:return tr(0,S_DISCONNECTED);
    case READY:return tr(0,S_READY);
    case HOLD:return tr(0,S_PAUSE);
    case FAULT:return tr(0,S_FAULT);
    default:return tr(0,S_SIM);
    }
}
static void nav_event(lv_event_t *event) {
    dashboard_set_view((dashboard_view_t)(uintptr_t)lv_event_get_user_data(event));
}
bool dashboard_set_view(dashboard_view_t requested) {
    if((unsigned)requested>=VIEW_COUNT)return false;
#if CONFIG_TV4_CL57_BENCH
    if(view==VIEW_CL57 && requested!=view)tv4_cl57_request(CL57_STOP,0);
#endif
    pending_view=requested; view_requested=true; return true;
}
dashboard_view_t dashboard_get_view(void) { return view; }

typedef struct {
    const char *size;
    /* Metric values are micrometres. NPT stores twice the threads per inch
     * to represent 11.5 exactly. Other inch rows store integer TPI. */
    uint16_t variants[THREAD_VARIANTS];
} thread_row;
static const thread_row metric_threads[] = {
    {"M3", {500, 350}}, {"M4", {700, 500}}, {"M5", {800, 500}},
    {"M6", {1000, 750}}, {"M8", {1250, 1000, 750}}, {"M10", {1500, 1250, 1000, 750}},
    {"M12", {1750, 1500, 1250, 1000}}, {"M14", {2000, 1500, 1000}},
    {"M16", {2000, 1500, 1000}}, {"M18", {2500, 2000, 1500, 1000}},
    {"M20", {2500, 2000, 1500, 1000}}, {"M22", {2500, 2000, 1500, 1000}},
    {"M24", {3000, 2000, 1500}}, {"M27", {3000, 2000, 1500}},
    {"M30", {3500, 2000, 1500}}, {"M33", {3500, 2000, 1500}},
    {"M36", {4000, 3000, 2000, 1500}},
};
static const thread_row unified_threads[] = {
    {"1/4", {20, 28}}, {"5/16", {18, 24}}, {"3/8", {16, 24}}, {"7/16", {14, 20}},
    {"1/2", {13, 20}}, {"9/16", {12, 18}}, {"5/8", {11, 18}}, {"3/4", {10, 16}},
    {"7/8", {9, 14}}, {"1", {8, 12}},
};
static const thread_row pipe_threads[] = {
    {"G 1/8", {28}}, {"G 1/4", {19}}, {"G 3/8", {19}}, {"G 1/2", {14}}, {"G 3/4", {14}},
    {"G 1", {11}}, {"G 1 1/4", {11}}, {"G 1 1/2", {11}}, {"G 2", {11}},
};
static const thread_row trapezoid_threads[]={
    {"Tr 8", {1500}}, {"Tr 10", {2000}}, {"Tr 12", {3000}}, {"Tr 16", {4000}},
    {"Tr 20", {4000}}, {"Tr 24", {5000}}, {"Tr 30", {6000}}, {"Tr 40", {7000}},
};
static const thread_row bspt_threads[]={
    {"R 1/8", {28}}, {"R 1/4", {19}}, {"R 3/8", {19}}, {"R 1/2", {14}}, {"R 3/4", {14}},
    {"R 1", {11}}, {"R 1 1/4", {11}}, {"R 1 1/2", {11}}, {"R 2", {11}},
};
static const thread_row npt_threads[]={
    {"1/8 NPT", {54}}, {"1/4 NPT", {36}}, {"3/8 NPT", {36}}, {"1/2 NPT", {28}}, {"3/4 NPT", {28}},
    {"1 NPT", {23}}, {"1 1/4 NPT", {23}}, {"1 1/2 NPT", {23}}, {"2 NPT", {23}},
};
static const struct {
    const thread_row *rows;
    unsigned count;
    string_id tab;
} thread_groups[THREAD_GROUPS] = {
    [THREAD_METRIC]={metric_threads, sizeof(metric_threads)/sizeof(*metric_threads), S_THREADS_METRIC},
    [THREAD_UNIFIED]={unified_threads, sizeof(unified_threads)/sizeof(*unified_threads), S_THREADS_UN},
    [THREAD_PIPE]={pipe_threads, sizeof(pipe_threads)/sizeof(*pipe_threads), S_THREADS_PIPE},
    [THREAD_TRAPEZOID]={trapezoid_threads, sizeof(trapezoid_threads)/sizeof(*trapezoid_threads), S_THREADS_TR},
    [THREAD_BSPT]={bspt_threads, sizeof(bspt_threads)/sizeof(*bspt_threads), S_THREADS_BSPT},
    [THREAD_NPT]={npt_threads, sizeof(npt_threads)/sizeof(*npt_threads), S_THREADS_NPT},
};

static void threads_group_event(lv_event_t *event) {
    unsigned group=(unsigned)(uintptr_t)lv_event_get_user_data(event);
    if(group==threads_group)return;
    threads_group=group;
    threads_page=threads_size=threads_variant=0;
    threads_dirty=true;
}

static void threads_page_event(lv_event_t *event) {
    bool next=(uintptr_t)lv_event_get_user_data(event)!=0;
    if(next && (threads_page+1)*THREADS_PER_PAGE<thread_groups[threads_group].count) threads_page++;
    else if(!next && threads_page) threads_page--;
    else return;
    threads_size=threads_page*THREADS_PER_PAGE;
    threads_variant=0;
    threads_dirty=true;
}

static void threads_size_event(lv_event_t *event) {
    unsigned size=threads_page*THREADS_PER_PAGE+(unsigned)(uintptr_t)lv_event_get_user_data(event);
    if(size>=thread_groups[threads_group].count || size==threads_size)return;
    threads_size=size;
    threads_variant=0;
    threads_dirty=true;
}

static void threads_variant_event(lv_event_t *event) {
    unsigned variant=(unsigned)(uintptr_t)lv_event_get_user_data(event);
    if(!thread_groups[threads_group].rows[threads_size].variants[variant])return;
    threads_variant=variant;
    threads_dirty=true;
}

static void threads_turn_event(lv_event_t *event) {
    threads_turn_index=(unsigned)(uintptr_t)lv_event_get_user_data(event);
    threads_dirty=true;
}

static void threads_profile_event(lv_event_t *event) {
    (void)event;
    threads_show_profile=!threads_show_profile;
    threads_dirty=true;
}

static void refresh_thread_detail(void) {
    const thread_row *row=&thread_groups[threads_group].rows[threads_size];
    unsigned value=row->variants[threads_variant];
    unsigned turns=threads_turns[threads_turn_index];
    unsigned pitch=value, travel=value*turns;
    bool metric_pitch=threads_group==THREAD_METRIC || threads_group==THREAD_TRAPEZOID;
    unsigned tpi_scale=threads_group==THREAD_NPT?2:1;
    if(!metric_pitch) {
        unsigned inch=25400u*tpi_scale;
        pitch=(inch+value/2u)/value;
        travel=(inch*turns+value/2u)/value;
    }
    lv_label_set_text_static(threads_designation,row->size);
    lv_label_set_text_fmt(threads_pitch,"%u,%03u",pitch/1000u,pitch%1000u);
    lv_label_set_text_fmt(threads_travel,"%u,%03u",travel/1000u,travel%1000u);
    bool multiple_steps=row->variants[1]!=0;
    bool display_tpi=threads_group==THREAD_PIPE || threads_group==THREAD_BSPT || threads_group==THREAD_NPT;
    lv_obj_update_flag(threads_options,LV_OBJ_FLAG_HIDDEN,!multiple_steps && !display_tpi);
    if(display_tpi)lv_label_set_text_fmt(threads_options,"%s · %u%s",tr(NULL,S_THREADS_TPI),
                                         value/tpi_scale,value%tpi_scale?",5":"");
    else if(multiple_steps)lv_label_set_text_static(threads_options,tr(NULL,S_THREADS_PITCH_OPTIONS));
    for(unsigned i=0;i<THREAD_VARIANTS;i++) {
        lv_obj_t *button=threads_variants[i];
        unsigned variant=row->variants[i];
        if(!variant || !multiple_steps) {
            lv_obj_add_flag(button,LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(button,LV_OBJ_FLAG_HIDDEN);
        lv_obj_t *caption=lv_obj_get_child(button,0);
        if(metric_pitch)lv_label_set_text_fmt(caption,"%u,%03u",variant/1000u,variant%1000u);
        else lv_label_set_text_fmt(caption,"%s · %u TPI",i?"UNF":"UNC",variant);
        lv_obj_set_state(button,LV_STATE_CHECKED,i==threads_variant);
    }
    for(unsigned i=0;i<THREAD_TURN_OPTIONS;i++)
        lv_obj_set_state(threads_turn_buttons[i],LV_STATE_CHECKED,i==threads_turn_index);

    lv_obj_update_flag(threads_calculator,LV_OBJ_FLAG_HIDDEN,threads_show_profile);
    lv_obj_update_flag(threads_profile_graph,LV_OBJ_FLAG_HIDDEN,!threads_show_profile);
    lv_obj_update_flag(threads_profile_caption,LV_OBJ_FLAG_HIDDEN,!threads_show_profile);
    lv_label_set_text_static(lv_obj_get_child(threads_profile_button,0),
                             tr(NULL,threads_show_profile?S_THREADS_BACK_TO_TRAVEL:S_THREADS_PROFILE));
    if(threads_show_profile) {
        int graph_top=multiple_steps?127:70;
        lv_obj_set_y(threads_profile_graph,graph_top);
        lv_obj_set_height(threads_profile_graph,203-graph_top);
        static const string_id captions[]={S_THREADS_SECTION_M,S_THREADS_SECTION_UN,S_THREADS_SECTION_G,
                                           S_THREADS_SECTION_TR,S_THREADS_SECTION_BSPT,S_THREADS_SECTION_NPT};
        static const profile_thread_form forms[]={PROFILE_THREAD_60,PROFILE_THREAD_60,
            PROFILE_THREAD_WHITWORTH,PROFILE_THREAD_TRAPEZOID,PROFILE_THREAD_BSPT,PROFILE_THREAD_NPT};
        profile_thread_outline(&thread_outline,forms[threads_group],pitch);
        lv_label_set_text_static(threads_profile_caption,tr(NULL,captions[threads_group]));
        lv_obj_invalidate(threads_profile_graph);
    }
}

static void refresh_threads(void) {
    threads_dirty=false;
    unsigned count=thread_groups[threads_group].count;
    for(unsigned i=0;i<THREAD_GROUPS;i++) lv_obj_set_state(threads_tabs[i],LV_STATE_CHECKED,i==threads_group);
    for(unsigned i=0;i<THREADS_PER_PAGE;i++) {
        unsigned index=threads_page*THREADS_PER_PAGE+i;
        lv_obj_t *button=threads_sizes[i];
        if(index>=count) {
            lv_obj_add_flag(button,LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(button,LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_static(lv_obj_get_child(button,0),thread_groups[threads_group].rows[index].size);
        lv_obj_set_state(button,LV_STATE_CHECKED,index==threads_size);
    }
    unsigned pages=(count+THREADS_PER_PAGE-1)/THREADS_PER_PAGE;
    lv_label_set_text_fmt(threads_page_label,"%u / %u",threads_page+1,pages);
    lv_obj_set_state(threads_previous,LV_STATE_DISABLED,threads_page==0);
    lv_obj_set_state(threads_next,LV_STATE_DISABLED,threads_page+1==pages);
    refresh_thread_detail();
}

static lv_obj_t *catalog_button(lv_obj_t *parent,string_id caption,int x,int y,int w,
                               lv_event_cb_t click,unsigned index) {
    lv_obj_t *choice=button(parent,caption,-1,x,y,w,44,false);
    lv_obj_add_flag(choice,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(choice,lv_color_hex(0x008adf),LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(choice,lv_color_hex(0x0052a4),LV_STATE_CHECKED);
    lv_obj_set_style_border_color(choice,lv_color_hex(0x27d3ff),LV_STATE_CHECKED);
    lv_obj_add_event_cb(choice,click,LV_EVENT_CLICKED,(void *)(uintptr_t)index);
    return choice;
}

static void create_threads(lv_obj_t *root) {
    threads_panel=panel(root,89,56,705,347,0x14212b);
    lv_obj_t *heading=label(threads_panel,tr(NULL,S_THREADS),16,11,326);
    lv_obj_set_style_text_font(heading,&tv4_ru_20,0);
    lv_obj_t *back=button(threads_panel,S_THREADS_BACK,-1,510,7,178,44,false);
    lv_obj_add_flag(back,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back,nav_event,LV_EVENT_CLICKED,(void *)(uintptr_t)VIEW_TOOLS);
    threads_profile_button=catalog_button(threads_panel,S_THREADS_PROFILE,347,7,152,threads_profile_event,0);
    muted(label(threads_panel,tr(NULL,S_THREADS_NOTE),16,39,324));
    const int gap=4,tab_width=(672-(THREAD_GROUPS-1)*gap)/THREAD_GROUPS;
    for(unsigned i=0;i<THREAD_GROUPS;i++)
        threads_tabs[i]=catalog_button(threads_panel,thread_groups[i].tab,
                                       16+(tab_width+gap)*(int)i,60,tab_width,threads_group_event,i);
    for(unsigned i=0;i<THREADS_PER_PAGE;i++)
        threads_sizes[i]=catalog_button(threads_panel,S_EMPTY,16,110+47*(int)i,191,threads_size_event,i);
    threads_previous=catalog_button(threads_panel,S_PREVIOUS,16,299,68,threads_page_event,0);
    threads_next=catalog_button(threads_panel,S_NEXT,139,299,68,threads_page_event,1);
    lv_obj_set_style_opa(threads_previous,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_set_style_opa(threads_next,LV_OPA_50,LV_STATE_DISABLED);
    threads_page_label=label(threads_panel,"",85,316,53);
    lv_obj_set_style_text_align(threads_page_label,LV_TEXT_ALIGN_CENTER,0);

    lv_obj_t *detail=panel(threads_panel,217,110,471,233,0x1a2935);
    threads_designation=label(detail,"",16,9,219);
    lv_obj_set_style_text_font(threads_designation,&tv4_ru_20,0);
    muted(label(detail,tr(NULL,S_THREADS_PITCH),309,9,144));
    threads_pitch=label(detail,"",309,27,144);
    lv_obj_set_style_text_font(threads_pitch,&tv4_ru_20,0);
    threads_options=label(detail,"",16,49,238);muted(threads_options);
    for(unsigned i=0;i<THREAD_VARIANTS;i++)
        threads_variants[i]=catalog_button(detail,S_EMPTY,16+112*(int)i,69,105,threads_variant_event,i);

    line(detail,16,122,439,1);
    threads_calculator=lv_obj_create(detail);
    lv_obj_remove_style_all(threads_calculator);
    lv_obj_remove_flag(threads_calculator,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(threads_calculator,0,127);
    lv_obj_set_size(threads_calculator,471,106);
    muted(label(threads_calculator,tr(NULL,S_THREADS_REVOLUTIONS),16,7,250));
    muted(label(threads_calculator,tr(NULL,S_THREADS_TRAVEL),309,7,145));
    for(unsigned i=0;i<THREAD_TURN_OPTIONS;i++) {
        threads_turn_buttons[i]=catalog_button(threads_calculator,S_EMPTY,16+76*(int)i,28,70,threads_turn_event,i);
        lv_label_set_text_fmt(lv_obj_get_child(threads_turn_buttons[i],0),"%u",threads_turns[i]);
    }
    threads_travel=label(threads_calculator,"",309,28,144);
    lv_obj_set_style_text_font(threads_travel,&tv4_ru_20,0);
    muted(label(threads_calculator,tr(NULL,S_THREADS_SINGLE_START),16,80,439));
    threads_profile_graph=panel(detail,16,127,439,76,0x07131e);
    profile_preview_attach(threads_profile_graph,&thread_outline);
    threads_profile_caption=label(detail,"",16,207,439);
    muted(threads_profile_caption);
    lv_obj_add_flag(threads_profile_graph,LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(threads_profile_caption,LV_OBJ_FLAG_HIDDEN);
    threads_dirty=true;
}

static void format_mm(int32_t um,char *buffer,size_t capacity) {
    unsigned long magnitude=(unsigned long)(um<0?-(int64_t)um:um);
    snprintf(buffer,capacity,"%s%lu,%03lu",um<0?"-":"",magnitude/1000,magnitude%1000);
}

static void parts_group_event(lv_event_t *event) {
    part_group group=(part_group)(uintptr_t)lv_event_get_user_data(event);
    if(group==parts_group)return;
    parts_group=group;
    parts_index=parts_page=0;
    parts_end_view=false;parts_dirty=true;
}

static void parts_page_event(lv_event_t *event) {
    bool next=(uintptr_t)lv_event_get_user_data(event)!=0;
    if(next && (parts_page+1)*PARTS_PER_PAGE<part_catalog_count(parts_group))parts_page++;
    else if(!next && parts_page)parts_page--;
    else return;
    parts_index=parts_page*PARTS_PER_PAGE;
    parts_dirty=true;
}

static void parts_select_event(lv_event_t *event) {
    unsigned item=parts_page*PARTS_PER_PAGE+(unsigned)(uintptr_t)lv_event_get_user_data(event);
    if(item>=part_catalog_count(parts_group) || item==parts_index)return;
    parts_index=item;
    parts_dirty=true;
}

static void parts_cone_event(lv_event_t *event) {
    unsigned choice=(unsigned)(uintptr_t)lv_event_get_user_data(event);
    if(choice<CONE_OPTIONS)parts_diameter=choice;
    else if(parts_group==PART_MORSE)parts_morse_length=choice-CONE_OPTIONS;
    else parts_length=choice-CONE_OPTIONS;
    parts_dirty=true;
}

static void parts_view_event(lv_event_t *event) {
    (void)event;
    parts_end_view=!parts_end_view;
    parts_dirty=true;
}

static void refresh_parts(void) {
    parts_dirty=false;
    static const string_id sources[]={S_PART_CONE_REF,S_PART_SPHERE_REF,S_PART_BEARING_REF,
                                      S_PART_WASHER_REF,S_PART_MORSE_REF};
    static const string_id formats[]={S_PART_CONE_DIMS,S_PART_SPHERE_DIMS,S_PART_BEARING_DIMS,
                                      S_PART_WASHER_DIMS,S_PART_CONE_DIMS};
    unsigned count=(unsigned)part_catalog_count(parts_group);
    unsigned pages=(count+PARTS_PER_PAGE-1)/PARTS_PER_PAGE;
    for(unsigned i=0;i<PART_GROUPS;i++)lv_obj_set_state(parts_tabs[i],LV_STATE_CHECKED,i==parts_group);
    for(unsigned i=0;i<PARTS_PER_PAGE;i++) {
        unsigned index=parts_page*PARTS_PER_PAGE+i;
        const char *name=part_catalog_designation(parts_group,index);
        lv_obj_update_flag(parts_buttons[i],LV_OBJ_FLAG_HIDDEN,name==NULL);
        if(name)lv_label_set_text_static(lv_obj_get_child(parts_buttons[i],0),name);
        lv_obj_set_state(parts_buttons[i],LV_STATE_CHECKED,index==parts_index);
    }
    lv_label_set_text_fmt(parts_page_label,"%u / %u",parts_page+1,pages);
    lv_obj_set_state(parts_previous,LV_STATE_DISABLED,parts_page==0);
    lv_obj_set_state(parts_next,LV_STATE_DISABLED,parts_page+1==pages);
    lv_label_set_text_static(parts_header,part_catalog_designation(parts_group,parts_index));
    if(parts_group!=PART_GROOVE)lv_label_set_text_static(parts_source,tr(NULL,sources[parts_group]));

    bool morse=parts_group==PART_MORSE;
    bool cone=parts_group==PART_CONE || morse;
    unsigned length_index=morse?parts_morse_length:parts_length;
    const unsigned *lengths=morse?morse_lengths:cone_lengths;
    bool ring=parts_group==PART_BEARING || parts_group==PART_WASHER;
    lv_obj_update_flag(parts_cone_controls,LV_OBJ_FLAG_HIDDEN,!cone);
    lv_obj_update_flag(parts_view_toggle,LV_OBJ_FLAG_HIDDEN,!ring);
    lv_label_set_text_static(lv_obj_get_child(parts_view_toggle,0),tr(NULL,parts_end_view?S_PART_SECTION:S_PART_END));
    lv_obj_set_width(parts_shape,cone?255:439);
    lv_obj_update_flag(parts_small_label,LV_OBJ_FLAG_HIDDEN,morse);
    lv_obj_set_y(parts_length_label,morse?0:72);
    lv_label_set_text_static(parts_length_label,tr(NULL,morse?S_PART_SEGMENT_LENGTH:S_PART_LENGTH));
    for(unsigned i=0;i<CONE_OPTIONS;i++) {
        lv_obj_update_flag(parts_diameters[i],LV_OBJ_FLAG_HIDDEN,morse);
        lv_obj_set_y(parts_lengths[i],morse?18:92);
        lv_label_set_text_fmt(lv_obj_get_child(parts_lengths[i],0),"%u",lengths[i]);
        lv_obj_set_state(parts_lengths[i],LV_STATE_CHECKED,i==length_index);
        lv_obj_set_state(parts_diameters[i],LV_STATE_CHECKED,i==parts_diameter);
    }

    if(parts_group==PART_GROOVE) {
        part_groove_dimensions geometry;
        if(!part_catalog_groove(parts_index,&geometry,&parts_outline))return;
        char nominal[20],low[20],high[20],width[20];
        format_mm((int32_t)geometry.base_um,nominal,sizeof(nominal));
        format_mm((int32_t)geometry.groove_min_um,low,sizeof(low));
        format_mm((int32_t)geometry.groove_max_um,high,sizeof(high));
        format_mm((int32_t)geometry.width_min_um,width,sizeof(width));
        lv_label_set_text_static(parts_source,tr(NULL,geometry.bore?S_PART_BORE_GROOVE:S_PART_SHAFT_GROOVE));
        lv_label_set_text_fmt(parts_dimensions,tr(NULL,S_PART_GROOVE_DIMS),nominal,low,high,width);
        lv_obj_invalidate(parts_shape);
        return;
    }

    part_dimensions dimensions;
    if(!part_catalog_preview(parts_group,parts_index,cone_diameters[parts_diameter]*1000,
                             lengths[length_index]*1000,&dimensions,&parts_outline))return;
    if(ring && parts_end_view)part_catalog_end_view(parts_group,parts_index,&parts_outline);
    char outer[20],inner[20],length[20];
    format_mm((int32_t)dimensions.outside_um,outer,sizeof(outer));
    format_mm((int32_t)dimensions.length_um,length,sizeof(length));
    if(parts_group==PART_SPHERE) {
        format_mm((int32_t)(dimensions.outside_um/2),inner,sizeof(inner));
        lv_label_set_text_fmt(parts_dimensions,tr(NULL,formats[parts_group]),outer,inner);
    } else {
        format_mm((int32_t)dimensions.inside_um,inner,sizeof(inner));
        lv_label_set_text_fmt(parts_dimensions,tr(NULL,formats[parts_group]),inner,outer,length);
    }
    lv_obj_invalidate(parts_shape);
}

static void create_parts(lv_obj_t *root) {
    parts_panel=panel(root,89,56,705,347,0x14212b);
    lv_obj_t *title=label(parts_panel,tr(NULL,S_PARTS),16,11,326);
    lv_obj_set_style_text_font(title,&tv4_ru_20,0);
    muted(label(parts_panel,tr(NULL,S_PARTS_NOTE),16,39,324));
    lv_obj_t *back=button(parts_panel,S_THREADS_BACK,-1,510,7,178,44,false);
    lv_obj_add_flag(back,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back,nav_event,LV_EVENT_CLICKED,(void *)(uintptr_t)VIEW_TOOLS);
    const string_id tabs[]={S_PART_CONES,S_PART_SPHERES,S_PART_BEARINGS,S_PART_WASHERS,S_PART_MORSE,S_PART_GROOVES};
    const int gap=4, tab_width=(672-(PART_GROUPS-1)*gap)/PART_GROUPS;
    for(unsigned i=0;i<PART_GROUPS;i++)
        parts_tabs[i]=catalog_button(parts_panel,tabs[i],16+(tab_width+gap)*(int)i,60,tab_width,parts_group_event,i);
    for(unsigned i=0;i<PARTS_PER_PAGE;i++)
        parts_buttons[i]=catalog_button(parts_panel,S_EMPTY,16,110+47*(int)i,191,parts_select_event,i);
    parts_previous=catalog_button(parts_panel,S_PREVIOUS,16,299,68,parts_page_event,0);
    parts_next=catalog_button(parts_panel,S_NEXT,139,299,68,parts_page_event,1);
    lv_obj_set_style_opa(parts_previous,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_set_style_opa(parts_next,LV_OPA_50,LV_STATE_DISABLED);
    parts_page_label=label(parts_panel,"",85,316,53);
    lv_obj_set_style_text_align(parts_page_label,LV_TEXT_ALIGN_CENTER,0);

    lv_obj_t *detail=panel(parts_panel,217,110,471,233,0x1a2935);
    parts_header=label(detail,"",16,9,246);
    lv_obj_set_style_text_font(parts_header,&tv4_ru_20,0);
    parts_source=label(detail,"",16,38,285);muted(parts_source);
    parts_view_toggle=catalog_button(detail,S_PART_END,309,9,146,parts_view_event,0);
    parts_shape=panel(detail,16,62,439,122,0x07131e);
    profile_preview_attach(parts_shape,&parts_outline);
    parts_dimensions=label(detail,"",16,198,439);
    lv_obj_set_style_text_font(parts_dimensions,&tv4_ru_14,0);

    parts_cone_controls=lv_obj_create(detail);
    lv_obj_remove_style_all(parts_cone_controls);
    lv_obj_remove_flag(parts_cone_controls,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(parts_cone_controls,284,48);
    lv_obj_set_size(parts_cone_controls,171,143);
    parts_small_label=label(parts_cone_controls,tr(NULL,S_PART_SMALL_D),0,0,171);muted(parts_small_label);
    parts_length_label=label(parts_cone_controls,tr(NULL,S_PART_LENGTH),0,72,171);muted(parts_length_label);
    for(unsigned i=0;i<CONE_OPTIONS;i++) {
        parts_diameters[i]=catalog_button(parts_cone_controls,S_EMPTY,56*(int)i,18,51,parts_cone_event,i);
        parts_lengths[i]=catalog_button(parts_cone_controls,S_EMPTY,56*(int)i,92,51,parts_cone_event,i+CONE_OPTIONS);
        lv_label_set_text_fmt(lv_obj_get_child(parts_diameters[i],0),"%u",cone_diameters[i]);
        lv_label_set_text_fmt(lv_obj_get_child(parts_lengths[i],0),"%u",cone_lengths[i]);
    }
    parts_dirty=true;
}

#if CONFIG_TV4_CL57_BENCH
#include "cl57_view.inc"
bool dashboard_drive_healthy(void)
{
    return model.fault==F_NONE && !model.emergency && model.mode!=FAULT;
}
#endif

static void create_settings(lv_obj_t *root) {
    settings_panel=panel(root,89,56,705,347,0x14212b);
    lv_obj_t *title=label(settings_panel,tr(NULL,S_SETTINGS),18,14,665);
    lv_obj_set_style_text_font(title,&tv4_ru_20,0);
    muted(label(settings_panel,tr(NULL,S_SETTINGS_HINT),18,49,665));
#if CONFIG_TV4_CL57_BENCH
    lv_obj_t *drive=button(settings_panel,S_CL57_TITLE,-1,18,265,669,64,false);
    lv_obj_add_flag(drive,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(drive,nav_event,LV_EVENT_CLICKED,(void *)(uintptr_t)VIEW_CL57);
#endif
    const string_id names[]={S_SETTINGS_WIFI,S_FW_TITLE};
    const dashboard_view_t targets[]={VIEW_WIFI,VIEW_FIRMWARE};
    const lv_image_dsc_t *icons[]={&tv4_icon_wifi,&tv4_icon_layers};
    for(unsigned i=0;i<2;i++) {
        lv_obj_t *b=button(settings_panel,names[i],-1,18,100+(int)i*90,669,66,false);
        lv_obj_t *caption=lv_obj_get_child(b,0);
        lv_obj_set_style_text_font(caption,&tv4_ru_14,0);
        lv_obj_align(caption,LV_ALIGN_LEFT_MID,56,0);
        icon(b,icons[i],20,22,22);
        lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(b,nav_event,LV_EVENT_CLICKED,(void *)(uintptr_t)targets[i]);
    }
}
static void page_event(lv_event_t *event) {
    bool next = (uintptr_t)lv_event_get_user_data(event) != 0;
    if(next && log_page+1 < log_pages) log_page++;
    else if(!next && log_page) log_page--;
    else return;
    view_valid=false;
}

static void journal_filter_event(lv_event_t *event) {
    bool links_only = (uintptr_t)lv_event_get_user_data(event) != 0;
    if(log_links_only == links_only) return;
    log_links_only = links_only;
    log_page = 0;
    view_valid = false;
}
static void program_click(lv_event_t *event) {
    if(!program_busy)
        program_intent=(int)(uintptr_t)lv_event_get_user_data(event);
}
static void program_plot_visibility(bool show) {
    program_showing_plot=show;
    if(show) {
        lv_obj_add_flag(program_text_panel,LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(program_graph_panel,LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(program_graph_panel,LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(program_text_panel,LV_OBJ_FLAG_HIDDEN);
    }
    lv_label_set_text_static(lv_obj_get_child(program_show_plot,0),
                            tr(NULL,show?S_PROGRAM_BACK_TO_TEXT:S_PROGRAM_PLOT));
}

/* Work in screen pixels. Compare the projection onto each finite segment,
 * so an extension beyond an endpoint cannot steal the touch from a nearby arc. */
static int plot_distance(unsigned index,int x,int y) {
    const lv_point_precise_t p=program_plot_points[index-1].pixel;
    const lv_point_precise_t q=program_plot_points[index].pixel;
    int dx=(int)q.x-(int)p.x,dy=(int)q.y-(int)p.y;
    int rx=x-(int)p.x,ry=y-(int)p.y;
    int square=dx*dx+dy*dy;
    int dot=rx*dx+ry*dy;
    if(dot<=0)return rx*rx+ry*ry; /* Also handles a subpixel segment. */
    if(dot>=square)return (rx-dx)*(rx-dx)+(ry-dy)*(ry-dy);
    int64_t cross=(int64_t)rx*dy-(int64_t)ry*dx;
    return (int)((cross*cross+square/2)/square);
}

static unsigned program_block_end(unsigned point) {
    while(point && point+1<program_plot_count &&
          program_plot_points[point+1].source.line==program_plot_points[point].source.line)
        ++point;
    return point;
}

static void pick_program_move(lv_event_t *event) {
    if(program_busy || !program_showing_plot || !program_plot_count)return;
    lv_indev_t *touch=lv_event_get_indev(event);
    if(!touch || lv_indev_get_type(touch)!=LV_INDEV_TYPE_POINTER)return;
    lv_point_t where;
    lv_area_t area;
    lv_indev_get_point(touch,&where);
    lv_obj_get_coords(program_graph,&area);
    if(where.x<area.x1 || where.x>area.x2 || where.y<area.y1 || where.y>area.y2)return;
    int best=16*16+1;
    unsigned selected=0;
    for(unsigned i=1;i<program_plot_count;i++) {
        int score=plot_distance(i,where.x-area.x1,where.y-area.y1);
        if(score<best) {best=score;selected=i;}
    }
    /* Empty space restores the overview. Arc fragments form one move. */
    program_pick=program_block_end(selected);
    program_intent=PROGRAM_PICK;
}

/* Use the central chord of the selected block so a full circle still
 * indicates direction. Ignore subpixel moves rather than guessing a heading. */
static void draw_program_direction(lv_layer_t *layer,const lv_area_t *bounds,unsigned first) {
    unsigned mid=first+(program_selected-first)/2;
    lv_point_precise_t a=program_plot_points[mid-1].pixel,b=program_plot_points[mid].pixel;
    int dx=b.x-a.x,dy=b.y-a.y;
    int span=LV_MAX(LV_ABS(dx),LV_ABS(dy));
    if(span<10)return;
    int x=bounds->x1+(a.x+b.x)/2,y=bounds->y1+(a.y+b.y)/2;
    lv_draw_line_dsc_t arrow;
    lv_draw_line_dsc_init(&arrow);
    arrow.width=3;
    arrow.color=lv_color_hex(0xffc155);
    arrow.p1.x=x+5*dx/span;
    arrow.p1.y=y+5*dy/span;
    for(int side=-1;side<=1;side+=2) {
        arrow.p2.x=x-(5*dx+side*6*dy)/span;
        arrow.p2.y=y-(5*dy-side*6*dx)/span;
        lv_draw_line(layer,&arrow);
    }
}

static void draw_program_plot(lv_event_t *event) {
    lv_layer_t *layer=lv_event_get_layer(event);
    lv_area_t bounds;
    lv_obj_get_coords(program_graph,&bounds);
    lv_draw_line_dsc_t segment;
    lv_draw_line_dsc_init(&segment);
    /* Paint the selected block last, including coincident return paths. */
    unsigned first=program_block_start();
    for(unsigned pass=0;pass<(program_selected?2u:1u);pass++) {
        for(unsigned i=1;i<program_plot_count;i++) {
            bool selected=i>=first && i<=program_selected;
            if(selected!=(pass==1))continue;
            bool rapid=program_plot_points[i].source.motion==0;
            segment.color=lv_color_hex(rapid?0x8ca0b3:0x44caff);
            segment.width=rapid?1:2;
            if(selected) {
                segment.color=lv_color_hex(0xffc155);
                segment.width=4;
            }
            segment.p1=program_plot_points[i-1].pixel;
            segment.p2=program_plot_points[i].pixel;
            segment.p1.x+=bounds.x1;segment.p2.x+=bounds.x1;
            segment.p1.y+=bounds.y1;segment.p2.y+=bounds.y1;
            lv_draw_line(layer,&segment);
        }
    }
    if(program_selected)draw_program_direction(layer,&bounds,first);
}

static void scale_program_plot(const gcode_plot *plot) {
    program_selected=0;
    program_plot_count=plot->count;
    if(!plot->count)return;
    int32_t x_min=plot->points[0].x_um,x_max=x_min,z_min=plot->points[0].z_um,z_max=z_min;
    for(unsigned i=1;i<plot->count;i++) {
        gcode_plot_point point=plot->points[i];
        if(point.x_um<x_min)x_min=point.x_um;
        if(point.x_um>x_max)x_max=point.x_um;
        if(point.z_um<z_min)z_min=point.z_um;
        if(point.z_um>z_max)z_max=point.z_um;
    }
    int64_t span_z=(int64_t)z_max-z_min,span_x=(int64_t)x_max-x_min;
    if(!span_z && !span_x) {program_plot_count=0;return;}
    char x_low[20],x_high[20],z_low[20],z_high[20];
    format_mm(x_min,x_low,sizeof(x_low));
    format_mm(x_max,x_high,sizeof(x_high));
    format_mm(z_min,z_low,sizeof(z_low));
    format_mm(z_max,z_high,sizeof(z_high));
    lv_label_set_text_fmt(program_status_text,tr(NULL,S_PROGRAM_PLOT_READY),x_low,x_high,z_low,z_high);
    const int width=PLOT_WIDTH-2*PLOT_MARGIN,height=PLOT_HEIGHT-2*PLOT_MARGIN;
    bool width_limited=span_z*height>=span_x*width;
    int64_t scale_span=width_limited?span_z:span_x;
    int scale_pixels=width_limited?width:height;
    int left=(PLOT_WIDTH-(int)(span_z*scale_pixels/scale_span))/2;
    int top=(PLOT_HEIGHT-(int)(span_x*scale_pixels/scale_span))/2;
    for(unsigned i=0;i<plot->count;i++) {
        gcode_plot_point point=plot->points[i];
        program_plot_points[i].pixel.x=left+(int)(((int64_t)point.z_um-z_min)*scale_pixels/scale_span);
        program_plot_points[i].pixel.y=top+(int)(((int64_t)x_max-point.x_um)*scale_pixels/scale_span);
        program_plot_points[i].source=point;
    }
}

static void show_program_target(void);

static void show_program_plot(const gcode_plot *plot) {
    program_plot_visibility(true);
    lv_label_set_text(program_graph_title,program_name);
    lv_label_set_text_static(program_graph_legend,tr(NULL,S_PROGRAM_PLOT_LEGEND));
    scale_program_plot(plot);
    program_issue=(program_cursor){0};
    lv_obj_update_flag(program_graph,LV_OBJ_FLAG_HIDDEN,!program_plot_count);
    lv_obj_update_flag(program_graph_legend,LV_OBJ_FLAG_HIDDEN,!program_plot_count);
    lv_obj_update_flag(program_problem_panel,LV_OBJ_FLAG_HIDDEN,program_plot_count>0);
    static const string_id reason[]={
        [PLOT_REASON_NONE]=S_PLOT_NO_GRAPH, [PLOT_REASON_CODE]=S_PLOT_CODE,
        [PLOT_REASON_DUPLICATE]=S_PLOT_DUPLICATE, [PLOT_REASON_NUMBER]=S_PLOT_NUMBER,
        [PLOT_REASON_CONFLICT]=S_PLOT_CONFLICT, [PLOT_REASON_COMMENT]=S_PLOT_COMMENT,
        [PLOT_REASON_START]=S_PLOT_START, [PLOT_REASON_ARC]=S_PLOT_ARC,
        [PLOT_REASON_POINTS]=S_PLOT_POINTS, [PLOT_REASON_LENGTH]=S_PLOT_LENGTH,
    };
    if(plot->word[0])lv_label_set_text_fmt(program_problem_title,tr(NULL,reason[plot->reason]),plot->word);
    else lv_label_set_text_static(program_problem_title,tr(NULL,reason[plot->reason]));
    lv_label_set_text_static(program_problem_line,"");
    lv_label_set_text_static(program_problem_hint,"");
    if(plot->line && plot->line_offset<program_stamp.size &&
       (plot->status==GCODE_PLOT_LIMIT || plot->status==GCODE_PLOT_INVALID ||
        plot->status==GCODE_PLOT_UNSUPPORTED)) {
        program_issue=(program_cursor){.offset=plot->line_offset,.line=plot->line};
        lv_label_set_text(program_problem_line,plot->excerpt);
        lv_label_set_text_fmt(program_problem_hint,tr(NULL,S_PLOT_HELP),plot->line);
    } else if(program_source_line && plot->status==GCODE_PLOT_OK) {
        /* Rebuild from the freshly checked file. Choose the final arc endpoint. */
        for(unsigned i=1;i<program_plot_count;i++) {
            const gcode_plot_point *source=&program_plot_points[i].source;
            if(source->line==program_source_line)
                program_selected=i;
        }
        if(program_selected)show_program_target();
        else lv_label_set_text_fmt(program_graph_legend,tr(NULL,S_TEXT_NO_PATH),(unsigned long)program_source_line);
    }
    lv_obj_invalidate(program_graph);
    switch(plot->status) {
    case GCODE_PLOT_OK:
        return;
    case GCODE_PLOT_EMPTY:
        lv_label_set_text_static(program_status_text,tr(NULL,S_PROGRAM_PLOT_EMPTY));return;
    case GCODE_PLOT_LIMIT:
        if(!plot->line)lv_label_set_text_static(program_status_text,tr(NULL,S_PROGRAM_PLOT_LIMIT));
        else lv_label_set_text_fmt(program_status_text,tr(NULL,S_PROGRAM_PLOT_LIMIT_LINE),plot->line);
        return;
    case GCODE_PLOT_UNSUPPORTED:
        lv_label_set_text_fmt(program_status_text,tr(NULL,S_PROGRAM_PLOT_UNSUPPORTED),plot->line);return;
    case GCODE_PLOT_INVALID:
        lv_label_set_text_fmt(program_status_text,tr(NULL,S_PROGRAM_PLOT_INVALID),plot->line);return;
    default:
        lv_label_set_text_static(program_status_text,tr(NULL,S_PROGRAM_READ_ERROR));return;
    }
}

static void select_program_block(bool next) {
    if(next) {
        if(program_selected+1>=program_plot_count)return;
        program_selected=program_block_end(program_selected+1);
    } else {
        if(!program_selected)return;
        program_selected=program_block_start()-1;
    }
    show_program_target();
}

static void show_program_target(void) {
    if(!program_selected) {
        lv_label_set_text(program_graph_title,program_name);
        lv_label_set_text_static(program_graph_legend,tr(NULL,S_PROGRAM_PLOT_LEGEND));
    } else {
        const gcode_plot_point *target=&program_plot_points[program_selected].source;
        char x[20],z[20];
        format_mm(target->x_um,x,sizeof x);
        format_mm(target->z_um,z,sizeof z);
        lv_label_set_text_fmt(program_graph_title,tr(NULL,S_PLOT_TARGET),(unsigned)target->motion,x,z);
        const gcode_plot_point *origin=&program_plot_points[program_block_start()-1].source;
        format_mm(origin->x_um,x,sizeof x);
        format_mm(origin->z_um,z,sizeof z);
        lv_label_set_text_fmt(program_graph_legend,tr(NULL,S_PLOT_ORIGIN),x,z);
    }
    lv_obj_invalidate(program_graph);
}

/* Keep both the job prefix and the revision/extension visible. The button
 * index still refers to the complete name in program_items. */
static void program_caption(lv_obj_t *caption,const program_item *item) {
    char full[PROGRAM_NAME_SIZE+2];
    snprintf(full,sizeof(full),"%s%s",item->directory?"/ ":"",item->name);
    size_t length=strlen(full);
    if(lv_text_get_width(full,length,&tv4_button_12,0)<=210) {
        lv_label_set_text(caption,full);
        return;
    }
    size_t left=length/2;
    while(((unsigned char)full[left]&0xc0u)==0x80u)left--;
    size_t right=left;
    char compact[sizeof(full)+3];
    for(unsigned step=0;left && right<length;step++) {
        if(step%2==0) {
            do {left--;} while(((unsigned char)full[left]&0xc0u)==0x80u);
        } else {
            do {right++;} while(((unsigned char)full[right]&0xc0u)==0x80u);
        }
        snprintf(compact,sizeof(compact),"%.*s...%s",(int)left,full,full+right);
        if(lv_text_get_width(compact,strlen(compact),&tv4_button_12,0)<=210) {
            lv_label_set_text(caption,compact);
            return;
        }
    }
    lv_label_set_text(caption,full);
}

static void mark_program_line(uint32_t line) {
    program_source_line=line;
    for(unsigned i=0;i<PROGRAM_ROWS;i++) {
        bool selected=line && program_row_lines[i]==line;
        lv_obj_set_style_text_color(program_numbers[i],lv_color_hex(selected?0xffc155:0xc1d6e8),0);
        lv_obj_set_style_text_color(program_lines[i],lv_color_hex(selected?0xffc155:0xffffff),0);
    }
}

static void pick_program_line(lv_event_t *event) {
    if(program_busy || program_showing_plot || !program_name[0])return;
    lv_indev_t *input=lv_event_get_indev(event);
    if(!input || lv_indev_get_type(input)!=LV_INDEV_TYPE_POINTER)return;
    lv_point_t point;
    lv_area_t bounds;
    lv_indev_get_point(input,&point);
    lv_obj_get_coords(program_text_panel,&bounds);
    int y=point.y-bounds.y1-PROGRAM_ROW_TOP;
    if(y<0 || y>=PROGRAM_ROWS*PROGRAM_ROW_STEP || point.x<bounds.x1 || point.x>bounds.x2)return;
    uint32_t line=program_row_lines[y/PROGRAM_ROW_STEP];
    program_tapped_line=line==program_source_line?0:line;
    program_intent=PROGRAM_ROW_PICK;
}

static void program_controls(void) {
    if(!program_showing_plot) {
        lv_obj_t *caption=lv_obj_get_child(program_show_plot,0);
        if(program_source_line)
            lv_label_set_text_fmt(caption,tr(NULL,S_TEXT_PICKED),(unsigned long)program_source_line);
        else lv_label_set_text_static(caption,tr(NULL,S_PROGRAM_PLOT));
    }
    if(!program_count)lv_label_set_text_static(program_range,"");
    lv_obj_set_state(program_find,LV_STATE_DISABLED,program_busy || !program_name[0] || !program_stamp.size);
    lv_obj_set_state(program_filter_button,LV_STATE_DISABLED,program_busy || !program_available);
    lv_obj_set_state(program_filter_button,LV_STATE_CHECKED,program_filter[0]!=0);
    lv_label_set_text_static(lv_obj_get_child(program_refresh,0),
                             tr(NULL,program_filter[0]?S_FILE_SEARCH_ALL:S_PROGRAM_SCAN));
    for(unsigned i=0;i<PROGRAM_LIST_CAPACITY;i++) {
        lv_obj_t *row=program_buttons[i];
        if(i>=program_count)lv_obj_add_flag(row,LV_OBJ_FLAG_HIDDEN);
        else {
            lv_obj_remove_flag(row,LV_OBJ_FLAG_HIDDEN);
            lv_obj_t *caption=lv_obj_get_child(row,0);
            program_caption(caption,&program_items[i]);
        }
        lv_obj_set_state(row,LV_STATE_CHECKED,i<program_count && !program_items[i].directory &&
                         strcmp(program_items[i].name,program_name)==0);
        lv_obj_set_state(row,LV_STATE_DISABLED,program_busy);
    }
    lv_obj_set_state(program_refresh,LV_STATE_DISABLED,program_busy);
    lv_obj_set_state(program_parent,LV_STATE_DISABLED,program_busy || !program_directory[0]);
    lv_obj_set_state(program_show_plot,LV_STATE_DISABLED,program_busy || !program_name[0] || !program_stamp.size);
    bool enabled[]={program_count && program_list_previous,program_count && program_list_next,
                    program_first.offset!=0,program_history_count!=0,program_text_next};
    const unsigned base=PROGRAM_TEXT_FIRST-PROGRAM_FILES_BACK;
    const string_id text_keys[]={S_PROGRAM_TEXT_FIRST,S_PROGRAM_TEXT_BACK,S_PROGRAM_TEXT_NEXT};
    const string_id graph_keys[]={S_PLOT_PREVIOUS,S_PLOT_SOURCE,S_PLOT_NEXT};
    program_cursor source=plot_source_cursor();
    if(program_showing_plot) {
        enabled[base]=program_selected!=0;
        enabled[base+1]=source.line!=0;
        enabled[base+2]=program_selected+1<program_plot_count;
    }
    for(unsigned i=0;i<3;i++) {
        lv_obj_t *caption=lv_obj_get_child(program_pagers[base+i],0);
        if(program_showing_plot && i==1 && source.line)
            lv_label_set_text_fmt(caption,tr(NULL,S_PLOT_LINE),
                                  (unsigned)source.line);
        else lv_label_set_text_static(caption,tr(NULL,program_showing_plot?graph_keys[i]:text_keys[i]));
    }
    for(unsigned i=0;i<sizeof(enabled)/sizeof(*enabled);i++)
        lv_obj_set_state(program_pagers[i],LV_STATE_DISABLED,program_busy || !enabled[i]);
}

static void program_availability(void) {
    bool available=program_storage_available();
    if(available==program_available) return;
    program_available=available;
    lv_obj_set_state(program_filter_button,LV_STATE_DISABLED,program_busy || !available);
    if(available) {
        lv_obj_remove_flag(program_refresh,LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_static(program_status_text,tr(NULL,S_PROGRAM_INSERT));
    } else {
        lv_obj_add_flag(program_refresh,LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_static(program_status_text,tr(NULL,S_PROGRAM_OFF));
    }
}

/* The dialog covers the browser only, keeping the common STOP accessible.
 * Requests and dialog destruction are deferred until after the LVGL event. */
enum { LINE_ERASE=10,LINE_CLEAR,LINE_CANCEL,LINE_OPEN,LINE_MODE,BLOCK_MODE };
static void line_key(lv_event_t *event) {
    unsigned key=(unsigned)(uintptr_t)lv_event_get_user_data(event);
    if(key==LINE_CANCEL || key==LINE_OPEN) {
        if(key==LINE_OPEN && (!line_length || (!by_block && (!requested_line || requested_line>GCODE_PLOT_BYTES))))return;
        program_intent=key==LINE_OPEN?PROGRAM_OPEN_LINE:PROGRAM_FIND;
        return;
    }
    if(key==LINE_MODE || key==BLOCK_MODE) {
        by_block=key==BLOCK_MODE;
        for(unsigned i=0;i<2;i++)lv_obj_set_state(seek_modes[i],LV_STATE_CHECKED,i==(unsigned)by_block);
    } else if(key==LINE_ERASE && line_length) {
        requested_line/=10;
        line_length--;
    } else if(key==LINE_CLEAR) {
        requested_line=0;
        line_length=0;
    } else if(key<10 && line_length<6) {
        requested_line=requested_line*10+key;
        line_length++;
    }
    if(line_length)lv_label_set_text_fmt(line_digits,"%0*lu",(int)line_length,requested_line);
    else lv_label_set_text_static(line_digits,"");
    bool too_big=!by_block && requested_line>GCODE_PLOT_BYTES;
    lv_label_set_text_static(line_hint,tr(NULL,by_block?S_BLOCK_HINT:too_big?S_LINE_MAX:S_LINE_HINT));
    lv_obj_set_style_text_color(line_digits,lv_color_hex(too_big?0xffbc68:0x51d2ff),0);
    lv_obj_set_state(line_open,LV_STATE_DISABLED,!line_length || (!by_block && !requested_line) || too_big);
}

static lv_obj_t *line_button(string_id id,unsigned key,int x,int y,int width) {
    lv_obj_t *item=button(line_panel,id,-1,x,y,width,61,key==LINE_OPEN);
    lv_obj_add_flag(item,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_opa(item,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_add_event_cb(item,line_key,LV_EVENT_CLICKED,(void *)(uintptr_t)key);
    return item;
}

static void close_line_panel(void) {
    if(!line_panel)return;
    lv_obj_delete(line_panel);
    line_panel=NULL;
    if(view==VIEW_PROGRAM)lv_obj_remove_flag(program_panel,LV_OBJ_FLAG_HIDDEN);
}

static void open_line_panel(void) {
    requested_line=0;line_length=0;by_block=false;
    lv_obj_add_flag(program_panel,LV_OBJ_FLAG_HIDDEN);
    line_panel=panel(lv_obj_get_parent(program_panel),89,56,705,347,0x111f29);
    lv_obj_add_flag(line_panel,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *name=label(line_panel,program_name,22,10,300);
    lv_label_set_long_mode(name,LV_LABEL_LONG_DOT);
    muted(name);
    for(unsigned i=0;i<2;i++) {
        lv_obj_t *mode=button(line_panel,i?S_BY_BLOCK:S_BY_LINE,-1,22+145*(int)i,35,141,52,false);
        lv_obj_add_flag(mode,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(mode,line_key,LV_EVENT_CLICKED,(void *)(uintptr_t)(i?BLOCK_MODE:LINE_MODE));
        lv_obj_set_style_bg_color(mode,lv_color_hex(0x008adf),LV_STATE_CHECKED);
        lv_obj_set_style_bg_grad_color(mode,lv_color_hex(0x0052a4),LV_STATE_CHECKED);
        seek_modes[i]=mode;
    }
    lv_obj_add_state(seek_modes[0],LV_STATE_CHECKED);
    lv_obj_t *field=panel(line_panel,22,97,286,67,0x07131e);
    line_digits=label(field,"",14,11,255);
    lv_obj_set_style_text_align(line_digits,LV_TEXT_ALIGN_RIGHT,0);
    lv_obj_set_style_text_font(line_digits,&tv4_digits_32,0);
    lv_obj_set_style_text_color(line_digits,lv_color_hex(0x53d1ff),0);
    line_hint=label(line_panel,tr(NULL,S_LINE_HINT),22,179,291);
    lv_obj_set_style_text_font(line_hint,&tv4_ru_14,0);
    muted(line_hint);
    line_button(S_CANCEL,LINE_CANCEL,22,254,134);
    line_open=line_button(S_LINE_OPEN,LINE_OPEN,167,254,141);
    lv_obj_add_state(line_open,LV_STATE_DISABLED);
    for(unsigned i=0;i<12;i++) {
        unsigned key=i<9?i+1:i==9?LINE_CLEAR:i==10?0:LINE_ERASE;
        string_id id=key==LINE_CLEAR?S_CLEAR:key==LINE_ERASE?S_BACKSPACE:S_EMPTY;
        lv_obj_t *keycap=line_button(id,key,337+119*(int)(i%3),22+80*(int)(i/3),108);
        if(key<10) {
            lv_obj_t *digit=lv_obj_get_child(keycap,0);
            lv_obj_set_style_text_font(digit,&tv4_ru_20,0);
            lv_label_set_text_fmt(digit,"%u",key);
        }
    }
}

#include "program_search.inc"

static void create_program_view(lv_obj_t *root) {
    program_panel=panel(root,89,56,705,347,0x14212b);
    program_filter_button=button(program_panel,S_FILE_SEARCH,-1,14,6,126,44,false);
    lv_obj_add_flag(program_filter_button,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_opa(program_filter_button,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_set_style_bg_color(program_filter_button,lv_color_hex(0x008adf),LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(program_filter_button,lv_color_hex(0x0052a4),LV_STATE_CHECKED);
    lv_obj_add_event_cb(program_filter_button,program_click,LV_EVENT_CLICKED,(void *)(uintptr_t)PROGRAM_SEARCH);
    program_find=button(program_panel,S_LINE_SEEK,-1,150,6,128,44,false);
    lv_obj_add_flag(program_find,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_opa(program_find,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_add_event_cb(program_find,program_click,LV_EVENT_CLICKED,(void *)(uintptr_t)PROGRAM_FIND);
    program_parent=button(program_panel,S_PROGRAM_PARENT,-1,288,6,119,44,false);
    lv_obj_add_flag(program_parent,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_opa(program_parent,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_add_event_cb(program_parent,program_click,LV_EVENT_CLICKED,(void *)(uintptr_t)PROGRAM_PARENT);
    program_refresh=button(program_panel,S_PROGRAM_SCAN,-1,546,6,143,44,false);
    lv_obj_add_flag(program_refresh,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(program_refresh,program_click,LV_EVENT_CLICKED,NULL);
    program_show_plot=button(program_panel,S_PROGRAM_PLOT,-1,417,6,119,44,false);
    lv_obj_add_flag(program_show_plot,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_opa(program_show_plot,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_add_event_cb(program_show_plot,program_click,LV_EVENT_CLICKED,(void *)(uintptr_t)PROGRAM_TOGGLE_PLOT);
    program_status_text=label(program_panel,tr(NULL,S_PROGRAM_OFF),14,50,666);
    lv_obj_set_style_text_font(program_status_text,&tv4_ru_14,0);
    lv_obj_t *list=panel(program_panel,14,69,242,221,0x1a2935);
    program_location=label(list,tr(NULL,S_PROGRAM_CARD_ROOT),9,5,224);
    lv_label_set_long_mode(program_location,LV_LABEL_LONG_DOT);
    muted(program_location);
    program_range=label(list,"",121,5,111);
    lv_obj_set_style_text_align(program_range,LV_TEXT_ALIGN_RIGHT,0);
    lv_obj_set_style_text_color(program_range,lv_color_hex(0x73e1ff),0);
    for(unsigned i=0;i<PROGRAM_LIST_CAPACITY;i++) {
        lv_obj_t *row=button(list,S_EMPTY,-1,7,27+47*(int)i,228,44,false);
        lv_obj_add_flag(row,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row,program_click,LV_EVENT_CLICKED,(void *)(uintptr_t)(i+1));
        lv_obj_set_style_bg_color(row,lv_color_hex(0x008adf),LV_STATE_CHECKED);
        lv_obj_set_style_bg_grad_color(row,lv_color_hex(0x0052a4),LV_STATE_CHECKED);
        lv_obj_t *caption=lv_obj_get_child(row,0);
        lv_obj_set_width(caption,210);
        lv_obj_set_style_text_align(caption,LV_TEXT_ALIGN_CENTER,0);
        lv_label_set_long_mode(caption,LV_LABEL_LONG_DOT);
        program_buttons[i]=row;
    }

    lv_obj_t *text=panel(program_panel,266,69,423,221,0x121f28);
    program_text_panel=text;
    lv_obj_add_flag(text,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(text,pick_program_line,LV_EVENT_CLICKED,NULL);
    program_title=label(text,tr(NULL,S_PROGRAM_PREVIEW),12,9,260);
    lv_label_set_long_mode(program_title,LV_LABEL_LONG_DOT);
    program_progress=label(text,"",274,9,135);
    lv_obj_set_style_text_align(program_progress,LV_TEXT_ALIGN_RIGHT,0);
    lv_obj_set_style_text_color(program_progress,lv_color_hex(0x73e1ff),0);
    for(unsigned i=0;i<PROGRAM_ROWS;i++) {
        int y=PROGRAM_ROW_TOP+PROGRAM_ROW_STEP*(int)i;
        program_numbers[i]=label(text,"",9,y,70);
        lv_obj_set_style_text_align(program_numbers[i],LV_TEXT_ALIGN_RIGHT,0);
        muted(program_numbers[i]);
        program_lines[i]=label(text,"",93,y,317);
        lv_obj_set_style_text_font(program_lines[i],&tv4_ru_14,0);
    }
    program_graph_panel=panel(program_panel,266,69,423,221,0x121f28);
    program_graph_title=label(program_graph_panel,"",12,9,399);
    lv_label_set_long_mode(program_graph_title,LV_LABEL_LONG_DOT);
    program_graph=panel(program_graph_panel,12,29,PLOT_WIDTH,PLOT_HEIGHT,0x07131e);
    lv_obj_add_event_cb(program_graph,draw_program_plot,LV_EVENT_DRAW_MAIN_END,NULL);
    lv_obj_add_flag(program_graph,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(program_graph,pick_program_move,LV_EVENT_CLICKED,NULL);
    muted(label(program_graph,"X",8,6,18));
    muted(label(program_graph,"Z",375,134,18));
    program_graph_legend=label(program_graph_panel,tr(NULL,S_PROGRAM_PLOT_LEGEND),12,196,400);
    muted(program_graph_legend);
    program_problem_panel=panel(program_graph_panel,12,29,PLOT_WIDTH,185,0x07131e);
    program_problem_title=label(program_problem_panel,tr(NULL,S_PLOT_NO_GRAPH),16,11,365);
    lv_obj_set_style_text_font(program_problem_title,&tv4_ru_20,0);
    program_problem_line=label(program_problem_panel,"",16,76,365);
    lv_label_set_long_mode(program_problem_line,LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_color(program_problem_line,lv_color_hex(0xffc155),0);
    program_problem_hint=label(program_problem_panel,"",16,121,365);
    muted(program_problem_hint);
    program_plot_visibility(false);

    const string_id pager_labels[]={S_PROGRAM_FILES_BACK,S_PROGRAM_FILES_NEXT,S_PROGRAM_TEXT_FIRST,
                                    S_PROGRAM_TEXT_BACK,S_PROGRAM_TEXT_NEXT};
    const int pager_x[]={14,137,266,409,550};
    const int pager_width[]={116,119,132,132,139};
    for(unsigned i=0;i<sizeof(pager_labels)/sizeof(*pager_labels);i++) {
        lv_obj_t *b=button(program_panel,pager_labels[i],-1,pager_x[i],297,pager_width[i],44,false);
        lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_opa(b,LV_OPA_50,LV_STATE_DISABLED);
        lv_obj_add_event_cb(b,program_click,LV_EVENT_CLICKED,(void *)(uintptr_t)(PROGRAM_FILES_BACK+i));
        program_pagers[i]=b;
    }
    program_controls();
}

static void clear_program_preview(void) {
    program_source_line=0;
    program_issue=(program_cursor){0};
    program_name[0]='\0';
    program_first=(program_cursor){0};
    program_history_count=0;
    program_text_next=false;
    program_plot_visibility(false);
    lv_label_set_text_static(program_title,tr(NULL,S_PROGRAM_PREVIEW));
    lv_label_set_text_static(program_progress,"");
    for(unsigned i=0;i<PROGRAM_ROWS;i++) {
        lv_label_set_text_static(program_numbers[i],"");
        lv_label_set_text_static(program_lines[i],"");
    }
}

static void show_program_details(void) {
    if(!program_stamp.size) {
        lv_label_set_text_static(program_status_text,tr(NULL,S_ZERO_BYTES));
        return;
    }
    lv_label_set_text_fmt(program_status_text,tr(NULL,S_PROGRAM_BYTES),
                          (unsigned long)program_stamp.size,(unsigned long)program_first.line);
}

static void program_show_page(const program_result *result) {
    program_plot_visibility(false);
    bool at_source=pending_program_action==PROGRAM_SOURCE || pending_program_action==PROGRAM_OPEN_LINE;
    if(pending_program_action==PROGRAM_TEXT_NEXT ||
       (at_source && program_first.offset!=result->preview.first.offset)) {
        if(program_history_count==PROGRAM_HISTORY) {
            memmove(program_history,program_history+1,(PROGRAM_HISTORY-1)*sizeof(*program_history));
            program_history_count--;
        }
        program_history[program_history_count++]=program_first;
    } else if(pending_program_action==PROGRAM_TEXT_BACK) program_history_count--;
    else if(!at_source) program_history_count=0;

    memcpy(program_name,result->preview.name,sizeof(program_name));
    program_stamp=result->preview.stamp;
    program_first=result->preview.first;
    program_next=result->preview.next;
    program_text_next=result->preview.more;
    lv_label_set_text(program_title,program_name);
    /* End of the displayed page, not the file position after read-ahead. */
    if(!program_stamp.size)lv_label_set_text_static(program_progress,tr(NULL,S_PAGE_EMPTY));
    else if(!program_text_next)lv_label_set_text_static(program_progress,tr(NULL,S_PAGE_END));
    else {
        unsigned percent=(unsigned)((uint64_t)program_next.offset*100u/program_stamp.size);
        lv_label_set_text_fmt(program_progress,tr(NULL,S_PAGE_PROGRESS),percent);
    }
    for(unsigned i=0;i<PROGRAM_ROWS;i++) {
        program_row_lines[i]=i<result->preview.count?result->preview.line[i]:0;
        if(i<result->preview.count) {
            if(i && result->preview.line[i]==result->preview.line[i-1])
                lv_label_set_text_static(program_numbers[i],tr(NULL,S_ROW_WRAP));
            else if(!i && program_first.continuation)
                lv_label_set_text_fmt(program_numbers[i],tr(NULL,S_PAGE_WRAP),(unsigned long)program_first.line);
            else lv_label_set_text_fmt(program_numbers[i],"%lu",(unsigned long)result->preview.line[i]);
            lv_label_set_text(program_lines[i],result->preview.rows[i]);
        } else {
            lv_label_set_text_static(program_numbers[i],"");
            lv_label_set_text_static(program_lines[i],"");
        }
    }
    mark_program_line(at_source?program_first.line:0);
}

static bool program_page_request(unsigned action, program_request *request) {
    memcpy(request->directory,program_directory,sizeof(request->directory));
    if(action==PROGRAM_PARENT) {
        if(!request->directory[0])return false;
        char *separator=strrchr(request->directory,'/');
        if(separator)*separator='\0';
        else request->directory[0]='\0';
    } else if(action==PROGRAM_MATCH) {
        memcpy(request->filter,search_draft,sizeof(request->filter));
    } else if(action==PROGRAM_FILES_BACK || action==PROGRAM_FILES_NEXT) {
        memcpy(request->filter,program_filter,sizeof(request->filter));
        bool before=action==PROGRAM_FILES_BACK;
        if(!program_count || !(before?program_list_previous:program_list_next))return false;
        request->before=before;
        const program_item *boundary=&program_items[before?0:program_count-1];
        memcpy(request->name,boundary->name,sizeof(request->name));
        request->anchor_directory=boundary->directory;
    } else if(action==PROGRAM_TOGGLE_PLOT) {
        if(!program_name[0])return false;
        request->kind=PROGRAM_PLOT;
        memcpy(request->name,program_name,sizeof(request->name));
        request->stamp=program_stamp;
    } else if(action==PROGRAM_OPEN_LINE) {
        if(!program_name[0] || !line_length || (!by_block && !requested_line))return false;
        request->kind=by_block?PROGRAM_FIND_BLOCK:PROGRAM_FIND_LINE;
        memcpy(request->name,program_name,sizeof(request->name));
        request->stamp=program_stamp;
        request->cursor.line=(uint32_t)requested_line;
    } else if(action==PROGRAM_SOURCE) {
        if(!program_showing_plot || !program_name[0])return false;
        request->cursor=plot_source_cursor();
        if(!request->cursor.line)return false;
        request->kind=PROGRAM_PREVIEW;
        memcpy(request->name,program_name,sizeof(request->name));
        request->stamp=program_stamp;
    } else if(action>=PROGRAM_TEXT_FIRST) {
        if(program_showing_plot)return false;
        if((action==PROGRAM_TEXT_FIRST && !program_first.offset) ||
           (action==PROGRAM_TEXT_BACK && !program_history_count) ||
           (action==PROGRAM_TEXT_NEXT && !program_text_next))return false;
        request->kind=PROGRAM_PREVIEW;
        memcpy(request->name,program_name,sizeof(request->name));
        request->stamp=program_stamp;
        if(action==PROGRAM_TEXT_BACK) request->cursor=program_history[program_history_count-1];
        else if(action==PROGRAM_TEXT_NEXT) request->cursor=program_next;
        else request->cursor=(program_cursor){.line=1};
    } else if(action) {
        if(action>program_count)return false;
        const program_item *item=&program_items[action-1];
        if(item->directory) {
            size_t length=strlen(request->directory);
            if(length+strlen(item->name)+(length!=0)>=sizeof(request->directory)) {
                lv_label_set_text_static(program_status_text,tr(NULL,S_PROGRAM_PATH_LIMIT));
                return false;
            }
            if(length)request->directory[length++]='/';
            strcpy(request->directory+length,item->name);
        } else {
            request->kind=PROGRAM_PREVIEW;
            memcpy(request->name,item->name,sizeof(request->name));
        }
    }
    return true;
}

static void update_program_view(void) {
    static program_result result;
    if(program_busy && program_storage_poll(&result)) {
        program_busy=false;
        if(result.status==PROGRAM_LINE_MISSING)
            lv_label_set_text_fmt(program_status_text,tr(NULL,result.kind==PROGRAM_FIND_BLOCK?S_BLOCK_MISSING:S_LINE_MISSING),requested_line);
        else if(result.status==PROGRAM_SEARCH_LIMIT)
            lv_label_set_text_static(program_status_text,tr(NULL,S_LINE_TOO_FAR));
        else if(result.status!=PROGRAM_OK) {
            static const string_id message[]={
                [PROGRAM_UNAVAILABLE]=S_PROGRAM_OFF,[PROGRAM_CARD_ERROR]=S_PROGRAM_CARD_ERROR,
                [PROGRAM_READ_ERROR]=S_PROGRAM_READ_ERROR,[PROGRAM_FILE_CHANGED]=S_PROGRAM_CHANGED,
                [PROGRAM_NOT_TEXT]=S_PROGRAM_TEXT_INVALID,[PROGRAM_RESTART_REQUIRED]=S_PROGRAM_RESTART,
            };
            clear_program_preview();
            if(result.status!=PROGRAM_NOT_TEXT)program_count=0;
            lv_label_set_text_static(program_status_text,tr(NULL,message[result.status]));
        } else if(result.kind==PROGRAM_LIST) {
            if(!pending_program_action || pending_program_action==PROGRAM_MATCH ||
               strcmp(program_directory,pending_program_directory)!=0) {
                clear_program_preview();
                memcpy(program_directory,pending_program_directory,sizeof(program_directory));
                memcpy(program_filter,pending_filter,sizeof(program_filter));
                if(program_filter[0])lv_label_set_text_fmt(program_location,tr(NULL,S_FILE_QUERY),program_filter);
                else if(program_directory[0])lv_label_set_text_fmt(program_location,"/%s",program_directory);
                else lv_label_set_text_static(program_location,tr(NULL,S_PROGRAM_CARD_ROOT));
            }
            program_count=result.list.count;
            unsigned total=result.list.folders+result.list.programs;
            bool multi=program_count && total>PROGRAM_LIST_CAPACITY;
            lv_obj_set_width(program_location,multi?110:224);
            if(multi && program_count==1)
                lv_label_set_text_fmt(program_range,tr(NULL,result.list.truncated?S_RANGE_ONE_LIMIT:S_RANGE_ONE),
                                      result.list.skipped+1,total);
            else if(multi)
                lv_label_set_text_fmt(program_range,tr(NULL,result.list.truncated?S_RANGE_LIMIT:S_RANGE),
                                      result.list.skipped+1,result.list.skipped+program_count,total);
            else lv_label_set_text_static(program_range,"");
            program_list_previous=result.list.previous;
            program_list_next=result.list.next;
            memcpy(program_items,result.list.items,sizeof(program_items));
            string_id status=result.list.truncated?S_PROGRAM_LIMIT:program_count?S_PROGRAM_FILES:S_PROGRAM_NONE;
            if(program_filter[0] && !program_count && !result.list.truncated)
                lv_label_set_text_static(program_status_text,tr(NULL,S_FILE_SEARCH_EMPTY));
            else if(result.list.card_bytes) {
                /* Decimal gigabytes, rounded to tenths, matching the card packaging. */
                unsigned long tenths=(unsigned long)((result.list.card_bytes+50000000u)/100000000u);
                if(result.list.truncated || !program_count)
                    lv_label_set_text_fmt(program_status_text,tr(NULL,result.list.truncated?
                        S_PROGRAM_CARD_LIMIT:S_PROGRAM_CARD_EMPTY),tenths/10,tenths%10);
                else lv_label_set_text_fmt(program_status_text,tr(NULL,S_PROGRAM_CARD_STATS),
                    tenths/10,tenths%10,result.list.folders,result.list.programs);
            } else lv_label_set_text_static(program_status_text,tr(NULL,status));
        } else if(result.kind==PROGRAM_PLOT) {
            show_program_plot(&result.plot);
        } else {
            program_show_page(&result);
            show_program_details();
        }
        program_controls();
    }
    if(program_intent<0)return;
    unsigned action=(unsigned)program_intent;
    program_intent=-1;
    if(search_panel) {
        close_search();
        if(action!=PROGRAM_MATCH || view!=VIEW_PROGRAM)return;
    } else if(action==PROGRAM_SEARCH) {
        if(!line_panel && !program_busy && program_available && view==VIEW_PROGRAM)open_search();
        return;
    }
    if(action==PROGRAM_ROW_PICK) {
        if(!program_busy && view==VIEW_PROGRAM && program_name[0] && !program_showing_plot) {
            mark_program_line(program_tapped_line);
            program_controls();
        }
        return;
    }
    if(action==PROGRAM_PICK) {
        if(program_showing_plot && !program_busy && program_pick<program_plot_count) {
            program_selected=program_pick;
            show_program_target();
            program_controls();
        }
        return;
    }
    if(action==PROGRAM_FIND) {
        if(line_panel)close_line_panel();
        else if(!program_busy && program_name[0] && view==VIEW_PROGRAM)open_line_panel();
        return;
    }
    if(line_panel) {
        close_line_panel();
        if(action!=PROGRAM_OPEN_LINE || view!=VIEW_PROGRAM)return;
    }
    if(program_showing_plot && !program_busy) {
        if(action==PROGRAM_TEXT_FIRST || action==PROGRAM_TEXT_NEXT) {
            select_program_block(action==PROGRAM_TEXT_NEXT);
            program_controls();
            return;
        }
        if(action==PROGRAM_TEXT_BACK)action=PROGRAM_SOURCE;
    }
    if(action==PROGRAM_TOGGLE_PLOT && program_showing_plot) {
        program_plot_visibility(false);
        show_program_details();
        program_controls();
        return;
    }
    program_request request={.kind=PROGRAM_LIST};
    if(!program_available || !program_page_request(action,&request))return;
    pending_program_action=action;
    memcpy(pending_filter,request.filter,sizeof(pending_filter));
    memcpy(pending_program_directory,request.directory,sizeof(pending_program_directory));
    program_busy=program_storage_request(&request);
    lv_label_set_text_static(program_status_text,tr(NULL,program_busy?S_PROGRAM_BUSY:S_PROGRAM_READ_ERROR));
    program_controls();
}
static void apply_view(void) {
    if(!view_requested) return;
    view=pending_view; view_requested=false; view_valid=false;
    for(unsigned i=0;i<home_count;i++) {
        if(view==VIEW_HOME) lv_obj_remove_flag(home_objects[i],LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(home_objects[i],LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_flag(diag_panel,LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(log_panel,LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(tools_panel,LV_OBJ_FLAG_HIDDEN);
    if(view==VIEW_DIAGNOSTICS) lv_obj_remove_flag(diag_panel,LV_OBJ_FLAG_HIDDEN);
    if(view==VIEW_LOG) lv_obj_remove_flag(log_panel,LV_OBJ_FLAG_HIDDEN);
    if(view==VIEW_TOOLS) lv_obj_remove_flag(tools_panel,LV_OBJ_FLAG_HIDDEN);
    if(view==VIEW_THREADS && !threads_panel) create_threads(lv_screen_active());
    if(view!=VIEW_THREADS && threads_panel) { lv_obj_delete(threads_panel);threads_panel=NULL; }
    if(view==VIEW_PARTS && !parts_panel)create_parts(lv_screen_active());
    if(view!=VIEW_PARTS && parts_panel) {lv_obj_delete(parts_panel);parts_panel=NULL;}
    if(view==VIEW_PROGRAM) {
        if(!program_panel)create_program_view(lv_screen_active());
        program_availability();
        if(!line_panel && !search_panel)lv_obj_remove_flag(program_panel,LV_OBJ_FLAG_HIDDEN);
    } else if(program_panel) {
        close_search();
        close_line_panel();
        lv_obj_add_flag(program_panel,LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_flag(wifi_panel,LV_OBJ_FLAG_HIDDEN);
    if(view==VIEW_WIFI) { lv_obj_remove_flag(wifi_panel,LV_OBJ_FLAG_HIDDEN);wifi_view_show(); }
    else wifi_view_hide();
#if CONFIG_TV4_CL57_BENCH
    if(view!=VIEW_CL57 && drive_panel) {
        tv4_cl57_request(CL57_STOP,0);
        lv_obj_delete(drive_panel);
        drive_panel=NULL;
    }
    if(view==VIEW_CL57 && !drive_panel)create_drive(lv_screen_active());
#endif
    if(view!=VIEW_SETTINGS && settings_panel) { lv_obj_delete(settings_panel);settings_panel=NULL; }
    if(view!=VIEW_FIRMWARE)firmware_view_destroy(&firmware_view);
    if(view==VIEW_SETTINGS && !settings_panel)create_settings(lv_screen_active());
    if(view==VIEW_FIRMWARE) {
        firmware_view_create(&firmware_view,lv_screen_active(),nav_event,(void *)(uintptr_t)VIEW_SETTINGS);
        firmware_view_update(&firmware_view,&firmware_info);
    }
    for(unsigned i=0;i<6;i++) {
        bool selected=(i==0 && view==VIEW_HOME)||(i==1 && view==VIEW_PROGRAM)||(i==4 && view==VIEW_DIAGNOSTICS)||(i==5 && view==VIEW_LOG)||(i==2 && (view==VIEW_TOOLS || view==VIEW_THREADS || view==VIEW_PARTS))||
            (i==3 && (view==VIEW_WIFI || view==VIEW_SETTINGS || view==VIEW_FIRMWARE));
        lv_obj_set_style_bg_opa(navigation[i],selected?LV_OPA_COVER:LV_OPA_TRANSP,0);
        lv_obj_set_style_border_opa(navigation[i],selected?LV_OPA_COVER:LV_OPA_TRANSP,0);
        lv_obj_set_style_shadow_opa(navigation[i],selected?LV_OPA_50:LV_OPA_TRANSP,0);
    }
}
static void create_views(lv_obj_t *root) {
    diag_panel=panel(root,89,56,705,347,0x14212b);
    lv_obj_t *title=label(diag_panel,tr(0,S_DIAG),14,10,670); lv_obj_set_style_text_font(title,&tv4_ru_20,0);
    muted(label(diag_panel,tr(0,S_DIAG_SUB),14,40,330));
#ifdef ESP_PLATFORM
    muted(label(diag_panel,tr(0,S_DEVICE_PLATFORM),201,40,218));
#else
    muted(label(diag_panel,tr(0,S_HOST_PLATFORM),201,40,218));
#endif
    diag_toggles[0]=button(diag_panel,S_RESOURCES,-1,546,5,145,44,false);
    diag_toggles[1]=button(diag_panel,S_DIAG_CAN,-1,438,5,98,44,false);
    for(unsigned i=0;i<2;i++) {
        lv_obj_t *toggle=diag_toggles[i];
        lv_obj_add_flag(toggle,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(toggle,lv_color_hex(0x008adf),LV_STATE_CHECKED);
        lv_obj_set_style_bg_grad_color(toggle,lv_color_hex(0x0052a4),LV_STATE_CHECKED);
        lv_obj_add_event_cb(toggle,diag_page_request,LV_EVENT_CLICKED,(void *)(uintptr_t)(DIAG_RESOURCES+i));
    }
    resource_panel=panel(diag_panel,14,68,677,115,0x1a2935);
    for(unsigned i=0;i<5;i++) {
        resource_lines[i]=label(resource_panel,"",10,6+(int)i*21,653);
        lv_obj_set_style_text_font(resource_lines[i],&tv4_ru_12,0);
    }
    lv_obj_add_flag(resource_panel,LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *left=diag_left=panel(diag_panel,14,68,330,115,0x1a2935);
    muted(label(left,tr(0,S_STATE_MODEL),12,9,304));
    diag_state=label(left,"",12,30,304); lv_obj_set_style_text_font(diag_state,&tv4_ru_20,0);
    muted(label(left,tr(0,S_CAUSE),12,62,60)); diag_fault=label(left,"",82,62,236);
    diag_channel=label(left,"",12,88,306);
    lv_obj_t *right=diag_right=panel(diag_panel,356,68,335,115,0x1a2935);
    muted(label(right,tr(0,S_METRICS),12,9,310));
    diag_frames=label(right,"",12,34,310);diag_heap=label(right,"",12,58,310);diag_latency=label(right,"",12,82,310);
    diag_fixture=lv_obj_create(diag_panel);
    lv_obj_remove_style_all(diag_fixture);
    lv_obj_remove_flag(diag_fixture,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(diag_fixture,0,186);
    lv_obj_set_size(diag_fixture,705,161);
    muted(label(diag_fixture,tr(0,S_TESTS),14,10,674));
    string_id captions[]={S_TEST_BREAK,S_TEST_CONNECT,S_TEST_EMERGENCY,S_TEST_TOUCH,S_TEST_DISPLAY,S_ACK,S_NEW_SIM};
    event_t events[]={EV_DISCONNECT,EV_CONNECT,EV_EMERGENCY,EV_TOUCH_FAULT,EV_DISPLAY_FAULT,EV_ACK,EV_NEW_SIM};
    for(unsigned i=0;i<7;i++) button(diag_fixture,captions[i],events[i],14+(i%4)*172,36+(i/4)*52,160,40,false);
    muted(label(diag_fixture,tr(0,S_NO_COMMANDS),530,100,160));
    muted(label(diag_fixture,tr(0,S_ACK_HINT),14,142,674));
    log_panel=panel(root,89,56,705,347,0x14212b);
    title=label(log_panel,tr(0,S_LOG),14,10,408); lv_obj_set_style_text_font(title,&tv4_ru_20,0);
    muted(label(log_panel,tr(0,S_JOURNAL_SUB),14,40,408));
    log_all=button(log_panel,S_JOURNAL_ALL,-1,456,9,117,38,false);
    log_links=button(log_panel,S_JOURNAL_LINKS,-1,585,9,104,38,false);
    lv_obj_t *filters[]={log_all,log_links};
    for(unsigned i=0;i<2;i++) {
        lv_obj_add_flag(filters[i],LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(filters[i],lv_color_hex(0x008adf),LV_STATE_CHECKED);
        lv_obj_set_style_bg_grad_color(filters[i],lv_color_hex(0x0052a4),LV_STATE_CHECKED);
        lv_obj_set_style_border_color(filters[i],lv_color_hex(0x27d3ff),LV_STATE_CHECKED);
        lv_obj_add_event_cb(filters[i],journal_filter_event,LV_EVENT_CLICKED,(void *)(uintptr_t)i);
    }
    log_summary=label(log_panel,"",14,63,674);
    muted(label(log_panel,tr(0,S_TIME),14,88,92));
    muted(label(log_panel,tr(0,S_EVENT),120,88,268));
    muted(label(log_panel,tr(0,S_REASON),402,88,284));
    for(unsigned i=0;i<JOURNAL_PAGE_SIZE;i++) {
        int y=110+(int)i*22;
        if(!(i%2)) {
            lv_obj_t *row=panel(log_panel,10,y-1,685,21,0x1c2c38);
            lv_obj_set_style_shadow_width(row,0,0); lv_obj_set_style_border_width(row,0,0);
            lv_obj_set_style_radius(row,2,0);lv_obj_set_style_bg_grad_color(row,lv_color_hex(0x1c2c38),0);
        }
        log_time[i]=label(log_panel,"",14,y,96);
        log_event[i]=label(log_panel,"",120,y,268);
        log_reason[i]=label(log_panel,"",402,y,284);
    }
    log_previous=button(log_panel,S_PREVIOUS,-1,14,298,112,36,false);
    log_next=button(log_panel,S_NEXT,-1,577,298,112,36,false);
    lv_obj_t *paging[]={log_previous,log_next};
    for(unsigned i=0;i<2;i++) {
        lv_obj_add_flag(paging[i],LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_opa(paging[i],LV_OPA_50,LV_STATE_DISABLED);
        lv_obj_add_event_cb(paging[i],page_event,LV_EVENT_CLICKED,(void *)(uintptr_t)i);
    }
    log_page_label=label(log_panel,"",170,309,364);lv_obj_set_style_text_align(log_page_label,LV_TEXT_ALIGN_CENTER,0);
    wifi_panel=wifi_view_create(root);lv_obj_add_flag(wifi_panel,LV_OBJ_FLAG_HIDDEN);
    tools_panel=tools_view_create(root,nav_event,(void *)(uintptr_t)VIEW_THREADS,(void *)(uintptr_t)VIEW_PARTS);
    lv_obj_add_flag(tools_panel,LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(diag_panel,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(log_panel,LV_OBJ_FLAG_HIDDEN);
}
static void create_can_diagnostics(void) {
    diag_can_panel=panel(diag_panel,14,68,677,263,0x1a2935);
    diag_can_state_label=label(diag_can_panel,"",17,13,640);
    lv_obj_set_style_text_font(diag_can_state_label,&tv4_ru_20,0);
    diag_can_link_label=label(diag_can_panel,"",17,52,640);
    lv_obj_set_style_text_font(diag_can_link_label,&tv4_ru_14,0);
    static const string_id titles[]={S_DIAG_CAN_RX,S_DIAG_CAN_INVALID,S_DIAG_CAN_ERRORS,
                                     S_DIAG_CAN_REC,S_DIAG_CAN_MISSED,S_DIAG_CAN_OVERRUN};
    for(unsigned i=0;i<CAN_COUNTERS;i++) {
        lv_obj_t *card=panel(diag_can_panel,16+217*(int)(i%3),85+82*(int)(i/3),211,74,0x192b3c);
        muted(label(card,tr(NULL,titles[i]),11,10,188));
        diag_can_values[i]=label(card,"",11,33,189);
        lv_obj_set_style_text_font(diag_can_values[i],&tv4_ru_20,0);
    }
}

static void refresh_can_diagnostics(const diag_can_snapshot *stats) {
    static const string_id names[]={
        [DIAG_CAN_DISABLED]=S_DIAG_CAN_DISABLED,[DIAG_CAN_UNAVAILABLE]=S_DIAG_CAN_UNAVAILABLE,
        [DIAG_CAN_RUNNING]=S_DIAG_CAN_RUNNING,[DIAG_CAN_STOPPED]=S_DIAG_CAN_STOPPED,
        [DIAG_CAN_BUS_OFF]=S_DIAG_CAN_BUS_OFF,[DIAG_CAN_RECOVERING]=S_DIAG_CAN_RECOVERY,
    };
    lv_label_set_text_fmt(diag_can_state_label,tr(NULL,S_DIAG_CAN_STATE),tr(NULL,names[stats->state]));
    lv_label_set_text_fmt(diag_can_link_label,tr(NULL,S_DIAG_CAN_LINK),tr(NULL,controller_online?S_LINK_UP:S_LINK_DOWN));
    lv_obj_set_style_text_color(diag_can_link_label,lv_color_hex(controller_online?0x71e397:0xa7c4d8),0);
    const uint32_t counts[]={stats->heartbeat_frames,stats->invalid_frames,stats->bus_errors,
                            stats->rx_errors,stats->rx_missed,stats->rx_overruns};
    bool available=stats->state!=DIAG_CAN_UNAVAILABLE && stats->state!=DIAG_CAN_DISABLED;
    for(unsigned i=0;i<CAN_COUNTERS;i++) {
        if(available)lv_label_set_text_fmt(diag_can_values[i],"%lu",(unsigned long)counts[i]);
        else lv_label_set_text_static(diag_can_values[i],tr(NULL,S_TELEMETRY_UNAVAILABLE));
    }
}

static void refresh_diagnostics(void) {
    const diag_record_t *r=&diagnostics.record;
    if(diag_page==DIAG_CAN) {
        refresh_can_diagnostics(&r->can);
        return;
    }
    if(r->resources_valid) {
        lv_label_set_text_fmt(resource_lines[0],tr(NULL,S_DIAG_MEM),(unsigned long)(r->internal_free/1024),(unsigned long)(r->internal_min/1024),(unsigned long)(r->internal_largest/1024));
        lv_label_set_text_fmt(resource_lines[1],tr(NULL,S_DIAG_PSRAM),(unsigned long)(r->psram_free/1024),(unsigned long)(r->psram_min/1024),(unsigned long)(r->psram_total/1024));
        lv_label_set_text_fmt(resource_lines[2],tr(NULL,S_DIAG_STACK),(unsigned long)r->owner_stack,(unsigned long)r->touch_stack,(unsigned long)r->wifi_stack);
    } else {
        lv_label_set_text(resource_lines[0],tr(NULL,S_UNMEASURED));
        lv_label_set_text(resource_lines[1],"");lv_label_set_text(resource_lines[2],"");
    }
    lv_label_set_text_fmt(resource_lines[3],tr(NULL,S_DIAG_DROPS),(unsigned long)r->queue_drops,(unsigned long)r->wifi_queue_drops,(unsigned long)r->export_drops);
    lv_label_set_text_fmt(resource_lines[4],tr(NULL,S_DIAG_RESET),(unsigned long)r->reset_reason,(unsigned long)r->watchdog_boot);
    lv_label_set_text(diag_state,state_text(model.mode)); lv_label_set_text(diag_fault,fault_text(model.fault));
    lv_label_set_text_fmt(diag_channel,tr(0,S_FMT_CHANNEL),tr(0,model.connected?S_LINK_UP:S_LINK_DOWN),(unsigned long)model.rejected);
    if(metrics_valid) {
        lv_label_set_text_fmt(diag_frames,tr(0,S_FMT_FRAMES),(unsigned long)measured_fps,(unsigned long)render_ms);
        lv_label_set_text_fmt(diag_heap,tr(0,S_FMT_HEAP),(unsigned long)free_bytes);
        lv_label_set_text_fmt(diag_latency,tr(0,S_FMT_LATENCY),(unsigned long)touch_latency_ms);
    } else {
        lv_label_set_text(diag_frames,tr(0,S_METRICS_WAIT));
        lv_label_set_text(diag_heap,"");
        lv_label_set_text(diag_latency,tr(0,S_UNMEASURED));
    }
}
static void refresh_journal(void) {
    static const string_id labels[]={
        [J_BOOT]=S_J_BOOT,[J_STEP]=S_J_STEP,[J_STOP]=S_J_STOP,[J_DISCONNECT]=S_J_DISCONNECT,
        [J_CONNECT]=S_J_CONNECT,[J_FAULT]=S_J_FAULT,[J_ACK]=S_J_ACK,[J_INCREMENT]=S_J_INCREMENT,
        [J_REJECTED]=S_J_REJECTED,[J_TIMEOUT]=S_J_TIMEOUT,[J_RESTART]=S_J_RESTART,
        [J_TOOL_SAVE]=S_J_TOOL_SAVE,[J_TOOL_SELECT]=S_J_TOOL_SELECT,[J_RPM]=S_SPINDLE_SET,
        [J_OVERRIDE]=S_OVERRIDE,[J_FRAME]=S_J_FRAME,[J_ZERO_X]=S_J_ZERO_X,[J_ZERO_Z]=S_J_ZERO_Z,
        [J_ZERO_ALL]=S_J_ZERO_ALL,[J_CAN_UP]=S_J_CAN_UP,[J_CAN_LOST]=S_J_CAN_LOST,
        [J_WIFI_UP]=S_J_WIFI_UP,[J_WIFI_LOST]=S_J_WIFI_LOST,
    };
    unsigned indices[JOURNAL_CAPACITY];
    unsigned count=0;
    for(unsigned i=0;i<model.journal.count;i++) {
        journal_entry_t entry;
        if(journal_get(&model.journal,i,&entry) &&
           (!log_links_only || entry.kind==J_CAN_UP || entry.kind==J_CAN_LOST ||
            entry.kind==J_WIFI_UP || entry.kind==J_WIFI_LOST))
            indices[count++]=i;
    }
    unsigned long overwritten=model.journal.overwritten;
    if(log_links_only)
        lv_label_set_text_fmt(log_summary,tr(NULL,S_FMT_JOURNAL_LINKS),count,model.journal.count,overwritten);
    else
        lv_label_set_text_fmt(log_summary,tr(NULL,S_FMT_JOURNAL_SUMMARY),count,overwritten);

    log_pages=count ? (count+JOURNAL_PAGE_SIZE-1)/JOURNAL_PAGE_SIZE : 1;
    if(log_page>=log_pages) log_page=log_pages-1;
    lv_obj_set_state(log_all,LV_STATE_CHECKED,!log_links_only);
    lv_obj_set_state(log_links,LV_STATE_CHECKED,log_links_only);
    lv_obj_set_state(log_previous,LV_STATE_DISABLED,log_page==0);
    lv_obj_set_state(log_next,LV_STATE_DISABLED,log_page+1==log_pages);
    lv_label_set_text_fmt(log_page_label,tr(NULL,S_FMT_PAGE),log_page+1,log_pages);
    for(unsigned i=0;i<JOURNAL_PAGE_SIZE;i++) {
        unsigned index=log_page*JOURNAL_PAGE_SIZE+i;
        journal_entry_t entry;
        if(index<count && journal_get(&model.journal,indices[index],&entry)) {
            string_id id=(unsigned)entry.kind<sizeof(labels)/sizeof(*labels)?labels[entry.kind]:S_J_REJECTED;
            lv_label_set_text_fmt(log_time[i],tr(NULL,S_FMT_TIME),(unsigned long)entry.ms);
            lv_label_set_text(log_event[i],tr(NULL,id));
            lv_label_set_text(log_reason[i],entry.fault==F_NONE?"":fault_text(entry.fault));
        } else {
            lv_label_set_text(log_time[i],"");
            lv_label_set_text(log_event[i],i==0 && count==0 ? tr(NULL,S_EMPTY) : "");
            lv_label_set_text(log_reason[i],"");
        }
    }
}
static void create_readouts(lv_obj_t *root) {
    panel(root,3,3,78,48,0x152431);
    lv_obj_t *logo=label(root,"TV4",11,3,66);
    lv_obj_set_style_text_font(logo,&tv4_bold_24,0);
    muted(label(root,"CNC",48,35,27));

    for(unsigned i=0;i<2;i++) {
        lv_obj_t *card=panel(root,89+(int)i*212,3,206,48,0x142633);
        const char *name=tr(NULL,i?S_Z:S_X);
        lv_obj_t *axis=label(card,name,10,3,125);
        if(device_panel)lv_label_set_text_fmt(axis,"%s · %s",name,tr(NULL,S_LOCAL_READOUT));
        lv_obj_set_style_text_color(axis,lv_color_hex(0x72c9ff),0);
        muted(label(card,"мм",168,3,26));
        lv_obj_t *value=label(card,"",5,19,196);
        lv_obj_set_style_text_align(value,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_set_style_text_font(value,&tv4_digits_32,0);
        if(i) z_value=value; else x_value=value;
    }
    const string_id units[]={S_RPM_UNIT,S_FEED_UNIT};
    for(unsigned i=0;i<2;i++) {
        lv_obj_t *card=panel(root,513+(int)i*98,3,92,48,0x142633);
        lv_obj_t *caption=label(card,"",7,3,82);
        lv_label_set_text_fmt(caption,"%c · %s",i?'F':'S',tr(NULL,units[i]));
        muted(caption);
        lv_obj_t *value=label(card,device_panel?tr(NULL,S_TELEMETRY_UNAVAILABLE):"",7,19,81);
        lv_obj_set_style_text_font(value,&tv4_ru_20,0);
        if(device_panel)muted(value);
        if(i) speed_value=value; else rpm_value=value;
    }
    lv_obj_t *wifi=button(root,S_BOOT_STEP_NETWORK,-1,709,3,85,48,false);
    lv_obj_align(lv_obj_get_child(wifi,0),LV_ALIGN_RIGHT_MID,-7,0);
    icon(wifi,&tv4_icon_wifi,8,13,22);
    wifi_view_set_indicator(lv_obj_get_child(wifi,-1));
    lv_obj_add_flag(wifi,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(wifi,nav_event,LV_EVENT_CLICKED,(void *)(uintptr_t)VIEW_WIFI);
}

static void create_manual_controls(lv_obj_t *root) {
    lv_obj_t *jog=panel(root,89,56,395,237,0x172631);
    lv_obj_t *heading=label(jog,tr(NULL,device_panel?S_LOCAL_JOG:S_JOG),14,12,365);
    lv_obj_set_style_text_font(heading,&tv4_ru_20,0);
    const string_id directions[]={S_X_MINUS,S_X_PLUS,S_Z_MINUS,S_Z_PLUS};
    const event_t moves[]={EV_X_MINUS,EV_STEP,EV_Z_MINUS,EV_Z_PLUS};
    for(unsigned i=0;i<4;i++) {
        lv_obj_t *b=button(jog,directions[i],moves[i],13+(int)(i%2)*188,48+(int)(i/2)*92,181,83,false);
        lv_obj_set_style_text_font(b,&tv4_bold_24,0);
        lv_obj_set_style_text_color(b,lv_color_hex(0xc3e9ff),0);
        lv_obj_set_style_border_color(b,lv_color_hex(0x367fa6),0);
    }
    lv_obj_t *steps=panel(root,89,302,395,101,0x172631);
    muted(label(steps,tr(NULL,S_INCREMENT),14,12,365));
    const string_id increments_labels[]={S_INC_1,S_INC_10,S_INC_100,S_INC_1000};
    for(unsigned i=0;i<4;i++) {
        increments[i]=button(steps,increments_labels[i],EV_INC_1+(int)i,13+(int)i*94,36,87,51,i==1);
        lv_obj_set_style_text_font(increments[i],&tv4_ru_14,0);
    }

    lv_obj_t *coordinates=panel(root,494,56,300,142,0x172631);
    heading=label(coordinates,tr(NULL,S_J_FRAME),14,10,272);
    lv_obj_set_style_text_font(heading,&tv4_ru_14,0);
    frame_control=button(coordinates,S_MACHINE_TAG,EV_FRAME_TOGGLE,13,34,134,48,false);
    zero_all_button=button(coordinates,S_WORK_ZERO,-1,154,34,133,48,false);
    lv_obj_add_flag(zero_all_button,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(zero_all_button,request_zero,LV_EVENT_CLICKED,(void *)(uintptr_t)EV_ZERO_WORK_ALL);
    const string_id zero_labels[]={S_J_ZERO_X,S_J_ZERO_Z};
    const event_t zeros[]={EV_ZERO_WORK_X,EV_ZERO_WORK_Z};
    for(unsigned i=0;i<2;i++) {
        zero_targets[i]=button(coordinates,zero_labels[i],-1,13+(int)i*141,87,133,45,false);
        lv_obj_add_flag(zero_targets[i],LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(zero_targets[i],request_zero,LV_EVENT_CLICKED,(void *)(uintptr_t)zeros[i]);
    }

    lv_obj_t *rates=panel(root,494,207,300,120,0x172631);
    muted(label(rates,tr(NULL,S_OVERRIDE),14,8,214));
    override_value=label(rates,"100%",238,8,47);
    lv_obj_set_style_text_align(override_value,LV_TEXT_ALIGN_RIGHT,0);
    override_slider=lv_slider_create(rates);
    lv_obj_set_pos(override_slider,17,40);
    lv_obj_set_size(override_slider,267,10);
    lv_slider_set_range(override_slider,0,150);
    lv_slider_set_value(override_slider,100,LV_ANIM_OFF);
    lv_obj_set_ext_click_area(override_slider,17);
    lv_obj_add_event_cb(override_slider,override_changed,LV_EVENT_VALUE_CHANGED,NULL);
    lv_obj_set_style_bg_color(override_slider,lv_color_hex(0x009dff),LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(override_slider,lv_color_hex(0x49b8ff),LV_PART_KNOB);
    lv_obj_set_style_pad_all(override_slider,5,LV_PART_KNOB);
    manual_rate_value=label(rates,"",14,64,69);
    lv_obj_set_style_text_font(manual_rate_value,&tv4_ru_14,0);
    if(!device_panel)muted(label(rates,tr(NULL,S_MM_REV),91,66,68));
    muted(label(rates,tr(NULL,device_panel?S_LOCAL_SPINDLE_SET:S_SPINDLE_SET),14,94,156));
    lv_obj_t *minus=button(rates,S_X_MINUS,EV_RPM_MINUS,178,65,51,47,false);
    lv_obj_t *plus=button(rates,S_X_PLUS,EV_RPM_PLUS,236,65,51,47,false);
    lv_label_set_text(lv_obj_get_child(minus,0),"−");
    lv_label_set_text(lv_obj_get_child(plus,0),"+");
    lv_obj_set_style_text_font(minus,&tv4_ru_20,0);
    lv_obj_set_style_text_font(plus,&tv4_ru_20,0);

    lv_obj_t *tool=panel(root,494,336,300,67,0x172631);
    home_tool_id=label(tool,"",14,6,47);
    lv_obj_set_style_text_font(home_tool_id,&tv4_ru_14,0);
    home_tool_code=label(tool,"",64,8,106);muted(home_tool_code);
    home_tool_name=label(tool,"",14,26,156);
    muted(label(tool,"R",14,46,14));
    home_tool_radius=label(tool,"",31,46,85);
    muted(label(tool,"мм",117,46,40));
    button(tool,S_RESET,EV_ACK,180,10,107,47,false);
}

static void clear_device_readouts(void) {
    model.x_um=model.z_um=0;
    model.rpm=model.feed=0;
}

void dashboard_create(dashboard_source source) {
    device_panel=source==DASHBOARD_DEVICE;
    threads_panel=NULL;threads_group=threads_page=0;threads_dirty=false;
    threads_size=threads_variant=threads_turn_index=0;
    threads_show_profile=false;
    parts_panel=NULL;parts_group=PART_CONE;
    parts_index=parts_page=parts_diameter=0;parts_length=parts_morse_length=1;
    parts_dirty=parts_end_view=false;
    settings_panel=NULL;firmware_view=(firmware_view_t){0};firmware_info_reset(&firmware_info);
    search_panel=NULL;program_filter[0]='\0';
    line_panel=NULL;program_panel=NULL;program_intent=-1;program_busy=program_available=false;program_count=0;
    program_source_line=0;
    program_directory[0]=program_name[0]='\0';program_first=(program_cursor){0};program_history_count=0;program_text_next=false;
    program_list_previous=program_list_next=false;
    zero_requested=zero_close=false;zero_dialog=NULL;
    override_pending=false;
    diag_can_panel=NULL;diag_page=DIAG_OVERVIEW;diag_page_requested=false;
    diagnostics_init(&diagnostics,lv_tick_get());
    wifi_online=false;log_links_only=false;log_pages=1;
    model_init(&model); read_pos=write_pos=used=0; pending_fault=EV_STEP; dropped_events=0; view_valid=false; view=VIEW_HOME; view_requested=false; home_count=log_page=0; metrics_valid=false; metrics_revision=rendered_metrics=0;
    model.step_um=10;
    if(device_panel)clear_device_readouts();
    else {
        /* Reference values used in the host visual preview. */
        model.x_um=25430; model.z_um=-142850; model.rpm=1250; model.feed=180;
    }
    lv_obj_t *s=lv_screen_active(); lv_obj_remove_style_all(s);
    lv_obj_set_style_bg_opa(s,LV_OPA_COVER,0);
    lv_obj_set_style_bg_color(s,lv_color_hex(0x03080c),0);
    lv_obj_set_style_text_color(s,lv_color_hex(0xffffff),0);
    lv_obj_set_style_text_font(s,&tv4_ru_12,0);
    create_readouts(s);
    panel(s,3,55,78,348,0x142330);
    line(s,12,228,60,1);
    string_id nav[]={S_HOME,S_PROGRAM,S_TOOLS,S_SETTINGS,S_DIAG,S_LOG};
    const lv_image_dsc_t *icons[]={&tv4_icon_home,&tv4_icon_code,&tv4_icon_tool,&tv4_icon_sliders,&tv4_icon_pulse,&tv4_icon_file};
    for(unsigned i=0;i<6;i++) {
        int y=58+(int)i*57+(i>=3?4:0);
        lv_obj_t *n=button(s,nav[i],-1,4,y,77,54,i==0); navigation[i]=n;
        lv_obj_set_style_text_font(n,&tv4_ru_12,0);
        lv_obj_set_style_bg_color(n,lv_color_hex(0x003b66),0);
        lv_obj_set_style_border_color(n,lv_color_hex(0x00c8ff),0);
        lv_obj_set_style_shadow_color(n,lv_color_hex(0x009fff),0);
        lv_obj_t *t=lv_obj_get_child(n,0);lv_obj_align(t,LV_ALIGN_BOTTOM_MID,0,-4);
        icon(n,icons[i],27,6,21);
        static const dashboard_view_t targets[]={VIEW_HOME,VIEW_PROGRAM,VIEW_TOOLS,VIEW_SETTINGS,VIEW_DIAGNOSTICS,VIEW_LOG};
        lv_obj_add_flag(n,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(n,nav_event,LV_EVENT_CLICKED,(void *)(uintptr_t)targets[i]);
        if(i) {
            lv_obj_set_style_bg_opa(n,LV_OPA_TRANSP,0);lv_obj_set_style_border_opa(n,LV_OPA_TRANSP,0);
            lv_obj_set_style_shadow_opa(n,LV_OPA_TRANSP,0);muted(t);
        }
    }
    unsigned home_start=lv_obj_get_child_count(s);
    create_manual_controls(s);
    for(unsigned i=home_start;i<lv_obj_get_child_count(s);i++) {
        if(home_count<96) home_objects[home_count++]=lv_obj_get_child(s,i);
    }
    create_views(s);
    panel(s,5,413,594,44,0x172630);
    muted(label(s,tr(NULL,S_CONTROLLER),18,417,115));
    controller_link=label(s,tr(NULL,S_OFF),18,434,112);muted(controller_link);
    can_badge=label(s,"CAN",132,434,36);muted(can_badge);
    controller_online=false;line(s,174,420,1,29);
    muted(label(s,tr(NULL,S_TEMPERATURE),189,417,110));
    lv_obj_t *temperature=label(s,device_panel?tr(NULL,S_TELEMETRY_UNAVAILABLE):"36 °C",189,434,105);
    if(device_panel)muted(temperature);
    lv_obj_set_style_text_font(temperature,&tv4_ru_14,0);
    line(s,312,420,1,29);
    muted(label(s,tr(NULL,S_VOLTAGE),326,417,104));
    lv_obj_t *voltage=label(s,device_panel?tr(NULL,S_TELEMETRY_UNAVAILABLE):"24.1 В",326,434,102);
    if(device_panel)muted(voltage);
    lv_obj_set_style_text_font(voltage,&tv4_ru_14,0);
    line(s,432,420,1,29);
    displayed_time_minutes=UINT64_MAX;
    displayed_wall_clock=false;
    clock_caption=label(s,tr(NULL,S_UPTIME),448,415,140);muted(clock_caption);
    panel_clock=label(s,"--:--",448,432,140);
    lv_obj_set_style_text_font(panel_clock,&tv4_ru_20,0);
    /* Hazard stripes are decorative; a screen STOP is never a safety E-stop. */
    lv_obj_t *hazard=panel(s,607,413,187,49,0xdec028);
    lv_obj_set_style_bg_grad_color(hazard,lv_color_hex(0xb6900a),0);
    for(int i=0;i<2;i++) for(int j=0;j<4;j++) line(s,609+i*179,414+j*12,5,7);
    lv_obj_t *stop=button(s,S_STOP,EV_STOP,619,413,163,49,false);
    icon(stop,&tv4_icon_alert,10,5,23);
    lv_obj_t *v=lv_obj_get_child(stop,0); lv_obj_set_style_text_font(v,&tv4_ru_20,0); lv_obj_align(v,LV_ALIGN_TOP_MID,14,3);
    v=label(stop,tr(0,S_STOP_NOTE),6,31,153);lv_obj_set_style_text_align(v,LV_TEXT_ALIGN_CENTER,0);
    coordinate_frame=label(s,"",12,463,355);muted(coordinate_frame);
    status=label(s,"",383,463,212);
    lv_obj_set_style_text_color(status,lv_color_hex(0xffcb61),0);
    frames=0; log_ms=lv_tick_get();
    lv_display_add_event_cb(lv_display_get_default(),render_event,LV_EVENT_ALL,NULL);
    dashboard_update();
}
void dashboard_set_device_time(uint64_t uptime_seconds,uint64_t utc_seconds)
{
    struct tm local;
    bool wall_clock=panel_time_almaty(utc_seconds,&local);
    uint64_t minutes=(wall_clock ? utc_seconds : uptime_seconds)/60;
    if(displayed_time_minutes==minutes && displayed_wall_clock==wall_clock)
        return;
    displayed_time_minutes=minutes;
    displayed_wall_clock=wall_clock;
    if(wall_clock) {
        lv_label_set_text_fmt(panel_clock,"%02d:%02d",local.tm_hour,local.tm_min);
        lv_label_set_text_fmt(clock_caption,"%02d.%02d.%04d",local.tm_mday,local.tm_mon+1,local.tm_year+1900);
        return;
    }
    lv_label_set_text_static(clock_caption,tr(NULL,S_UPTIME));
    if(minutes<100u*60u)
        lv_label_set_text_fmt(panel_clock,"%02u:%02u",(unsigned)(minutes/60),(unsigned)(minutes%60));
    else {
        uint64_t days=minutes/(24u*60u);
        if(days<=999)
            lv_label_set_text_fmt(panel_clock,"%u д",(unsigned)days);
        else
            lv_label_set_text_static(panel_clock,"999+ д");
    }
}

void dashboard_set_controller_link(bool online)
{
    if (controller_online == online)
        return;
    controller_online = online;
    journal_push(&model.journal,lv_tick_get(),online ? J_CAN_UP : J_CAN_LOST,F_NONE);
    lv_color_t color = lv_color_hex(online ? 0x71e397 : 0x9db7ca);
    lv_label_set_text(controller_link, tr(NULL, online ? S_LINK_UP : S_OFF));
    lv_obj_set_style_text_color(controller_link, color, 0);
    lv_obj_set_style_text_color(can_badge, color, 0);
}

void dashboard_set_wifi_link(bool online)
{
    if(wifi_online == online)
        return;
    wifi_online = online;
    journal_push(&model.journal,lv_tick_get(),online ? J_WIFI_UP : J_WIFI_LOST,F_NONE);
}

void dashboard_update(void) {
    if(view==VIEW_FIRMWARE) {tv4_update_snapshot update;tv4_ota_service_snapshot(&update);firmware_view_ota_update(&firmware_view,&update);}
    if(diag_page_requested) {
        diag_page=diag_page==requested_diag_page?DIAG_OVERVIEW:requested_diag_page;
        diag_page_requested=false;
        view_valid=false;
        if(diag_page==DIAG_CAN && !diag_can_panel)create_can_diagnostics();
        if(diag_can_panel)lv_obj_update_flag(diag_can_panel,LV_OBJ_FLAG_HIDDEN,diag_page!=DIAG_CAN);
        lv_obj_update_flag(diag_fixture,LV_OBJ_FLAG_HIDDEN,diag_page==DIAG_CAN);
        lv_obj_update_flag(resource_panel,LV_OBJ_FLAG_HIDDEN,diag_page!=DIAG_RESOURCES);
        lv_obj_update_flag(diag_left,LV_OBJ_FLAG_HIDDEN,diag_page!=DIAG_OVERVIEW);
        lv_obj_update_flag(diag_right,LV_OBJ_FLAG_HIDDEN,diag_page!=DIAG_OVERVIEW);
        lv_obj_set_state(diag_toggles[0],LV_STATE_CHECKED,diag_page==DIAG_RESOURCES);
        lv_obj_set_state(diag_toggles[1],LV_STATE_CHECKED,diag_page==DIAG_CAN);
    }
    apply_view();
#if CONFIG_TV4_CL57_BENCH
    if(drive_panel)refresh_drive();
#endif

    if(threads_panel && threads_dirty)refresh_threads();
    if(parts_panel && parts_dirty)refresh_parts();
    if(program_panel)update_program_view();
    bool was_connected=model.connected;
    model_tick(&model,lv_tick_get());
    if(was_connected && !model.connected)diag_increment(&diagnostics.record.mock_can_timeouts);
    while(used) {
        touch_latency_ms=lv_tick_elaps(event_ms[read_pos]);
        diagnostics_event(&diagnostics,touch_latency_ms);
        event_t event=queue[read_pos];
        bool restart_local=device_panel && event==EV_NEW_SIM && model.mode!=SIMULATION;
        model_event(&model,event);
        if(restart_local && model.mode==SIMULATION)clear_device_readouts();
        read_pos=(read_pos+1)%8; used--;
    }
    model.rejected+=dropped_events; dropped_events=0;
    if(pending_fault!=EV_STEP) { model_event(&model,pending_fault); pending_fault=EV_STEP; }
    if(override_pending) { model_set_feed_override(&model,pending_override); override_pending=false; view_valid=false; }
    update_zero_dialog();
    tools_view_update(&model);
    wifi_view_update();
    if(diagnostics_window(&diagnostics,lv_tick_get()))metrics_revision++;
    uint32_t elapsed=lv_tick_elaps(log_ms);
    if(elapsed>=1000) {
        free_bytes=0;
#ifdef ESP_PLATFORM
        free_bytes=esp_get_free_heap_size();
#else
        lv_mem_monitor_t mem; lv_mem_monitor(&mem); free_bytes=mem.free_size;
#endif
        measured_fps=frames*1000/elapsed; metrics_valid=true; metrics_revision++;
        frames=0; log_ms=lv_tick_get();
    }
    /* Do not allocate/repaint unchanged text on every owner-loop iteration. */
    if(view_valid && rendered.mode==model.mode && rendered.x_um==model.x_um &&
       rendered.z_um==model.z_um && rendered.work_x_um==model.work_x_um &&
       rendered.work_z_um==model.work_z_um && rendered.work_frame==model.work_frame && rendered.rpm==model.rpm &&
       rendered.feed==model.feed && rendered.feed_override==model.feed_override && rendered.step_um==model.step_um && rendered.fault==model.fault &&
       rendered.tools.revision==model.tools.revision && rendered.tool==model.tool &&
       rendered.connected==model.connected && rendered.rejected==model.rejected &&
       rendered.journal.total==model.journal.total && (view!=VIEW_DIAGNOSTICS || rendered_metrics==metrics_revision)) return;
    rendered=model; view_valid=true; rendered_metrics=metrics_revision;
    if(view==VIEW_DIAGNOSTICS) refresh_diagnostics();
    if(view==VIEW_LOG) refresh_journal();
    static const string_id tool_names[]={S_TOOL_NAME,S_TOOL_NAME_2,S_TOOL_NAME_3,S_TOOL_NAME_4};
    static const string_id tool_codes[]={S_TOOL_CODE_1,S_TOOL_CODE_2,S_TOOL_CODE_3,S_TOOL_CODE_4};
    unsigned active_tool=model.tools.active;
    lv_label_set_text_fmt(home_tool_id,tr(0,S_FMT_TOOL_ID),active_tool+1);
    lv_label_set_text(home_tool_name,tr(0,tool_names[active_tool]));
    lv_label_set_text(home_tool_code,tr(0,tool_codes[active_tool]));
    long radius=model.tools.geometry[active_tool].radius_um;
    lv_label_set_text_fmt(home_tool_radius,"%ld.%03ld",radius/1000,radius%1000);
    string_id id=S_DEMO;
    switch(model.mode) {
    case DISCONNECTED:id=S_DISCONNECTED;break;
    case READY:id=S_READY;break;
    case HOLD:id=S_PAUSE;break;
    case FAULT:id=S_FAULT;break;
    default:break;
    }
#if CONFIG_TV4_CL57_BENCH
    if(view==VIEW_CL57 && dashboard_drive_healthy())id=S_CL57_TITLE;
#endif
    lv_label_set_text(status,tr(0,id));
    lv_label_set_text(coordinate_frame,tr(NULL,model.work_frame?S_WORK_FRAME:S_MACHINE_FRAME));
    lv_label_set_text(lv_obj_get_child(frame_control,0),tr(NULL,model.work_frame?S_WORK_TAG:S_MACHINE_TAG));
    lv_obj_set_style_text_color(coordinate_frame,lv_color_hex(model.work_frame?0x46c5ff:0xc1d6e8),0);
    bool zero_allowed=model.mode==SIMULATION && !model.connected;
    for(unsigned i=0;i<3;i++) {
        lv_obj_t *o=i==2?zero_all_button:zero_targets[i];
        if(zero_allowed)lv_obj_remove_state(o,LV_STATE_DISABLED);else lv_obj_add_state(o,LV_STATE_DISABLED);
        lv_obj_set_style_opa(o,zero_allowed?LV_OPA_COVER:LV_OPA_40,0);
    }
    long x=model_display_x(&model), z=model_display_z(&model);
    lv_label_set_text_fmt(x_value,"%s%03ld.%03ld", x<0?"-":"+", (x<0?-x:x)/1000, (x<0?-x:x)%1000);
    lv_label_set_text_fmt(z_value,"%s%03ld.%03ld", z<0?"-":"+", (z<0?-z:z)/1000, (z<0?-z:z)%1000);
    if(device_panel)lv_label_set_text_fmt(manual_rate_value,"%u",model.rpm);
    else {
        lv_label_set_text_fmt(rpm_value,"%u",model.rpm);
        lv_label_set_text_fmt(speed_value,"%u",model.feed);
        unsigned feed_per_rev=model.rpm?(unsigned)model.feed*1000u/model.rpm:0;
        lv_label_set_text_fmt(manual_rate_value,"%u.%03u",feed_per_rev/1000,feed_per_rev%1000);
    }
    lv_label_set_text_fmt(override_value,"%u%%",model.feed_override);
    lv_slider_set_value(override_slider,model.feed_override,LV_ANIM_OFF);
    if(model.mode==SIMULATION && !model.connected) lv_obj_remove_state(override_slider,LV_STATE_DISABLED);
    else lv_obj_add_state(override_slider,LV_STATE_DISABLED);
    int32_t steps[]={1,10,100,1000};
    for(int i=0;i<4;i++) {
        lv_obj_set_style_bg_color(increments[i],lv_color_hex(model.step_um==steps[i]?0x009fff:0x354451),0);
        lv_obj_set_style_bg_grad_color(increments[i],lv_color_hex(model.step_um==steps[i]?0x0052bb:0x111c25),0);
        lv_obj_set_style_shadow_color(increments[i],lv_color_hex(model.step_um==steps[i]?0x009cff:0x000000),0);
        lv_obj_set_style_shadow_width(increments[i],model.step_um==steps[i]?14:10,0);
        lv_obj_set_style_shadow_opa(increments[i],model.step_um==steps[i]?LV_OPA_50:LV_OPA_90,0);
        lv_obj_set_style_border_color(increments[i],lv_color_hex(model.step_um==steps[i]?0x40d9ff:0x657d91),0);
    }
}

model_t dashboard_snapshot(void) { return model; }
