/* Built only into an explicit two-node bench. UI callbacks publish intent.
 * Controls for simulated axes and the production program view never call here. */
static lv_obj_t *drive_panel,*drive_state,*drive_feedback,*drive_counter,*drive_speed;
static lv_obj_t *drive_arm,*drive_start,*drive_direction[2],*drive_brake,*drive_slider;
static uint16_t drive_target=CL57_DEFAULT_HZ;
static uint32_t drive_redraw;
static bool drive_dirty;

static void drive_select(lv_event_t *event)
{
    uintptr_t selection=(uintptr_t)lv_event_get_user_data(event);
    if(selection>CL57_BRAKE) {
        lv_slider_set_value(drive_slider,(int32_t)selection,LV_ANIM_OFF);
        drive_target=(uint16_t)selection;
        tv4_cl57_request(CL57_KEEP,drive_target);
    } else {
        tv4_cl57_request((cl57_op)selection,drive_target);
    }
    drive_dirty=true;
}

static void drive_frequency_event(lv_event_t *e)
{
    drive_target=(uint16_t)lv_slider_get_value(lv_event_get_target(e));
    tv4_cl57_request(CL57_KEEP,drive_target);
    drive_dirty=true;
}

static lv_obj_t *drive_key(string_id caption,uintptr_t action,int x,int y,int w,int h,bool highlighted)
{
    lv_obj_t *key=button(drive_panel,caption,-1,x,y,w,h,highlighted);
    lv_obj_add_flag(key,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(key,drive_select,action==CL57_STOP?LV_EVENT_PRESSED:LV_EVENT_CLICKED,
                        (void *)action);
    lv_obj_set_style_opa(key,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_set_style_border_color(key,lv_color_hex(0x27d3ff),LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(key,lv_color_hex(0x007abd),LV_STATE_CHECKED);
    return key;
}

static void create_drive(lv_obj_t *root)
{
    drive_panel=panel(root,89,56,705,347,0x14212b);
    lv_obj_t *heading=label(drive_panel,tr(NULL,CL57_C3?S_CL57_TITLE90:CL57_MAX_HZ==2000?S_CL57_TITLE60:S_CL57_TITLE),16,11,385);
    lv_obj_set_style_text_font(heading,&tv4_ru_20,0);
    drive_state=label(drive_panel,"",415,11,270);
    lv_obj_set_style_text_align(drive_state,LV_TEXT_ALIGN_RIGHT,0);
    lv_obj_set_style_text_font(drive_state,&tv4_ru_20,0);
    muted(label(drive_panel,tr(NULL,S_CL57_HINT),16,42,668));
    drive_feedback=label(drive_panel,"",16,64,675);
    lv_obj_set_style_text_font(drive_feedback,&tv4_ru_20,0);
    drive_counter=label(drive_panel,"",16,95,675);
    lv_obj_set_style_text_font(drive_counter,&tv4_ru_14,0);
    drive_speed=label(drive_panel,"",16,128,668);
    lv_obj_set_style_text_font(drive_speed,&tv4_ru_20,0);

    drive_slider=lv_slider_create(drive_panel);
    lv_obj_set_pos(drive_slider,30,179);
    lv_obj_set_size(drive_slider,CL57_C3?191:CL57_MAX_HZ==2000?274:373,13);
    lv_slider_set_range(drive_slider,CL57_MIN_HZ,CL57_MAX_HZ);
    lv_slider_set_value(drive_slider,drive_target,LV_ANIM_OFF);
    lv_obj_set_ext_click_area(drive_slider,15);
    lv_obj_add_event_cb(drive_slider,drive_frequency_event,LV_EVENT_VALUE_CHANGED,NULL);
    if(CL57_C3) {
        drive_key(S_CL57_PRESET400,400,253,159,100,51,false);
        drive_key(S_CL57_PRESET1000,1000,363,159,101,51,false);
        drive_key(S_CL57_PRESET2000,2000,474,159,101,51,false);
        drive_key(S_CL57_PRESET3000,3000,585,159,102,51,false);
    } else if(CL57_MAX_HZ==2000) {
        drive_key(S_CL57_PRESET400,400,336,159,111,51,false);
        drive_key(S_CL57_PRESET1000,1000,455,159,111,51,false);
        drive_key(S_CL57_PRESET2000,2000,574,159,113,51,false);
    } else {
        drive_key(S_CL57_PRESET400,400,437,159,118,51,false);
        drive_key(S_CL57_PRESET1000,1000,565,159,122,51,false);
    }
    drive_direction[0]=drive_key(S_CL57_FORWARD,CL57_FORWARD,16,221,158,50,false);
    drive_direction[1]=drive_key(S_CL57_REVERSE,CL57_REVERSE,183,221,158,50,false);
    drive_arm=drive_key(S_CL57_ARM,CL57_ARM,350,221,167,50,false);
    drive_start=drive_key(S_CL57_START,CL57_START,526,221,161,50,true);
    drive_brake=drive_key(S_CL57_BRAKE,CL57_BRAKE,16,282,307,52,false);
    lv_obj_t *stop=drive_key(S_STOP,CL57_STOP,335,282,352,52,false);
    lv_obj_set_style_bg_color(stop,lv_color_hex(0xf31a39),0);
    lv_obj_set_style_bg_grad_color(stop,lv_color_hex(0xa3031b),0);
    lv_obj_set_style_text_font(stop,&tv4_ru_20,0);
    drive_dirty=true;
}

static void refresh_drive(void)
{
    if(!drive_dirty && lv_tick_elaps(drive_redraw)<100)return;
    drive_redraw=lv_tick_get();
    drive_dirty=false;
    cl57_status sample={0};
    bool available=tv4_cl57_snapshot(&sample);
    static const string_id state_ids[]={S_CL57_SYNC,S_CL57_IDLE,S_CL57_ARMED,S_CL57_MOVING,
        S_CL57_SLOWING,S_CL57_WAIT,S_FAULT};
    lv_label_set_text_static(drive_state,available?tr(NULL,state_ids[sample.phase]):tr(NULL,S_CL57_LOST));
    lv_obj_set_style_text_color(drive_state,lv_color_hex(available?0x68dfff:0xffc160),0);
    lv_label_set_text_fmt(drive_speed,tr(NULL,S_CL57_TARGET),drive_target,
                          drive_target*3u/100u,drive_target*3u%100u);
    if(available) {
        lv_label_set_text_fmt(drive_feedback,tr(NULL,S_CL57_FEEDBACK),sample.hz,
            sample.hz*3u/100u,sample.hz*3u%100u,tr(NULL,sample.reverse?S_CL57_REVERSE:S_CL57_FORWARD));
        lv_label_set_text_fmt(drive_counter,tr(NULL,S_CL57_PULSES),
                              tr(NULL,sample.timer?S_CL57_ON:S_CL57_OFF),(unsigned long)sample.pulses);
    } else {
        lv_label_set_text_static(drive_feedback,tr(NULL,S_CL57_MISSING));
        lv_label_set_text_static(drive_counter,tr(NULL,S_CL57_UNKNOWN));
    }
    bool idle=available && sample.phase==CL57_IDLE && !sample.timer;
    bool running=available && sample.phase==CL57_RUN;
    for(unsigned i=0;i<2;i++) {
        lv_obj_set_state(drive_direction[i],LV_STATE_DISABLED,!idle && !running);
        lv_obj_set_state(drive_direction[i],LV_STATE_CHECKED,available && i==(unsigned)sample.reverse);
    }
    lv_obj_set_state(drive_arm,LV_STATE_DISABLED,!idle);
    lv_obj_set_state(drive_start,LV_STATE_DISABLED,!available || sample.phase!=CL57_ARMED);
    lv_obj_set_state(drive_brake,LV_STATE_DISABLED,!running);
}
