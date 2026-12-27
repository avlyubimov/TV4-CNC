#include "lvgl.h"
#include "dashboard.h"
#include "boot_view.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strings.h"
#include "wifi_service.h"
#include "wifi_editor.h"
#include "src/widgets/buttonmatrix/lv_buttonmatrix_private.h"
#include "layout_checks.h"
#include "firmware_view.h"
#include "tools_view.h"
#include "tool_storage.h"
#include "program_storage.h"
#include <unistd.h>
#include <sys/stat.h>
static bool ota_fixture;
static tv4_update_snapshot ota_sample;
static unsigned ota_posts;static tv4_update_command ota_posted;
void __real_tv4_ota_service_snapshot(tv4_update_snapshot *);
bool __real_tv4_ota_service_request(tv4_update_command);
void __wrap_tv4_ota_service_snapshot(tv4_update_snapshot *out) {
    if(ota_fixture)*out=ota_sample;else __real_tv4_ota_service_snapshot(out);
}
bool __wrap_tv4_ota_service_request(tv4_update_command cmd) {
    if(!ota_fixture)return __real_tv4_ota_service_request(cmd);
    ota_posts++;ota_posted=cmd;return true;
}
static bool tool_fixture,tool_result_ready;
static tool_store_result tool_result;
static tools_t tool_request;
static unsigned tool_requests;
bool __real_tool_storage_start(void);
bool __real_tool_storage_submit(const tools_t *tools);
bool __real_tool_storage_poll(tool_store_result *result);
bool __wrap_tool_storage_start(void) {
    return tool_fixture || __real_tool_storage_start();
}
bool __wrap_tool_storage_submit(const tools_t *tools) {
    if(!tool_fixture)return __real_tool_storage_submit(tools);
    tool_request=*tools;
    tool_requests++;
    return true;
}
bool __wrap_tool_storage_poll(tool_store_result *result) {
    if(!tool_fixture)return __real_tool_storage_poll(result);
    if(!tool_result_ready)return false;
    *result=tool_result;
    tool_result_ready=false;
    return true;
}
static const char *program_fixture;
static bool program_pending;
static uint64_t fixture_capacity;
static program_result program_reply;
bool __wrap_program_storage_available(void) { return program_fixture!=NULL; }
bool __wrap_program_storage_request(const program_request *request) {
    assert(program_fixture && !program_pending);
    program_read_files(program_fixture,request,&program_reply);
    if(request->kind==PROGRAM_LIST && program_reply.status==PROGRAM_OK)
        program_reply.list.card_bytes=fixture_capacity;
    program_pending=true;
    return true;
}
bool __wrap_program_storage_poll(program_result *out) {
    if(!program_pending)return false;
    *out=program_reply;program_pending=false;
    return true;
}
static uint32_t pixels[800*480];
_Alignas(4) static uint8_t drawbuf[800*40*4];
static bool rgb565;
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *map) {
    uint32_t *p=(uint32_t *)map; uint16_t *p16=(uint16_t *)map;
    for(int y=a->y1;y<=a->y2;y++) for(int x=a->x1;x<=a->x2;x++) {
        if(rgb565) {
            uint16_t v=*p16++;
            unsigned r=(v>>11)&31, g=(v>>5)&63, b=v&31;
            pixels[y*800+x]=((r*255/31)<<16)|((g*255/63)<<8)|(b*255/31);
        } else pixels[y*800+x]=*p++;
    }
    lv_display_flush_ready(d);
}
static lv_obj_t *find_button(lv_obj_t *root,const char *text) {
    if(lv_obj_has_flag(root,LV_OBJ_FLAG_HIDDEN)) return NULL;
    if(lv_obj_check_type(root,&lv_button_class) && !strcmp(lv_label_get_text(lv_obj_get_child(root,0)),text)) return root;
    for(unsigned i=0;i<lv_obj_get_child_count(root);i++) {
        lv_obj_t *found=find_button(lv_obj_get_child(root,i),text);if(found)return found;
    }
    return NULL;
}
static void press_text(lv_obj_t *root,const char *text) {
    lv_obj_t *button=find_button(root,text);assert(button);
    lv_obj_send_event(button,LV_EVENT_CLICKED,NULL);dashboard_update();check_dashboard_layout(root);
}
static void press(lv_obj_t *root,string_id id) { press_text(root,tr(NULL,id)); }
static lv_obj_t *find_class(lv_obj_t *root,const lv_obj_class_t *type,unsigned *skip) {
    if(lv_obj_check_type(root,type)) { if(!*skip)return root;--*skip; }
    for(unsigned i=0;i<lv_obj_get_child_count(root);i++) {
        lv_obj_t *found=find_class(lv_obj_get_child(root,i),type,skip);if(found)return found;
    }
    return NULL;
}
static bool has_label(lv_obj_t *root,const char *text) {
    if(lv_obj_has_flag(root,LV_OBJ_FLAG_HIDDEN))return false;
    if(lv_obj_check_type(root,&lv_label_class) && !strcmp(lv_label_get_text(root),text))return true;
    for(unsigned i=0;i<lv_obj_get_child_count(root);i++)if(has_label(lv_obj_get_child(root,i),text))return true;
    return false;
}
static void file_key(lv_obj_t *root,const char *letter) {
    unsigned skip=0;
    lv_obj_t *matrix=find_class(root,&lv_buttonmatrix_class,&skip);
    assert(matrix);
    for(unsigned i=0;i<50;i++) {
        const char *key=lv_buttonmatrix_get_button_text(matrix,i);
        assert(key);
        if(!strcmp(key,letter)) {
            lv_buttonmatrix_set_selected_button(matrix,i);
            lv_obj_send_event(matrix,LV_EVENT_VALUE_CHANGED,NULL);
            dashboard_update();check_dashboard_layout(root);
            return;
        }
    }
    assert(false);
}
static void keyboard_press(lv_obj_t *keyboard,const char *key) {
    for(unsigned i=0;i<80;i++) {
        const char *text=lv_keyboard_get_button_text(keyboard,i);if(!text)break;
        if(!strcmp(text,key)) { lv_buttonmatrix_set_selected_button(keyboard,i);lv_obj_send_event(keyboard,LV_EVENT_VALUE_CHANGED,NULL);return; }
    }
    assert(false);
}
static void save_frame(const char *name) {
    char path[80];snprintf(path,sizeof(path),"%s%s.ppm",name,rgb565?"-rgb565":"");
    lv_refr_now(lv_display_get_default());
    FILE *file=fopen(path,"wb");assert(file);fprintf(file,"P6\n800 480\n255\n");
    for(unsigned i=0;i<800*480;i++) {
        unsigned char rgb[]={pixels[i]>>16,pixels[i]>>8,pixels[i]};assert(fwrite(rgb,1,3,file)==3);
    }
    fclose(file);
}

static unsigned plot_pixels(void) {
    lv_refr_now(lv_display_get_default());
    unsigned blue=0;
    for(unsigned y=161;y<303;y++) for(unsigned x=376;x<758;x++) {
        uint32_t color=pixels[y*800+x];
        if(((color>>16)&255)<120 && ((color>>8)&255)>150 && (color&255)>220) blue++;
    }
    return blue;
}
static void journal_preview(lv_obj_t *root) {
    press(root,S_LOG);
    assert(dashboard_get_view()==VIEW_LOG);
    assert(find_button(root,tr(NULL,S_JOURNAL_ALL)));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PREVIOUS)),LV_STATE_DISABLED));
    press(root,S_NEXT);
    assert(has_label(root,"Страница 2 из 4"));
    press(root,S_JOURNAL_LINKS);
    assert(has_label(root,tr(NULL,S_EMPTY)));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_NEXT)),LV_STATE_DISABLED));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_JOURNAL_LINKS)),LV_STATE_CHECKED));

    model_t before=dashboard_snapshot();
    dashboard_set_controller_link(false);
    dashboard_set_wifi_link(false);
    assert(dashboard_snapshot().journal.total==before.journal.total);
    lv_tick_inc(50);
    dashboard_set_controller_link(true);
    dashboard_set_controller_link(true);
    dashboard_set_wifi_link(true);
    dashboard_update();
    check_dashboard_layout(root);
    model_t connected=dashboard_snapshot();
    journal_entry_t latest;
    assert(connected.journal.total==before.journal.total+2);
    assert(journal_get(&connected.journal,0,&latest) && latest.kind==J_WIFI_UP && latest.ms==lv_tick_get());
    assert(journal_get(&connected.journal,1,&latest) && latest.kind==J_CAN_UP);
    assert(has_label(root,tr(NULL,S_J_CAN_UP)) && has_label(root,tr(NULL,S_J_WIFI_UP)));
    assert(!has_label(root,tr(NULL,S_J_INCREMENT)));

    lv_tick_inc(50);
    dashboard_set_controller_link(false);
    dashboard_set_wifi_link(false);
    dashboard_update();
    check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_J_CAN_LOST)) && has_label(root,tr(NULL,S_J_WIFI_LOST)));
    save_frame("journal-links");
    for(unsigned i=0;i<3;i++) {
        dashboard_set_controller_link(true);
        dashboard_set_wifi_link(true);
        dashboard_set_controller_link(false);
        dashboard_set_wifi_link(false);
    }
    dashboard_update();
    assert(has_label(root,"Страница 1 из 2"));
    press(root,S_NEXT);
    assert(has_label(root,"Страница 2 из 2"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_NEXT)),LV_STATE_DISABLED));

    /* Unrelated activity can evict every filtered entry from the shared ring. */
    for(unsigned i=0;i<JOURNAL_CAPACITY;i++) {
        assert(dashboard_post_event(EV_INC_10));
        dashboard_update();
    }
    assert(has_label(root,"Страница 1 из 1") && has_label(root,tr(NULL,S_EMPTY)));
    assert(!has_label(root,tr(NULL,S_J_CAN_LOST)));
    model_t after=dashboard_snapshot();
    assert(after.mode==before.mode && after.connected==before.connected);
    assert(after.x_um==before.x_um && after.z_um==before.z_um && after.rpm==before.rpm);
    press(root,S_JOURNAL_ALL);
    assert(has_label(root,tr(NULL,S_J_INCREMENT)) && !has_label(root,tr(NULL,S_EMPTY)));
}
LV_FONT_DECLARE(tv4_ru_20);
LV_FONT_DECLARE(tv4_ru_12);
static void tool_storage_preview(lv_obj_t *root) {
    assert(dashboard_post_event(EV_ACK));
    dashboard_update();
    press(root,S_TOOLS);
    tool_fixture=true;
    tools_view_storage_start();
    assert(has_label(root,tr(NULL,S_TOOL_LOADING)));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_SAVE)),LV_STATE_DISABLED));
    model_t before=dashboard_snapshot();
    tool_result=(tool_store_result){.status=TOOL_STORE_LOADED};
    tools_init(&tool_result.tools);
    tool_geometry_t geometry={.x_um=-350,.z_um=1100,.radius_um=750};
    assert(tools_save(&tool_result.tools,3,&geometry) && tools_activate(&tool_result.tools,3));
    tool_result_ready=true;
    dashboard_update();
    check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_TOOL_STORAGE_READY)));
    assert(dashboard_snapshot().tools.active==3);
    assert(dashboard_snapshot().tools.geometry[3].x_um==-350);
    assert(dashboard_snapshot().x_um==before.x_um);

    press_text(root,"-0,350");
    press(root,S_CLEAR);press_text(root,"±");press_text(root,"0");
    press_text(root,",");press_text(root,"2");press_text(root,"5");press(root,S_ACCEPT);
    assert(tool_requests==0);
    press(root,S_SAVE);
    assert(tool_requests==1 && tool_request.geometry[3].x_um==-250);
    assert(has_label(root,tr(NULL,S_TOOL_STORAGE_WRITING)));
    press(root,S_SAVE);
    assert(tool_requests==1);

    tool_result=(tool_store_result){.status=TOOL_STORE_WRITE_FAILED};
    tool_result_ready=true;
    dashboard_update();
    check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_TOOL_STORAGE_FAILED)));
    assert(dashboard_snapshot().tools.geometry[3].x_um==-250);
    press(root,S_SAVE);
    assert(tool_requests==2);
    tool_result=(tool_store_result){.status=TOOL_STORE_SAVED};
    tool_result_ready=true;
    dashboard_update();
    check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_TOOL_STORAGE_SAVED)));
    save_frame("tools-storage");

    char first_tool[80];
    snprintf(first_tool,sizeof(first_tool),tr(NULL,S_FMT_TOOL_ROW),1,tr(NULL,S_TOOL_SHORT_1));
    press_text(root,first_tool);
    press(root,S_ACTIVATE);
    assert(tool_requests==3 && tool_request.active==0);
    tool_result_ready=true;
    dashboard_update();
    tool_fixture=false;
    press(root,S_HOME);
}
static void thread_reference_preview(lv_obj_t *root) {
    press(root,S_TOOLS);
    model_t before=dashboard_snapshot();
    uint32_t children=lv_obj_get_child_count(root);
    press(root,S_THREADS);
    assert(dashboard_get_view()==VIEW_THREADS && lv_obj_get_child_count(root)==children+1);
    assert(has_label(root,"M3") && has_label(root,"0,350") && has_label(root,"1 / 5"));
    const string_id controls[]={S_THREADS_METRIC,S_THREADS_UN,S_THREADS_PIPE,S_THREADS_BSPT,
                                S_THREADS_NPT,S_PREVIOUS,S_NEXT,S_THREADS_BACK};
    for(unsigned i=0;i<sizeof(controls)/sizeof(*controls);i++) {
        lv_obj_t *button=find_button(root,tr(NULL,controls[i]));
        assert(button && lv_obj_has_flag(button,LV_OBJ_FLAG_CLICKABLE) && lv_obj_get_height(button)>=44);
    }
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PREVIOUS)),LV_STATE_DISABLED));
    assert(find_button(root,tr(NULL,S_STOP)));

    press(root,S_NEXT);
    assert(has_label(root,"M8") && has_label(root,"M10") && !has_label(root,"M3"));
    press_text(root,"M10");
    press_text(root,"1,250");
    press_text(root,"5");
    assert(has_label(root,"6,250") && has_label(root,"2 / 5"));
    assert(lv_obj_get_height(find_button(root,"M10"))>=44);
    assert(lv_obj_has_state(find_button(root,"1,250"),LV_STATE_CHECKED));
    save_frame("threads-reference");
    press(root,S_THREADS_PROFILE);
    assert(has_label(root,tr(NULL,S_THREADS_SECTION_M)) && has_label(root,"1,250"));
    assert(!has_label(root,"6,250"));
    save_frame("thread-profile-metric");
    press(root,S_THREADS_BACK_TO_TRAVEL);
    assert(has_label(root,"6,250"));
    press(root,S_NEXT);
    press(root,S_NEXT);
    press(root,S_NEXT);
    assert(has_label(root,"M36") && has_label(root,"5 / 5") && !has_label(root,"M10"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_NEXT)),LV_STATE_DISABLED));

    press(root,S_THREADS_UN);
    assert(find_button(root,"UNC · 20 TPI") && find_button(root,"UNF · 28 TPI"));
    press_text(root,"UNF · 28 TPI");
    press_text(root,"10");
    assert(has_label(root,"1/4") && has_label(root,"0,907") && has_label(root,"9,071"));

    press(root,S_THREADS_TR);
    press_text(root,"Tr 16");
    press_text(root,"5");
    assert(has_label(root,"4,000") && has_label(root,"20,000"));
    press(root,S_THREADS_PROFILE);
    assert(has_label(root,tr(NULL,S_THREADS_SECTION_TR)) && has_label(root,"4,000"));
    save_frame("thread-profile-trapezoid");
    press(root,S_THREADS_BACK_TO_TRAVEL);
    press_text(root,"10");

    press(root,S_THREADS_PIPE);
    assert(has_label(root,"G 1/8") && has_label(root,"0,907"));
    press_text(root,"G 1/4");
    assert(has_label(root,"Ниток/дюйм · 19") && has_label(root,"1,337") && has_label(root,"13,368"));
    assert(!find_button(root,"UNF · 28 TPI"));
    press(root,S_THREADS_PROFILE);
    assert(has_label(root,tr(NULL,S_THREADS_SECTION_G)) && has_label(root,"1,337"));
    save_frame("thread-profile-whitworth");
    press(root,S_THREADS_BACK_TO_TRAVEL);
    press(root,S_THREADS_BSPT);
    press_text(root,"R 1/2");
    assert(has_label(root,"Ниток/дюйм · 14") && has_label(root,"1,814") && has_label(root,"18,143"));
    press(root,S_THREADS_PROFILE);
    assert(has_label(root,tr(NULL,S_THREADS_SECTION_BSPT)));
    save_frame("thread-profile-bspt");
    press(root,S_THREADS_BACK_TO_TRAVEL);
    press(root,S_THREADS_NPT);
    press_text(root,"1/4 NPT");
    assert(has_label(root,"Ниток/дюйм · 18") && has_label(root,"1,411"));
    press(root,S_NEXT);
    press_text(root,"1 NPT");
    assert(has_label(root,"Ниток/дюйм · 11,5") && has_label(root,"2,209") && has_label(root,"22,087"));
    press(root,S_THREADS_PROFILE);
    assert(has_label(root,tr(NULL,S_THREADS_SECTION_NPT)));
    save_frame("thread-profile-npt");
    press(root,S_THREADS_BACK_TO_TRAVEL);
    press(root,S_THREADS_PIPE);
    press_text(root,"G 1/4");
    press(root,S_THREADS_BACK);
    assert(dashboard_get_view()==VIEW_TOOLS && lv_obj_get_child_count(root)==children);
    press(root,S_THREADS);
    assert(has_label(root,"13,368") && lv_obj_has_state(find_button(root,"10"),LV_STATE_CHECKED));
    press(root,S_HOME);
    assert(lv_obj_get_child_count(root)==children);
    model_t after=dashboard_snapshot();
    assert(after.x_um==before.x_um && after.z_um==before.z_um && after.rpm==before.rpm);
    assert(after.tools.revision==before.tools.revision && after.journal.count==before.journal.count);
}

static void part_catalog_preview_ui(lv_obj_t *root) {
    press(root,S_TOOLS);
    model_t before=dashboard_snapshot();
    unsigned children=lv_obj_get_child_count(root);
    press(root,S_PARTS);
    assert(dashboard_get_view()==VIEW_PARTS && lv_obj_get_child_count(root)==children+1);
    assert(has_label(root,tr(NULL,S_PART_CONE_REF)) && find_button(root,"1:20"));
    assert(lv_obj_get_height(find_button(root,"1:20"))>=44);
    press_text(root,"1:20");
    assert(has_label(root,"d 20,000 · D 22,000 · L 40,000 мм"));
    press_text(root,"60");
    assert(has_label(root,"d 20,000 · D 23,000 · L 60,000 мм"));
    assert(!find_button(root,tr(NULL,S_PART_END)));
    save_frame("catalog-cone");

    press(root,S_PART_SPHERES);
    press_text(root,"12,5 мм");
    assert(has_label(root,"D 12,500 мм · R 6,250 мм"));
    assert(has_label(root,tr(NULL,S_PART_SPHERE_REF)));
    save_frame("catalog-sphere");
    press(root,S_NEXT);
    assert(find_button(root,"31,5 мм") && !find_button(root,"12,5 мм"));

    press(root,S_PART_BEARINGS);
    press_text(root,"6202");
    assert(has_label(root,"d 15,000 · D 35,000 · B 11,000 мм"));
    press(root,S_PART_END);
    assert(find_button(root,tr(NULL,S_PART_SECTION)));
    save_frame("catalog-bearing");
    press(root,S_PART_SECTION);
    assert(find_button(root,tr(NULL,S_PART_END)));

    press(root,S_PART_WASHERS);
    press(root,S_NEXT);
    assert(has_label(root,"d 10,500 · D 20,000 · h 2,000 мм"));
    press(root,S_PART_END);
    save_frame("catalog-washer");
    press(root,S_THREADS_BACK);
    assert(dashboard_get_view()==VIEW_TOOLS && lv_obj_get_child_count(root)==children);
    press(root,S_PARTS);
    assert(has_label(root,"d 10,500 · D 20,000 · h 2,000 мм"));
    assert(find_button(root,tr(NULL,S_PART_SECTION)));
    press(root,S_PART_MORSE);
    press_text(root,"MT2");
    assert(has_label(root,"d 16,781 · D 17,780 · L 20,000 мм"));
    assert(has_label(root,tr(NULL,S_PART_MORSE_REF)) && !has_label(root,tr(NULL,S_PART_SMALL_D)));
    press_text(root,"30");
    assert(has_label(root,"d 16,281 · D 17,780 · L 30,000 мм"));
    save_frame("catalog-morse");
    press(root,S_PART_GROOVES);
    press_text(root,"DSH-20");
    assert(has_label(root,tr(NULL,S_PART_SHAFT_GROOVE)));
    assert(has_label(root,"d 20,000 · Dg от 18,870 до 19,000 · m от 1,300 мм"));
    save_frame("catalog-shaft-groove");
    press(root,S_NEXT);
    press_text(root,"DHO-20");
    assert(has_label(root,tr(NULL,S_PART_BORE_GROOVE)));
    assert(has_label(root,"d 20,000 · Dg от 21,000 до 21,130 · m от 1,100 мм"));
    save_frame("catalog-bore-groove");
    press(root,S_HOME);
    assert(lv_obj_get_child_count(root)==children);
    model_t after=dashboard_snapshot();
    assert(after.x_um==before.x_um && after.z_um==before.z_um && after.mode==before.mode);
    assert(after.tools.revision==before.tools.revision && after.journal.total==before.journal.total);
}

static void touch_sample(lv_indev_t *input,lv_indev_data_t *data) {
    *data=*(const lv_indev_data_t *)lv_indev_get_user_data(input);
}
static void touch_plot(lv_obj_t *root,int x,int y) {
    lv_indev_t *input=lv_indev_create();
    lv_indev_set_type(input,LV_INDEV_TYPE_POINTER);
    lv_indev_data_t sample={.point={x,y},.state=LV_INDEV_STATE_PRESSED};
    lv_indev_set_user_data(input,&sample);
    lv_indev_set_read_cb(input,touch_sample);
    lv_obj_update_layout(root);
    lv_indev_read(input);
    sample.state=LV_INDEV_STATE_RELEASED;
    lv_indev_read(input);
    dashboard_update();check_dashboard_layout(root);
    lv_indev_delete(input);
}

static void program_view_preview(lv_obj_t *root) {
    char directory[]="/tmp/tv4-program-preview.XXXXXX";
    assert(mkdtemp(directory));
    char program[96],other[96],bad[96],folder[96],alias[96],wrapped[96],profile[96];
    snprintf(program,sizeof(program),"%s/PASS_01.NGC",directory);
    snprintf(other,sizeof(other),"%s/settings.txt",directory);
    snprintf(bad,sizeof(bad),"%s/BINARY.NC",directory);
    snprintf(folder,sizeof(folder),"%s/.HIDDEN",directory);
    snprintf(alias,sizeof(alias),"%s/LINK.TAP",directory);
    snprintf(wrapped,sizeof(wrapped),"%s/WRAP.TAP",directory);
    snprintf(profile,sizeof(profile),"%s/PART.NC",directory);
    FILE *file=fopen(program,"wb");assert(file);
    fputs("(PREVIEW)\r\nN10 G21\r\n",file);
    for(unsigned i=0;i<20;i++)fprintf(file,"N%u (LINE)\n",20+i);
    assert(fclose(file)==0);
    file=fopen(other,"wb");assert(file && fclose(file)==0);
    file=fopen(bad,"wb");assert(file && fputc(0,file)==0 && fclose(file)==0);
    file=fopen(wrapped,"wb");assert(file);
    for(unsigned i=0;i<PROGRAM_ROWS*(PROGRAM_COLUMNS-1);i++)assert(fputc('W',file)=='W');
    fputs("TAIL\r\nNEXT\rEND",file);
    assert(fclose(file)==0);
    file=fopen(profile,"wb");assert(file);
    fputs("G21 G18 G90 G7\nG0 X64 Z2\nG1 Z-25 F0.15\nG1 X50 Z-30\nG0 X66\nM30\n",file);
    assert(fclose(file)==0);
    assert(mkdir(folder,0700)==0 && symlink(program,alias)==0);
    program_request rejected={.kind=PROGRAM_PREVIEW,.name="../bad.nc"};
    program_result report;
    program_read_files(directory,&rejected,&report);
    assert(report.status==PROGRAM_FILE_CHANGED);
    strcpy(rejected.name,"LINK.TAP");
    program_read_files(directory,&rejected,&report);
    assert(report.status==PROGRAM_FILE_CHANGED);
    program_fixture=directory;
    fixture_capacity=UINT64_C(15625000)*512;

    press(root,S_PROGRAM);
    assert(dashboard_get_view()==VIEW_PROGRAM && find_button(root,tr(NULL,S_PROGRAM_SCAN)));
    model_t before=dashboard_snapshot();
    press(root,S_PROGRAM_SCAN);
    assert(has_label(root,tr(NULL,S_PROGRAM_BUSY)));
    dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"microSD 8,0 ГБ    /    Папок: 0    /    Программ: 4"));
    save_frame("sd-card-8gb");
    assert(find_button(root,"PASS_01.NGC") && find_button(root,"BINARY.NC"));
    assert(!find_button(root,"settings.txt") && !find_button(root,"/ .HIDDEN") && !find_button(root,"LINK.TAP"));
    press_text(root,"PART.NC");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"G0 X64 Z2"));
    assert(has_label(root,"Только просмотр    /    62 байт    /    Со строки 1"));
    save_frame("sd-card-text");
    press(root,S_PROGRAM_PLOT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_PLOT_LEGEND)) && !has_label(root,"G0 X64 Z2"));
    assert(plot_pixels()>200);
    assert(has_label(root,"X (радиус) от 25,000 до 33,000 мм    Z от -30,000 до 2,000 мм"));
    save_frame("program-xz-plot");
    press(root,S_PROGRAM_BACK_TO_TEXT);
    assert(has_label(root,"G0 X64 Z2"));
    press(root,S_PROGRAM_PLOT);dashboard_update();
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PLOT_SOURCE)),LV_STATE_DISABLED));
    press(root,S_PLOT_NEXT);check_dashboard_layout(root);
    assert(has_label(root,"К строке 3") && has_label(root,"G1    X (радиус) 32,000    Z -25,000 мм"));
    press(root,S_PLOT_NEXT);check_dashboard_layout(root);
    assert(has_label(root,"К строке 4") && has_label(root,"G1    X (радиус) 25,000    Z -30,000 мм"));
    save_frame("sd-xz-block");
    press(root,S_PLOT_NEXT);
    assert(has_label(root,"К строке 5") && has_label(root,"G0    X (радиус) 33,000    Z -30,000 мм"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PLOT_NEXT)),LV_STATE_DISABLED));
    press(root,S_PLOT_PREVIOUS);
    press_text(root,"К строке 4");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"G1 X50 Z-30") && !has_label(root,"G0 X64 Z2"));
    save_frame("sd-xz-source");
    press(root,S_PROGRAM_TEXT_BACK);dashboard_update();
    assert(has_label(root,"G0 X64 Z2"));
    press(root,S_PROGRAM_PLOT);dashboard_update();
    press(root,S_PLOT_NEXT);
    file=fopen(profile,"wb");assert(file);
    fputs("G0 X32 Z2\nG1 Z-25\nG81 X15 Z-10 R5\n",file);
    assert(fclose(file)==0);
    press_text(root,"К строке 3");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_CHANGED)) && !has_label(root,"G1 Z-25 F0.15"));
    press(root,S_PROGRAM_SCAN);dashboard_update();check_dashboard_layout(root);
    press_text(root,"PART.NC");dashboard_update();check_dashboard_layout(root);
    press(root,S_PROGRAM_PLOT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Команда вне набора · строка 3"));
    assert(!has_label(root,"X (радиус) от 25,000 до 33,000 мм    Z от -30,000 до 2,000 мм") && plot_pixels()==0);
    assert(has_label(root,"Просмотр не поддерживает G81") && has_label(root,"G81 X15 Z-10 R5"));
    assert(!lv_obj_has_state(find_button(root,"К строке 3"),LV_STATE_DISABLED));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PLOT_NEXT)),LV_STATE_DISABLED));
    save_frame("sd-xz-issue");
    press_text(root,"К строке 3");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"G81 X15 Z-10 R5") && !has_label(root,"G0 X32 Z2"));
    save_frame("sd-xz-issue-text");
    press(root,S_PROGRAM_TEXT_BACK);dashboard_update();
    assert(has_label(root,"G0 X32 Z2"));
    press(root,S_PROGRAM_PLOT);dashboard_update();
    press(root,S_PROGRAM_BACK_TO_TEXT);
    assert(has_label(root,"G81 X15 Z-10 R5"));
    file=fopen(profile,"wb");assert(file);
    fputs("G0 X2 Z0\nG2 X40 Z0 R1\n",file);assert(!fclose(file));
    press_text(root,"PART.NC");dashboard_update();
    press(root,S_PROGRAM_PLOT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Проверьте геометрию дуги") && has_label(root,"G2 X40 Z0 R1"));
    assert(!has_label(root,"Просмотр не поддерживает G81") && plot_pixels()==0);
    save_frame("sd-xz-arc-error");
    press_text(root,"К строке 2");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"G2 X40 Z0 R1") && !has_label(root,"G0 X2 Z0"));
    file=fopen(profile,"wb");assert(file);
    fputs("G18 G0 X0 Z10\nG3 X10 Z0 K-10 F0.15\nM30\n",file);
    assert(fclose(file)==0);
    press_text(root,"PART.NC");dashboard_update();check_dashboard_layout(root);
    press(root,S_PROGRAM_PLOT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"X (радиус) от 0,000 до 10,000 мм    Z от 0,000 до 10,000 мм") && plot_pixels()>200);
    save_frame("program-xz-arc");
    press(root,S_PLOT_NEXT);check_dashboard_layout(root);
    assert(has_label(root,"К строке 2") && has_label(root,"G3    X (радиус) 10,000    Z 0,000 мм"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PLOT_NEXT)),LV_STATE_DISABLED));
    assert(has_label(root,"Начало    X (радиус) 0,000    Z 10,000 мм"));
    save_frame("sd-xz-selected-arc");
    touch_plot(root,711,238);
    assert(has_label(root,tr(NULL,S_PROGRAM_PLOT_LEGEND)));
    assert(has_label(root,tr(NULL,S_PLOT_SOURCE)));
    touch_plot(root,590,209);
    assert(has_label(root,"К строке 2"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PLOT_NEXT)),LV_STATE_DISABLED));
    press(root,S_PLOT_PREVIOUS);
    assert(has_label(root,tr(NULL,S_PLOT_SOURCE)));
    /* A closed path has coincident endpoints. Its on-screen direction must
     * change with G2/G3 even though the outline and endpoint are identical. */
    int tip[2]={0};
    for(unsigned mode=2;mode<=3;mode++) {
        file=fopen(profile,"wb");assert(file);
        assert(fprintf(file,"G18 G0 X0 Z10\nG%u X0 Z10 K-10 F0.15\nM30\n",mode)>0 && !fclose(file));
        press_text(root,"PART.NC");dashboard_update();
        press(root,S_PROGRAM_PLOT);dashboard_update();
        press(root,S_PLOT_NEXT);check_dashboard_layout(root);
        assert(has_label(root,"К строке 2") && has_label(root,"Начало    X (радиус) 0,000    Z 10,000 мм"));
        save_frame(mode==2?"sd-g2-circle":"sd-g3-circle");
        /* Leftmost part of the circle around the arrow, excluding the shaft. */
        for(int y=216;y<256;y++)for(int x=504;x<508;x++) {
            uint32_t pixel=pixels[y*800+x];
            if(((pixel>>16)&255)>200 && (pixel&255)<145)
                tip[mode-2]+=y-236;
        }
    }
    assert(tip[0]>0 && tip[1]<0);
    press(root,S_PROGRAM_BACK_TO_TEXT);
    press_text(root,"PASS_01.NGC");
    dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"(PREVIEW)") && has_label(root,"N10 G21") && has_label(root,"N27 (LINE)"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_TEXT_BACK)),LV_STATE_DISABLED));
    save_frame("program-preview");
    press(root,S_LINE_SEEK);
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_LINE_OPEN)),LV_STATE_DISABLED));
    press_text(root,"1");press_text(root,"9");press(root,S_BACKSPACE);press_text(root,"7");
    assert(has_label(root,"17"));save_frame("sd-seek");
    press(root,S_BY_BLOCK);press(root,S_CLEAR);
    press_text(root,"0");press_text(root,"0");press_text(root,"1");
    assert(has_label(root,"001"));press(root,S_CLEAR);
    press_text(root,"3");press_text(root,"4");check_dashboard_layout(root);
    save_frame("sd-block");
    press(root,S_LINE_OPEN);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"N34 (LINE)") && !has_label(root,"N33 (LINE)"));
    assert(has_label(root,"Только просмотр    /    240 байт    /    Со строки 17"));
    save_frame("sd-block-result");
    press(root,S_LINE_SEEK);press(root,S_BY_BLOCK);press_text(root,"0");press(root,S_LINE_OPEN);
    dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Кадр N0 отсутствует. Прежняя страница сохранена.") && has_label(root,"N34 (LINE)"));
    press(root,S_PROGRAM_TEXT_BACK);dashboard_update();
    assert(has_label(root,"(PREVIEW)"));
    press(root,S_LINE_SEEK);press(root,S_BY_BLOCK);press_text(root,"1");press_text(root,"7");
    press(root,S_BY_LINE);
    press(root,S_LINE_OPEN);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"N34 (LINE)") && !has_label(root,"N33 (LINE)"));
    assert(has_label(root,"Только просмотр    /    240 байт    /    Со строки 17"));
    save_frame("sd-seek-result");
    press(root,S_LINE_SEEK);press_text(root,"9");press_text(root,"9");press(root,S_LINE_OPEN);
    dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Строка 99 отсутствует. Прежняя страница сохранена.") && has_label(root,"N34 (LINE)"));
    press(root,S_LINE_SEEK);
    for(unsigned i=0;i<5;i++)press_text(root,"9");
    assert(has_label(root,tr(NULL,S_LINE_MAX)));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_LINE_OPEN)),LV_STATE_DISABLED));
    press(root,S_CLEAR);
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_LINE_OPEN)),LV_STATE_DISABLED));
    press(root,S_CANCEL);
    assert(has_label(root,"N34 (LINE)"));
    press(root,S_PROGRAM_TEXT_BACK);dashboard_update();
    assert(has_label(root,"(PREVIEW)"));
    press(root,S_PROGRAM_TEXT_NEXT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Только просмотр    /    240 байт    /    Со строки 11"));
    assert(has_label(root,"11") && has_label(root,"N28 (LINE)") && !has_label(root,"(PREVIEW)"));
    press(root,S_PROGRAM_TEXT_NEXT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"22") && has_label(root,"N39 (LINE)"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_TEXT_NEXT)),LV_STATE_DISABLED));
    press(root,S_PROGRAM_TEXT_BACK);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"N28 (LINE)"));
    press(root,S_PROGRAM_TEXT_FIRST);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"(PREVIEW)"));

    file=fopen(program,"ab");assert(file && fputs("N40\n",file)>=0 && fclose(file)==0);
    press(root,S_PROGRAM_TEXT_NEXT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_CHANGED)) && !has_label(root,"(PREVIEW)"));
    press(root,S_PROGRAM_SCAN);dashboard_update();check_dashboard_layout(root);
    press_text(root,"WRAP.TAP");dashboard_update();check_dashboard_layout(root);
    char continued[PROGRAM_COLUMNS];
    memset(continued,'W',sizeof(continued)-1);continued[sizeof(continued)-1]='\0';
    assert(has_label(root,continued) && !has_label(root,"TAIL"));
    assert(has_label(root,"Просмотр  94%") && has_label(root,"..."));
    press(root,S_LINE_SEEK);press_text(root,"1");press(root,S_LINE_OPEN);dashboard_update();
    check_dashboard_layout(root);
    save_frame("sd-wrapped-selected");
    touch_plot(root,475,254);
    assert(find_button(root,tr(NULL,S_PROGRAM_PLOT)));
    touch_plot(root,479,254);
    assert(find_button(root,"X/Z · 1"));
    press(root,S_PROGRAM_TEXT_NEXT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"TAIL") && has_label(root,"NEXT") && has_label(root,"END"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_TEXT_NEXT)),LV_STATE_DISABLED));
    assert(has_label(root,"... 1") && has_label(root,tr(NULL,S_PAGE_END)));
    save_frame("program-preview-page-two");
    press(root,S_PROGRAM_TEXT_BACK);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Просмотр  94%") && !has_label(root,"... 1"));
    press(root,S_PROGRAM_TEXT_NEXT);dashboard_update();
    assert(has_label(root,"... 1"));
    press(root,S_LINE_SEEK);press_text(root,"2");press(root,S_LINE_OPEN);dashboard_update();
    assert(has_label(root,"NEXT") && !has_label(root,"TAIL") && !has_label(root,"... 1"));
    press(root,S_LINE_SEEK);press_text(root,"3");press(root,S_LINE_OPEN);dashboard_update();
    assert(has_label(root,"END") && !has_label(root,"NEXT"));
    press(root,S_LINE_SEEK);press_text(root,"4");press(root,S_LINE_OPEN);dashboard_update();
    assert(has_label(root,"Строка 4 отсутствует. Прежняя страница сохранена.") && has_label(root,"END"));
    press_text(root,"BINARY.NC");
    dashboard_update();check_dashboard_layout(root);
    assert(!has_label(root,tr(NULL,S_PAGE_END)));
    assert(has_label(root,tr(NULL,S_PROGRAM_TEXT_INVALID)));
    assert(unlink(program)==0);
    press_text(root,"PASS_01.NGC");
    dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_CHANGED)) && !find_button(root,"PASS_01.NGC"));
    file=fopen(program,"wb");assert(file && !fclose(file));
    press(root,S_PROGRAM_SCAN);dashboard_update();
    press_text(root,"PASS_01.NGC");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PAGE_EMPTY)) && !has_label(root,tr(NULL,S_PAGE_END)));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_TEXT_NEXT)),LV_STATE_DISABLED));
    assert(has_label(root,tr(NULL,S_ZERO_BYTES)));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_PLOT)),LV_STATE_DISABLED));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_LINE_SEEK)),LV_STATE_DISABLED));
    save_frame("sd-empty-program");
    assert(unlink(program)==0);
    assert(unlink(other)==0 && unlink(alias)==0 && unlink(bad)==0 && unlink(wrapped)==0 &&
           unlink(profile)==0 && rmdir(folder)==0);
    press(root,S_PROGRAM_SCAN);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"microSD 8,0 ГБ    /    Нет программ .nc, .ngc, .tap, .gcode или папок"));
    save_frame("sd-card-empty");
    /* Replay the exact file distributed for the 8 GB card. */
    char demo[96];
    snprintf(demo,sizeof(demo),"%s/TV4TEST.NC",directory);
    FILE *source=fopen(TV4_SD_EXAMPLE,"rb");assert(source);
    file=fopen(demo,"wb");assert(file);
    int c;
    while((c=fgetc(source))!=EOF)assert(fputc(c,file)==c);
    assert(!ferror(source) && !fclose(source) && !fclose(file));
    press(root,S_PROGRAM_SCAN);dashboard_update();
    press_text(root,"TV4TEST.NC");dashboard_update();
    assert(has_label(root,"(TV4 - PREVIEW ONLY)"));
    touch_plot(root,482,237);
    assert(find_button(root,"X/Z · 5"));
    save_frame("sd-touch-source");
    press_text(root,"X/Z · 5");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"К строке 5") && has_label(root,"G1    X (радиус) 25,000    Z -30,000 мм"));
    press(root,S_PROGRAM_BACK_TO_TEXT);
    touch_plot(root,431,237);
    assert(find_button(root,tr(NULL,S_PROGRAM_PLOT)));
    touch_plot(root,491,164);
    assert(find_button(root,"X/Z · 1"));
    press_text(root,"X/Z · 1");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Строка 1 без участка X/Z · общий вид") && has_label(root,tr(NULL,S_PLOT_SOURCE)));
    save_frame("sd-touch-comment");
    press(root,S_PROGRAM_BACK_TO_TEXT);
    touch_plot(root,482,164);
    press(root,S_PROGRAM_PLOT);dashboard_update();
    press(root,S_PLOT_NEXT);
    assert(has_label(root,"К строке 4"));
    press(root,S_PLOT_NEXT);
    assert(has_label(root,"К строке 5"));
    touch_plot(root,617,201);
    assert(has_label(root,"К строке 4"));
    touch_plot(root,646,276);
    assert(has_label(root,tr(NULL,S_PLOT_SOURCE)));
    touch_plot(root,422,234);
    assert(has_label(root,"К строке 5"));
    assert(has_label(root,"Начало    X (радиус) 32,000    Z -25,000 мм"));
    save_frame("tv4test-selected");
    press_text(root,"К строке 5");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"G1 X50 Z-30") && has_label(root,"(MICROSD READ OK)"));
    save_frame("tv4test-source");
    press_text(root,"X/Z · 5");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"К строке 5") && has_label(root,"G1    X (радиус) 25,000    Z -30,000 мм"));
    press(root,S_PLOT_NEXT);
    assert(has_label(root,"К строке 6"));
    assert(has_label(root,"Начало    X (радиус) 25,000    Z -30,000 мм"));
    save_frame("sd-xz-rapid");
    press_text(root,"К строке 6");dashboard_update();
    assert(has_label(root,"G0 X66") && !has_label(root,"G1 X50 Z-30"));
    press(root,S_PROGRAM_TEXT_BACK);dashboard_update();
    assert(has_label(root,"G1 X50 Z-30"));
    touch_plot(root,484,324);
    assert(find_button(root,tr(NULL,S_PROGRAM_PLOT)));
    touch_plot(root,483,181);
    assert(find_button(root,"X/Z · 6"));
    file=fopen(demo,"ab");assert(file && fputs("; changed\n",file)>=0 && !fclose(file));
    press_text(root,"X/Z · 6");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_CHANGED)) && !has_label(root,"G1 X50 Z-30"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_PLOT)),LV_STATE_DISABLED));
    assert(unlink(demo)==0);

    /* Seek the final byte of the allowed scan, then stop before a later row.
     * The worker must derive the cursor itself and reject a stale file. */
    file=fopen(demo,"wb");assert(file);
    for(unsigned i=0;i<GCODE_PLOT_BYTES-2u;i++)assert(fputc('A',file)=='A');
    assert(fputs("\nZ\nTAIL\n",file)>=0 && fclose(file)==0);
    program_request locate={.kind=PROGRAM_PREVIEW,.name="TV4TEST.NC"};
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_OK);
    locate.stamp=report.preview.stamp;
    locate.kind=PROGRAM_FIND_LINE;
    locate.cursor=(program_cursor){.offset=UINT32_MAX,.line=2};
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_OK && report.preview.first.offset==GCODE_PLOT_BYTES-1);
    assert(!strcmp(report.preview.rows[0],"Z"));
    locate.cursor.line=3;
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_SEARCH_LIMIT);
    file=fopen(demo,"wb");assert(file);
    for(unsigned i=0;i<GCODE_PLOT_BYTES-4u;i++)assert(fputc('A',file)=='A');
    assert(fputs("\nN123\n",file)>=0 && !fclose(file));
    locate=(program_request){.kind=PROGRAM_PREVIEW,.name="TV4TEST.NC"};
    program_read_files(directory,&locate,&report);assert(report.status==PROGRAM_OK);
    locate.stamp=report.preview.stamp;
    locate.kind=PROGRAM_FIND_BLOCK;
    locate.cursor.line=12;
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_SEARCH_LIMIT);
    file=fopen(demo,"wb");assert(file && fputs("N200\r\n\r\nM30\n",file)>=0 && !fclose(file));
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_FILE_CHANGED);
    locate.kind=PROGRAM_PREVIEW;
    locate.cursor=(program_cursor){0};
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_OK);
    locate.stamp=report.preview.stamp;
    locate.kind=PROGRAM_FIND_LINE;
    locate.cursor.line=2;
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_OK && !report.preview.rows[0][0] && !strcmp(report.preview.rows[1],"M30"));
    locate.cursor.line=4;
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_LINE_MISSING);
    assert(unlink(demo)==0);
    file=fopen(demo,"wb");assert(file);
    assert(fputs("\xef\xbb\xbfN0G21\r\n;N12\r(N12)\nG1 N12\r\nN12.1\nN120\n"
                 "N99999999999999999999912\n \tn0012G0 X14\nN12 (REPEAT)\rN999999",file)>=0);
    assert(!fclose(file));
    locate=(program_request){.kind=PROGRAM_PREVIEW,.name="TV4TEST.NC"};
    program_read_files(directory,&locate,&report);assert(report.status==PROGRAM_OK);
    locate.kind=PROGRAM_FIND_BLOCK;
    locate.stamp=report.preview.stamp;
    locate.cursor=(program_cursor){.line=12,.offset=UINT32_MAX};
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_OK && report.preview.first.line==8);
    assert(strstr(report.preview.rows[0],"n0012G0 X14"));
    locate.cursor.line=0;
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_OK && report.preview.first.line==1 && report.preview.first.offset==0);
    locate.cursor.line=999999;
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_OK && report.preview.first.line==10);
    locate.cursor.line=1;
    program_read_files(directory,&locate,&report);
    assert(report.status==PROGRAM_LINE_MISSING);
    assert(unlink(demo)==0);
    file=fopen(demo,"wb");assert(file);
    fputs("\xef\xbb\xbf" "(Проходной резец)\r\nG0 X40 Z2\r\n",file);
    fputs("G1 Z-10 ; подача\n(Ёж и ёлка)\n(Ø 40 · 25°)\n",file);
    for(unsigned i=0;i<20;i++)fputs("Ж",file);
    fputs("\nG1 X20 (фаска)\n",file);
    assert(fclose(file)==0);
    press(root,S_PROGRAM_SCAN);dashboard_update();press_text(root,"TV4TEST.NC");dashboard_update();
    assert(has_label(root,"(Проходной резец)") && has_label(root,"G1 Z-10 ; подача"));
    assert(has_label(root,"(Ёж и ёлка)") && has_label(root,"(? 40 · 25°)"));
    assert(has_label(root,"Ж") && has_label(root,"G1 X20 (фаска)"));
    check_dashboard_layout(root);save_frame("sd-utf8");
    press(root,S_LINE_SEEK);press_text(root,"7");press(root,S_LINE_OPEN);dashboard_update();
    assert(has_label(root,"G1 X20 (фаска)") && !has_label(root,"(Ёж и ёлка)"));
    file=fopen(demo,"wb");assert(file);
    fputs("\xd0" "G1 Z0\n\xf0\x9f\x93\x8e X5\n",file);
    assert(!fclose(file));
    press_text(root,"TV4TEST.NC");dashboard_update();
    assert(has_label(root,"?G1 Z0") && has_label(root,"? X5"));
    file=fopen(demo,"wb");assert(file);
    for(unsigned i=0;i<PROGRAM_ROWS;i++) {
        for(unsigned j=0;j<19;j++)assert(fputs("Щ",file)>=0);
    }
    assert(fputs("ЁЖ\r\nG0 X4 Z5",file)>=0 && !fclose(file));
    press_text(root,"TV4TEST.NC");dashboard_update();
    assert(!has_label(root,"ЁЖ"));
    press(root,S_PROGRAM_TEXT_NEXT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"ЁЖ") && has_label(root,"G0 X4 Z5"));
    press(root,S_PROGRAM_TEXT_BACK);dashboard_update();
    assert(!has_label(root,"ЁЖ"));
    assert(unlink(demo)==0);
    fixture_capacity=0;
    char extra[PROGRAM_LIST_CAPACITY+1][96];
    for(unsigned i=PROGRAM_LIST_CAPACITY+1;i-- > 0;) {
        snprintf(extra[i],sizeof(extra[i]),"%s/FILE_%u.NC",directory,i);
        file=fopen(extra[i],"wb");assert(file && fclose(file)==0);
    }
    press(root,S_PROGRAM_SCAN);dashboard_update();check_dashboard_layout(root);
    assert(find_button(root,"FILE_0.NC") && find_button(root,"FILE_3.NC") && !find_button(root,"FILE_4.NC"));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_FILES_BACK)),LV_STATE_DISABLED));
    press(root,S_PROGRAM_FILES_NEXT);dashboard_update();check_dashboard_layout(root);
    assert(find_button(root,"FILE_4.NC") && !find_button(root,"FILE_0.NC"));
    assert(has_label(root,"5 из 5"));
    save_frame("sd-list-final");
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_FILES_NEXT)),LV_STATE_DISABLED));
    press(root,S_PROGRAM_FILES_BACK);dashboard_update();check_dashboard_layout(root);
    assert(find_button(root,"FILE_0.NC") && find_button(root,"FILE_3.NC"));
    assert(has_label(root,"1-4 / 5"));
    char jobs[96],axle[128],part[160],folder_alias[128];
    snprintf(jobs,sizeof(jobs),"%s/Проекты",directory);
    snprintf(axle,sizeof(axle),"%s/Валы",jobs);
    snprintf(part,sizeof(part),"%s/Деталь_М10.GCODE",axle);
    snprintf(folder_alias,sizeof(folder_alias),"%s/SHORTCUT",jobs);
    assert(mkdir(jobs,0700)==0 && mkdir(axle,0700)==0 && symlink(axle,folder_alias)==0);
    file=fopen(part,"wb");assert(file);
    assert(fputs("G0 X32 Z2\nG1 Z-40\nM30\n",file)>=0 && fclose(file)==0);
    const char *invalid_paths[]={"../Проекты","/Проекты","Проекты//Валы","Проекты/./Валы","Проекты/",
                                 "Проекты/Валы/../../Проекты","Проекты/SHORTCUT",
                                 "\xc0\xae/Проекты","Проекты/\xd0"};
    rejected=(program_request){.kind=PROGRAM_LIST};
    for(unsigned i=0;i<sizeof(invalid_paths)/sizeof(*invalid_paths);i++) {
        strcpy(rejected.directory,invalid_paths[i]);
        program_read_files(directory,&rejected,&report);
        assert(report.status==PROGRAM_FILE_CHANGED);
    }
    program_request page={.kind=PROGRAM_LIST,.name="Проекты",.anchor_directory=true};
    program_read_files(directory,&page,&report);
    assert(report.list.folders==1 && report.list.programs==5);
    assert(report.status==PROGRAM_OK && report.list.previous && report.list.next &&
           !report.list.items[0].directory && !strcmp(report.list.items[0].name,"FILE_0.NC"));

    press(root,S_PROGRAM_SCAN);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_CARD_ROOT)));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_PROGRAM_PARENT)),LV_STATE_DISABLED));
    assert(find_button(root,"/ Проекты") && find_button(root,"FILE_2.NC") && !find_button(root,"FILE_3.NC"));
    press(root,S_PROGRAM_FILES_NEXT);dashboard_update();
    assert(find_button(root,"FILE_3.NC") && find_button(root,"FILE_4.NC") && !find_button(root,"/ Проекты"));
    assert(has_label(root,"5-6 / 6"));
    press(root,S_PROGRAM_FILES_BACK);dashboard_update();
    assert(find_button(root,"/ Проекты") && find_button(root,"FILE_2.NC"));

    /* This folder matches the name but a nonmatching parent must not be scanned recursively. */
    press(root,S_FILE_SEARCH);
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_FILE_SEARCH_APPLY)),LV_STATE_DISABLED));
    file_key(root,"F");file_key(root,"I");file_key(root,"L");file_key(root,"E");
    file_key(root,"_");file_key(root,"1");press(root,S_BACKSPACE);
    assert(has_label(root,"FILE_"));save_frame("sd-search-keyboard");
    press(root,S_FILE_SEARCH_APPLY);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Фильтр · FILE_") && !find_button(root,"/ Проекты") && find_button(root,"FILE_3.NC"));
    assert(has_label(root,tr(NULL,S_PROGRAM_FILES)));
    press(root,S_PROGRAM_FILES_NEXT);dashboard_update();
    assert(has_label(root,"Фильтр · FILE_") && find_button(root,"FILE_4.NC") && !find_button(root,"FILE_3.NC"));
    assert(has_label(root,"5 из 5"));
    save_frame("sd-list-filter-page");
    press(root,S_PROGRAM_FILES_BACK);dashboard_update();check_dashboard_layout(root);
    assert(find_button(root,"FILE_0.NC") && find_button(root,"FILE_3.NC"));
    press(root,S_FILE_SEARCH);press(root,S_CLEAR);file_key(root,"X");press(root,S_CANCEL);
    assert(has_label(root,"Фильтр · FILE_"));
    unsigned browser_objects=lv_obj_get_child_count(root);
    press(root,S_FILE_SEARCH);press(root,S_CLEAR);file_key(root,"Y");
    press(root,S_HOME);
    assert(dashboard_get_view()==VIEW_HOME && lv_obj_get_child_count(root)==browser_objects);
    press(root,S_PROGRAM);
    assert(has_label(root,"Фильтр · FILE_") && find_button(root,"FILE_3.NC"));
    assert(!has_label(root,tr(NULL,S_FILE_SEARCH_TITLE)));
    press(root,S_FILE_SEARCH);press(root,S_CLEAR);file_key(root,"Z");file_key(root,"Z");
    press(root,S_FILE_SEARCH_APPLY);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_FILE_SEARCH_EMPTY)) && !find_button(root,"FILE_0.NC"));
    save_frame("sd-search-zero");
    press(root,S_FILE_SEARCH_ALL);dashboard_update();
    assert(find_button(root,"/ Проекты") && find_button(root,"FILE_0.NC"));
    press(root,S_FILE_SEARCH);press(root,S_SEARCH_RU);
    for(unsigned i=0;i<13;i++)file_key(root,"Ё");
    assert(has_label(root,"Имя или расширение · 12/12"));
    press(root,S_BACKSPACE);
    assert(has_label(root,"Имя или расширение · 11/12"));
    file_key(root,"Ё");
    assert(has_label(root,"ЁЁЁЁЁЁЁЁЁЁЁЁ") && !has_label(root,"ЁЁЁЁЁЁЁЁЁЁЁЁЁ"));
    press(root,S_CLEAR);
    file_key(root,"П");file_key(root,"Р");file_key(root,"О");
    press(root,S_FILE_SEARCH_APPLY);dashboard_update();
    assert(find_button(root,"/ Проекты") && !find_button(root,"FILE_0.NC"));
    press_text(root,"/ Проекты");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"/Проекты") && find_button(root,"/ Валы") && !find_button(root,"/ SHORTCUT"));
    press_text(root,"/ Валы");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"/Проекты/Валы") && find_button(root,"Деталь_М10.GCODE"));
    press(root,S_FILE_SEARCH);
    file_key(root,"Д");file_key(root,"Е");file_key(root,"Ё");press(root,S_BACKSPACE);
    file_key(root,"Т");file_key(root,"А");file_key(root,"Л");file_key(root,"Ь");
    file_key(root,"_");file_key(root,"М");file_key(root,"1");file_key(root,"0");
    assert(has_label(root,"ДЕТАЛЬ_М10"));
    save_frame("sd-search-ru");
    press(root,S_FILE_SEARCH_APPLY);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"Фильтр · ДЕТАЛЬ_М10") && find_button(root,"Деталь_М10.GCODE"));
    save_frame("sd-search-results");
    press_text(root,"Деталь_М10.GCODE");dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"G1 Z-40"));
    save_frame("program-folders");
    press(root,S_PROGRAM_PLOT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"X (радиус) от 32,000 до 32,000 мм    Z от -40,000 до 2,000 мм") && plot_pixels()>100);
    assert(unlink(part)==0 && unlink(folder_alias)==0 && rmdir(axle)==0);
    press(root,S_FILE_SEARCH_ALL);dashboard_update();
    assert(has_label(root,tr(NULL,S_PROGRAM_CHANGED)));
    press(root,S_PROGRAM_PARENT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"/Проекты") && has_label(root,tr(NULL,S_PROGRAM_NONE)));
    press(root,S_PROGRAM_PARENT);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_CARD_ROOT)) && !has_label(root,"G1 Z-40"));
    assert(rmdir(jobs)==0);
    const char *russian_names[]={"вал.gcode","Ель.NGC","ёлка.TAP","Журнал.NC"};
    char russian_paths[4][160];
    for(unsigned i=4;i-- > 0;) {
        snprintf(russian_paths[i],sizeof(russian_paths[i]),"%s/%s",directory,russian_names[i]);
        file=fopen(russian_paths[i],"wb");assert(file && fclose(file)==0);
    }
    page=(program_request){.kind=PROGRAM_LIST,.name="FILE_4.NC"};
    program_read_files(directory,&page,&report);
    assert(report.status==PROGRAM_OK && report.list.count==4 && report.list.previous);
    assert(report.list.skipped==5);
    program_result hits;
    page=(program_request){.kind=PROGRAM_LIST,.name="ёлка.TAP",.before=true};
    program_read_files(directory,&page,&hits);
    assert(hits.status==PROGRAM_OK && hits.list.count==4 && hits.list.skipped==3);
    assert(hits.list.previous && hits.list.next);
    program_request filter={.kind=PROGRAM_LIST,.filter="ЁЛК"};
    program_read_files(directory,&filter,&hits);
    assert(hits.status==PROGRAM_OK && hits.list.count==1 && !strcmp(hits.list.items[0].name,"ёлка.TAP"));
    strcpy(filter.filter,"елк");program_read_files(directory,&filter,&hits);
    assert(hits.status==PROGRAM_OK && !hits.list.count);
    strcpy(filter.filter,".gCoDe");program_read_files(directory,&filter,&hits);
    assert(hits.status==PROGRAM_OK && hits.list.count==1 && !strcmp(hits.list.items[0].name,"вал.gcode"));
    strcpy(filter.filter,"../");program_read_files(directory,&filter,&hits);
    assert(hits.status==PROGRAM_FILE_CHANGED);
    memset(filter.filter,'A',sizeof(filter.filter));program_read_files(directory,&filter,&hits);
    assert(hits.status==PROGRAM_FILE_CHANGED);
    strcpy(filter.filter,"\xd0");program_read_files(directory,&filter,&hits);
    assert(hits.status==PROGRAM_FILE_CHANGED);
    strcpy(filter.filter,"0123456789012");program_read_files(directory,&filter,&hits);
    assert(hits.status==PROGRAM_FILE_CHANGED);
    for(unsigned i=0;i<4;i++) {
        assert(!strcmp(report.list.items[i].name,russian_names[i]));
        assert(unlink(russian_paths[i])==0);
    }
    for(unsigned i=0;i<=PROGRAM_LIST_CAPACITY;i++)assert(unlink(extra[i])==0);
    char variants[2][160];
    for(unsigned i=0;i<2;i++) {
        snprintf(variants[i],sizeof(variants[i]),"%s/Деталь_латунная_версия_%u.GCODE",directory,i);
        file=fopen(variants[i],"wb");assert(file);
        assert(fprintf(file,"(VERSION %u)\n",i)>0 && fclose(file)==0);
    }
    press(root,S_PROGRAM_SCAN);dashboard_update();check_dashboard_layout(root);
    save_frame("sd-long-names");
    for(unsigned i=0;i<2;i++) {
        char caption[80],content[32];
        snprintf(caption,sizeof(caption),"Деталь_лату...я_версия_%u.GCODE",i);
        snprintf(content,sizeof(content),"(VERSION %u)",i);
        press_text(root,caption);dashboard_update();check_dashboard_layout(root);
        assert(has_label(root,content));
    }
    save_frame("sd-long-open");
    for(unsigned i=0;i<2;i++)assert(unlink(variants[i])==0);
    for(unsigned i=0;i<257;i++) {
        char ignored[96];snprintf(ignored,sizeof(ignored),"%s/%03u.txt",directory,i);
        file=fopen(ignored,"wb");assert(file && fclose(file)==0);
    }
    press(root,S_PROGRAM_SCAN);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_LIMIT)));
    press(root,S_FILE_SEARCH);file_key(root,"0");press(root,S_FILE_SEARCH_APPLY);
    dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_LIMIT)) && !has_label(root,tr(NULL,S_FILE_SEARCH_EMPTY)));
    press(root,S_FILE_SEARCH_ALL);dashboard_update();
    for(unsigned i=0;i<257;i++) {
        char ignored[96];snprintf(ignored,sizeof(ignored),"%s/%03u.txt",directory,i);
        assert(unlink(ignored)==0);
    }
    assert(rmdir(directory)==0);
    press(root,S_PROGRAM_SCAN);
    dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_PROGRAM_READ_ERROR)));
    model_t after=dashboard_snapshot();
    assert(after.mode==before.mode && after.x_um==before.x_um && after.z_um==before.z_um);
    press(root,S_HOME);
    program_fixture=NULL;
}
static void firmware_navigation(lv_obj_t *root,lv_obj_t *wifi_password) {
    unsigned children=lv_obj_get_child_count(root);
    model_t before=dashboard_snapshot();
    firmware_info_t info;
    const char build[]="host-preview",sdk[]="test-sdk";
    assert(firmware_info_set(&info,build,sizeof(build),sdk,sizeof(sdk),
        FIRMWARE_INFO_SIMULATOR,FIRMWARE_PROFILE_REV12));
    dashboard_set_firmware_info(&info);info.build[0]='X';
    press(root,S_SETTINGS);assert(dashboard_get_view()==VIEW_SETTINGS);
    assert(find_button(root,tr(NULL,S_SETTINGS_WIFI)) && find_button(root,tr(NULL,S_FW_TITLE)));
    save_frame("settings");
    press(root,S_FW_TITLE);assert(dashboard_get_view()==VIEW_FIRMWARE);
    assert(has_label(root,build) && has_label(root,sdk));
    assert(has_label(root,tr(NULL,S_FW_SIMULATOR)) && has_label(root,tr(NULL,S_FW_PEER_UNKNOWN)));
    assert(has_label(root,tr(NULL,S_FW_UPDATE_OFF)));
    assert(find_button(root,tr(NULL,S_FW_BACK)));
    /* The only controls on the read-only page are navigation and the existing
     * persistent STOP; no fake check/download/install action is created. */
    save_frame("firmware-info");
    dashboard_set_firmware_info(NULL);check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_FW_UNKNOWN)) && !has_label(root,build));
    save_frame("firmware-info-unknown");
    char longest[32];memset(longest,'W',31);longest[31]=0;
    for(unsigned profile=FIRMWARE_PROFILE_HEADLESS;profile<=FIRMWARE_PROFILE_OTA;profile++) {
        assert(firmware_info_set(&info,longest,sizeof(longest),longest,sizeof(longest),
            FIRMWARE_INFO_SIMULATOR,(firmware_info_profile_t)profile));
        dashboard_set_firmware_info(&info);check_dashboard_layout(root);
        assert(has_label(root,longest));
    }
    save_frame("firmware-info-long");
    memset(info.sdk,'W',sizeof(info.sdk));dashboard_set_firmware_info(&info);
    assert(!has_label(root,longest) && has_label(root,tr(NULL,S_FW_UNKNOWN)));
    assert(firmware_info_set(&info,build,sizeof(build),sdk,sizeof(sdk),
        FIRMWARE_INFO_SIMULATOR,FIRMWARE_PROFILE_REV12));dashboard_set_firmware_info(&info);
    press(root,S_FW_BACK);assert(dashboard_get_view()==VIEW_SETTINGS);
    press(root,S_SETTINGS_WIFI);assert(dashboard_get_view()==VIEW_WIFI);
    lv_textarea_set_text(wifi_password,"sensitive-test-only");
    lv_obj_send_event(wifi_password,LV_EVENT_FOCUSED,NULL);assert(wifi_editor_is_open());
    press(root,S_SETTINGS);assert(!wifi_editor_is_open() && !*lv_textarea_get_text(wifi_password));
    press(root,S_FW_TITLE);assert(!has_label(root,"sensitive-test-only"));
    press(root,S_HOME);assert(lv_obj_get_child_count(root)==children);
    /* Warmed LVGL builtin-pool footprint must return exactly after navigation;
     * this is a host allocation regression, not ESP32 heap/latency evidence. */
    lv_mem_monitor_t memory_before,memory_after;lv_mem_monitor(&memory_before);
    for(unsigned i=0;i<64;i++) {
        press(root,S_SETTINGS);assert(lv_obj_get_child_count(root)==children+1);
        press(root,S_FW_TITLE);assert(lv_obj_get_child_count(root)==children+1);
        press(root,S_FW_BACK);assert(dashboard_get_view()==VIEW_SETTINGS);
        press(root,S_HOME);assert(lv_obj_get_child_count(root)==children);
    }
    lv_mem_monitor(&memory_after);assert(memory_after.free_size==memory_before.free_size);
    model_t after=dashboard_snapshot();
    assert(after.mode==before.mode && after.connected==before.connected);
    assert(after.x_um==before.x_um && after.z_um==before.z_um && after.rpm==before.rpm);
    press(root,S_SETTINGS);press(root,S_FW_TITLE);
    assert(dashboard_post_event(EV_TOUCH_FAULT));dashboard_update();
    assert(dashboard_snapshot().mode==FAULT && find_button(root,tr(NULL,S_STOP)));
    save_frame("firmware-info-fault");
    press(root,S_STOP);assert(dashboard_snapshot().mode==FAULT);
    press(root,S_FW_BACK);press(root,S_HOME);assert(dashboard_snapshot().mode==FAULT);
    assert(!dashboard_set_view(VIEW_COUNT));
    puts("Firmware UI PASS: local/simulator/unknown/31-byte/profile states, Wi-Fi editor cleanup, "
        "64 navigation cycles with identical host-pool free bytes, persistent STOP/fault/no motion");
}
typedef struct {unsigned total,buttons;} ota_invalidations;
static void ota_invalidated(lv_event_t *event) {
    ota_invalidations *n=lv_event_get_user_data(event);
    const lv_area_t *a=lv_event_get_param(event);n->total++;
    if(a->y2>=351)n->buttons++;
}
static void ota_progress_checks(firmware_view_t *view) {
    ota_sample.state=TV4_UPDATE_WRITING;ota_sample.total=1500*1024+500;ota_sample.received=100*1024;
    firmware_view_ota_update(view,&ota_sample);
    lv_tick_inc(1000);lv_timer_handler();lv_refr_now(lv_display_get_default());
    ota_sample.received=101*1024;firmware_view_ota_update(view,&ota_sample);
    lv_refr_now(lv_display_get_default());
    /* Warmed UI: count real LVGL invalidation events, including unchanged
     * captions. This measures host redraw behavior, not panel FPS/latency. */
    ota_invalidations n={0};lv_display_t *display=lv_display_get_default();
    lv_display_add_event_cb(display,ota_invalidated,LV_EVENT_INVALIDATE_AREA,&n);
    lv_area_t state_rect,button_rect[3];lv_obj_get_coords(view->update_state,&state_rect);
    for(unsigned i=0;i<3;i++)lv_obj_get_coords(view->action[i],&button_rect[i]);
    for(unsigned i=0;i<20;i++) {
        ota_sample.stack_watermark++;ota_sample.stack_valid=!ota_sample.stack_valid;
        firmware_view_ota_update(view,&ota_sample);
    }
    assert(n.total==0); /* nonvisual diagnostics never redraw the page */
    lv_tick_inc(199);
    ota_sample.received=299*1024;firmware_view_ota_update(view,&ota_sample);
    assert(n.total==0 && strstr(lv_label_get_text(view->update_state),"101"));
    lv_tick_inc(1);ota_sample.received=300*1024;firmware_view_ota_update(view,&ota_sample);
    assert(n.total>0 && n.buttons==0 && strstr(lv_label_get_text(view->update_state),"300"));
    lv_area_t actual;lv_obj_get_coords(view->update_state,&actual);
    assert(!memcmp(&state_rect,&actual,sizeof(actual)));
    for(unsigned i=0;i<3;i++) {lv_obj_get_coords(view->action[i],&actual);assert(!memcmp(&button_rect[i],&actual,sizeof(actual)));}
    lv_refr_now(display);n=(ota_invalidations){0};
    ota_sample.received+=500;firmware_view_ota_update(view,&ota_sample);assert(n.total==0);
    lv_tick_inc(1);ota_sample.received=ota_sample.total;firmware_view_ota_update(view,&ota_sample);
    char complete[100];lv_snprintf(complete,sizeof(complete),tr(NULL,S_OTA_WRITING),1501UL,1501UL);
    assert(n.total>0 && n.buttons==0 && !strcmp(lv_label_get_text(view->update_state),complete));
    ota_sample.state=TV4_UPDATE_RESTART;firmware_view_ota_update(view,&ota_sample);
    assert(!strcmp(lv_label_get_text(view->caption[1]),tr(NULL,S_OTA_REBOOT)) && !lv_obj_has_state(view->action[1],LV_STATE_DISABLED));
    ota_sample.state=TV4_UPDATE_ERROR;ota_sample.error=3;firmware_view_ota_update(view,&ota_sample);
    assert(!strcmp(lv_label_get_text(view->update_state),tr(NULL,S_OTA_ERROR)) && !lv_obj_has_state(view->action[0],LV_STATE_DISABLED));
    ota_sample.error=TV4_UPDATE_CANCELLED_ERROR;firmware_view_ota_update(view,&ota_sample);
    assert(!strcmp(lv_label_get_text(view->update_state),tr(NULL,S_OTA_CANCELLED)));
    assert(!lv_obj_has_state(view->action[0],LV_STATE_DISABLED) && lv_obj_has_state(view->action[1],LV_STATE_DISABLED) && lv_obj_has_state(view->action[2],LV_STATE_DISABLED));
    lv_refr_now(display);n=(ota_invalidations){0};
    firmware_view_ota_update(view,&ota_sample);assert(n.total==0);
    ota_sample.error=TV4_UPDATE_TIME_RANGE_ERROR;firmware_view_ota_update(view,&ota_sample);
    assert(!strcmp(lv_label_get_text(view->update_state),tr(NULL,S_OTA_TIME_RANGE)));
    assert(!lv_obj_has_state(view->action[0],LV_STATE_DISABLED) && lv_obj_has_state(view->action[1],LV_STATE_DISABLED) && lv_obj_has_state(view->action[2],LV_STATE_DISABLED));
    check_dashboard_layout(lv_obj_get_parent(view->panel));save_frame("ota-time-range-fixture");
    lv_refr_now(display);n=(ota_invalidations){0};
    firmware_view_ota_update(view,&ota_sample);assert(n.total==0);
    lv_tick_inc(UINT32_MAX-lv_tick_get()-100);
    ota_sample.state=TV4_UPDATE_WRITING;ota_sample.received=0;firmware_view_ota_update(view,&ota_sample);
    lv_refr_now(display);n=(ota_invalidations){0};
    lv_tick_inc(199);ota_sample.received=1024;firmware_view_ota_update(view,&ota_sample);assert(n.total==0);
    lv_tick_inc(1);firmware_view_ota_update(view,&ota_sample);assert(n.total>0 && n.buttons==0);
    assert(lv_display_remove_event_cb_with_user_data(display,ota_invalidated,&n)==1);
    puts("OTA progress PASS: real invalidations, stable geometry/captions,5Hz coalescing, immediate completion/state/error and tick wrap");
}
static void ota_preview(lv_obj_t *original) {
    /* Explicit SIMULATOR fixture, not a claim of running OTA or device health. */
    lv_obj_t *screen=lv_obj_create(NULL);lv_screen_load(screen);
    firmware_view_t view={0};firmware_view_create(&view,screen,NULL,NULL);
    firmware_info_t info;const char build[]="host-fixture-only",sdk[]="v6.1.1";
    assert(firmware_info_set(&info,build,sizeof(build),sdk,sizeof(sdk),FIRMWARE_INFO_SIMULATOR,FIRMWARE_PROFILE_OTA));
    firmware_view_update(&view,&info);ota_fixture=true;ota_posts=0;
    ota_sample=(tv4_update_snapshot){.enabled=true,.install_allowed=true,.total=3145728,.received=1048576};
    strcpy(ota_sample.version,"4294967295.4294967295.4294967295");
    for(unsigned state=TV4_UPDATE_SETUP;state<=TV4_UPDATE_BOOT_FAILED;state++) {
        ota_sample.state=(tv4_update_state)state;firmware_view_ota_update(&view,&ota_sample);
        check_dashboard_layout(screen);
        bool idle=state==TV4_UPDATE_IDLE || state==TV4_UPDATE_READY || state==TV4_UPDATE_ERROR;
        bool install=state==TV4_UPDATE_READY || state==TV4_UPDATE_RESTART;
        assert(lv_obj_has_state(view.action[0],LV_STATE_DISABLED)==!idle);
        assert(lv_obj_has_state(view.action[1],LV_STATE_DISABLED)==!install);
        if(state==TV4_UPDATE_SETUP)save_frame("ota-unconfigured");
        if(state==TV4_UPDATE_WRITING)save_frame("ota-writing-fixture");
    }
    ota_sample.state=TV4_UPDATE_READY;firmware_view_ota_update(&view,&ota_sample);
    lv_obj_send_event(view.action[1],LV_EVENT_CLICKED,NULL);firmware_view_ota_update(&view,&ota_sample);
    assert(view.confirm && !ota_posts);check_dashboard_layout(screen);save_frame("ota-confirm-fixture");
    ota_sample.install_allowed=false;firmware_view_ota_update(&view,&ota_sample);
    assert(!view.confirm && lv_obj_has_state(view.action[1],LV_STATE_DISABLED));
    assert(!strcmp(lv_label_get_text(view.caption[1]),tr(NULL,S_OTA_CHECK_ONLY)));
    lv_obj_send_event(view.action[1],LV_EVENT_CLICKED,NULL);
    lv_obj_send_event(view.action[1],LV_EVENT_CLICKED,NULL);firmware_view_ota_update(&view,&ota_sample);
    assert(!view.confirm && !ota_posts);check_dashboard_layout(screen);save_frame("ota-check-only-fixture");
    ota_sample.install_allowed=true;firmware_view_ota_update(&view,&ota_sample);
    lv_obj_send_event(view.action[1],LV_EVENT_CLICKED,NULL);firmware_view_ota_update(&view,&ota_sample);
    assert(view.confirm && !ota_posts);
    lv_obj_send_event(view.action[2],LV_EVENT_CLICKED,NULL);firmware_view_ota_update(&view,&ota_sample);
    assert(!view.confirm && !ota_posts);
    lv_obj_send_event(view.action[1],LV_EVENT_CLICKED,NULL);firmware_view_ota_update(&view,&ota_sample);
    ota_sample.sha256[0]^=1;firmware_view_ota_update(&view,&ota_sample);assert(!view.confirm);
    lv_obj_send_event(view.action[1],LV_EVENT_CLICKED,NULL);firmware_view_ota_update(&view,&ota_sample);
    lv_obj_send_event(view.action[1],LV_EVENT_CLICKED,NULL);assert(ota_posts==1 && ota_posted==TV4_UPDATE_INSTALL);
    ota_sample.state=TV4_UPDATE_WRITING;firmware_view_ota_update(&view,&ota_sample);
    lv_obj_send_event(view.action[2],LV_EVENT_CLICKED,NULL);assert(ota_posted==TV4_UPDATE_CANCEL);
    ota_sample.state=TV4_UPDATE_RESTART;ota_sample.install_allowed=false;firmware_view_ota_update(&view,&ota_sample);
    assert(!lv_obj_has_state(view.action[1],LV_STATE_DISABLED));
    lv_obj_send_event(view.action[1],LV_EVENT_CLICKED,NULL);assert(ota_posted==TV4_UPDATE_REBOOT);
    ota_progress_checks(&view);
    firmware_view_destroy(&view);assert(!view.panel && !view.confirm);ota_fixture=false;
    lv_screen_load(original);lv_obj_delete(screen);
}
#if CONFIG_TV4_CL57_BENCH
#include "cl57_link.h"
static cl57_status drive_sample;
static bool drive_connected;
static cl57_op requested_drive;
static uint16_t requested_hz;
bool tv4_cl57_snapshot(cl57_status *sample)
{
    *sample=drive_sample;
    return drive_connected;
}
void tv4_cl57_request(cl57_op op,uint16_t hz)
{
    requested_drive=op;
    requested_hz=hz;
}
static void drive_preview(lv_obj_t *root)
{
    press(root,S_SETTINGS);
    press(root,S_CL57_TITLE);
    assert(dashboard_get_view()==VIEW_CL57);
    assert(has_label(root,tr(NULL,S_CL57_LOST)));
    assert(lv_obj_has_state(find_button(root,tr(NULL,S_CL57_START)),LV_STATE_DISABLED));
    save_frame("cl57-offline");
    drive_connected=true;
    drive_sample=(cl57_status){.phase=CL57_IDLE};
    lv_tick_inc(120);
    dashboard_update();
    assert(!lv_obj_has_state(find_button(root,tr(NULL,S_CL57_ARM)),LV_STATE_DISABLED));
    save_frame("cl57-ready");
    press(root,S_CL57_FORWARD);
    assert(requested_drive==CL57_FORWARD && requested_hz==400);
    press(root,S_CL57_ARM);
    assert(requested_drive==CL57_ARM);
    drive_sample.phase=CL57_ARMED;
    lv_tick_inc(120);
    dashboard_update();
    assert(!lv_obj_has_state(find_button(root,tr(NULL,S_CL57_START)),LV_STATE_DISABLED));
    press(root,S_CL57_START);
    assert(requested_drive==CL57_START && requested_hz==400);
    press(root,S_CL57_PRESET1000);
    assert(requested_drive==CL57_KEEP && requested_hz==1000);
    drive_sample=(cl57_status){.phase=CL57_RUN,.timer=true,.hz=1000,.pulses=4294967295u};
    lv_tick_inc(120);
    dashboard_update();
    check_dashboard_layout(root);
    save_frame("cl57-running");
    if(CL57_MAX_HZ>=2000) {
        press(root,S_CL57_PRESET2000);
        assert(requested_drive==CL57_KEEP && requested_hz==2000);
        drive_sample.hz=2000;
        lv_tick_inc(120);
        dashboard_update();check_dashboard_layout(root);
        assert(has_label(root,"Задание   2000 Гц   /   60,00 об/мин"));
        if(CL57_C3) {
            press(root,S_CL57_PRESET3000);
            assert(requested_drive==CL57_KEEP && requested_hz==3000);
            drive_sample.hz=2994;
            drive_sample.pulses=12000;
            lv_tick_inc(120);
            dashboard_update();check_dashboard_layout(root);
            assert(has_label(root,"Задание   3000 Гц   /   90,00 об/мин"));
            assert(has_label(root,"STEP   2994 Гц   /   89,82 об/мин   /   Вперёд"));
            save_frame("cl57-c3-90");
        } else save_frame("cl57-c2-60");
    } else assert(!find_button(root,tr(NULL,S_CL57_PRESET2000)));
    if(!CL57_C3)assert(!find_button(root,tr(NULL,S_CL57_PRESET3000)));
    press(root,S_CL57_REVERSE);
    assert(requested_drive==CL57_REVERSE);
    press(root,S_CL57_BRAKE);
    assert(requested_drive==CL57_BRAKE);
    press(root,S_HOME);
    assert(requested_drive==CL57_STOP && dashboard_get_view()==VIEW_HOME);
    drive_connected=false;
}
#endif
static void device_readouts_preview(lv_obj_t *root) {
    dashboard_create(DASHBOARD_DEVICE);
    check_dashboard_layout(root);
    model_t initial=dashboard_snapshot();
    assert(initial.x_um==0 && initial.z_um==0 && initial.rpm==0 && initial.feed==0);
    assert(has_label(root,tr(NULL,S_LOCAL_JOG)));
    assert(has_label(root,"X · локально") && has_label(root,"Z · локально"));
    assert(has_label(root,"+000.000") && has_label(root,tr(NULL,S_TELEMETRY_UNAVAILABLE)));
    assert(!has_label(root,"36 °C") && !has_label(root,"24.1 В"));

    dashboard_set_controller_link(true);
    dashboard_set_device_time(1,UINT64_C(1798052400));
    check_dashboard_layout(root);
    assert(has_label(root,tr(NULL,S_LINK_UP)) && has_label(root,"24.12.2026"));
    assert(has_label(root,tr(NULL,S_TELEMETRY_UNAVAILABLE)));
    save_frame("device-no-telemetry");
#if CONFIG_TV4_CL57_BENCH
    drive_preview(root);
#endif

    press(root,S_X_PLUS);
    press_text(root,"+");
    assert(has_label(root,"+000.010") && has_label(root,"50"));
    press(root,S_PROGRAM);
    assert(has_label(root,"+000.010") && has_label(root,"X · локально"));
    assert(has_label(root,tr(NULL,S_TELEMETRY_UNAVAILABLE)));
    press(root,S_HOME);
    press(root,S_STOP);
    assert(dashboard_snapshot().mode==HOLD);
    assert(dashboard_post_event(EV_NEW_SIM));
    dashboard_update();
    model_t restarted=dashboard_snapshot();
    assert(restarted.mode==SIMULATION && restarted.x_um==0 && restarted.z_um==0 && restarted.rpm==0);
    assert(!has_label(root,"1250") && !has_label(root,"180"));
    check_dashboard_layout(root);
}

int main(int argc,char **argv) {
    assert(wifi_credentials_valid("bench","12345678"));
    assert(wifi_credentials_valid("open",""));
    assert(!wifi_credentials_valid("","12345678"));
    assert(!wifi_credentials_valid(NULL,"12345678"));
    assert(!wifi_credentials_valid("bench","short"));
    char long_ssid[34];memset(long_ssid,'a',33);long_ssid[33]=0;
    assert(!wifi_credentials_valid(long_ssid,"12345678"));
    char long_password[65];memset(long_password,'a',64);long_password[64]=0;
    assert(!wifi_credentials_valid("bench",long_password));
    long_password[63]=0;long_ssid[32]=0;
    assert(wifi_credentials_valid(long_ssid,long_password));
    bool device_preview=argc==2 && !strcmp(argv[1],"--device-rgb565");
    rgb565=device_preview || (argc==2 && !strcmp(argv[1],"--rgb565"));
    lv_init();
    /* Verify full RU alphabet, Ё/ё and required symbols are present in the real font. */
    lv_font_glyph_dsc_t g;
    for(unsigned c=0x410;c<=0x44f;c++) assert(lv_font_get_glyph_dsc(&tv4_ru_20,&g,c,0));
    unsigned extra[]={0x401,0x451,0xb1,0xb0,0xd7};
    for(unsigned i=0;i<sizeof(extra)/sizeof(*extra);i++) assert(lv_font_get_glyph_dsc(&tv4_ru_20,&g,extra[i],0));
    assert(lv_font_get_glyph_dsc(&tv4_ru_12,&g,0xd8,0));
    assert(lv_font_get_glyph_dsc(&tv4_ru_12,&g,0x2194,0));
    lv_display_t *d=lv_display_create(800,480);
    lv_display_set_color_format(d,rgb565?LV_COLOR_FORMAT_RGB565:LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(d,drawbuf,NULL,sizeof(drawbuf),LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(d,flush);
    if(device_preview) {
        device_readouts_preview(lv_screen_active());
        return 0;
    }
    boot_view_create();check_dashboard_layout(lv_screen_active());save_frame("boot-start");
    assert(!boot_view_finish());
    boot_view_stage(BOOT_TOUCH);check_dashboard_layout(lv_screen_active());save_frame("boot-touch");
    boot_view_fail(S_BOOT_TOUCH_FAILED,"ESP_ERR_TIMEOUT");
    boot_view_stage(BOOT_READY);assert(!boot_view_finish());
    check_dashboard_layout(lv_screen_active());save_frame("boot-error");
    assert(has_label(lv_screen_active(),tr(NULL,S_BOOT_FAILED)));
    /* A reboot creates a fresh screen; a failed startup cannot dismiss itself. */
    lv_obj_clean(lv_screen_active());boot_view_create();
    boot_view_stage(BOOT_TOUCH);boot_view_stage(BOOT_NETWORK);boot_view_stage(BOOT_INTERFACE);
    boot_view_stage(BOOT_READY);check_dashboard_layout(lv_screen_active());save_frame("boot-ready");
    /* Match app_main: create the dashboard behind the splash, then remove it. */
    dashboard_create(DASHBOARD_PREVIEW);boot_view_stage(BOOT_READY);lv_refr_now(d);
    assert(boot_view_finish());
    check_dashboard_layout(lv_screen_active());
    for(int i=0;i<10;i++) { lv_tick_inc(20); dashboard_update(); lv_timer_handler(); }
    check_dashboard_layout(lv_screen_active());
    /* Long status variants must fit the same header slot as the initial label. */
    lv_obj_t *status_label=NULL;
    for(unsigned i=0;i<lv_obj_get_child_count(lv_screen_active());i++) {
        lv_obj_t *o=lv_obj_get_child(lv_screen_active(),i);
        if(lv_obj_check_type(o,&lv_label_class) && !strcmp(lv_label_get_text(o),tr(NULL,S_DEMO))) status_label=o;
    }
    assert(status_label);
    string_id statuses[]={S_DISCONNECTED,S_PAUSE,S_FAULT,S_DEMO};
    for(unsigned i=0;i<sizeof(statuses)/sizeof(*statuses);i++) {
        lv_label_set_text(status_label,tr(NULL,statuses[i])); check_dashboard_layout(lv_screen_active());
    }
    lv_refr_now(d);
    FILE *f=fopen(rgb565?"dashboard-rgb565.ppm":"dashboard.ppm","wb"); assert(f);
    fprintf(f,"P6\n800 480\n255\n");
    for(unsigned i=0;i<800*480;i++) {
        unsigned char rgb[]={pixels[i]>>16,pixels[i]>>8,pixels[i]};
        assert(fwrite(rgb,1,3,f)==3);
    }
    fclose(f);
    lv_obj_t *root=lv_screen_active();
    press_text(root,"+"); assert(dashboard_snapshot().rpm==1300);
    press_text(root,"−"); assert(dashboard_snapshot().rpm==1250);
    const string_id controls[]={S_X_MINUS,S_X_PLUS,S_Z_MINUS,S_Z_PLUS,S_INC_1,S_INC_10,S_INC_100,
        S_INC_1000,S_J_ZERO_X,S_J_ZERO_Z,S_WORK_ZERO,S_MACHINE_TAG,S_RESET,S_STOP,S_BOOT_STEP_NETWORK};
    for(unsigned i=0;i<sizeof(controls)/sizeof(*controls);i++) {
        lv_obj_t *b=find_button(root,tr(NULL,controls[i]));
        assert(b && lv_obj_has_flag(b,LV_OBJ_FLAG_CLICKABLE));
        assert(lv_obj_get_width(b)>=44 && lv_obj_get_height(b)>=44);
    }
    const string_id sections[]={S_TOOLS,S_SETTINGS,S_DIAG,S_LOG,S_BOOT_STEP_NETWORK};
    for(unsigned i=0;i<sizeof(sections)/sizeof(*sections);i++) {
        press(root,sections[i]);
        assert(has_label(root,"+025.430") && has_label(root,"-142.850"));
        assert(has_label(root,"1250") && has_label(root,"180"));
        assert(find_button(root,tr(NULL,S_STOP)));
    }
    assert(dashboard_get_view()==VIEW_WIFI);
    press(root,S_HOME);
    unsigned first=0;
    lv_obj_t *override=find_class(root,&lv_slider_class,&first);
    assert(override);
    /* A burst of drag updates is coalesced rather than overflowing the event queue. */
    for(int i=0;i<=150;i++) {
        lv_slider_set_value(override,i,LV_ANIM_OFF);
        lv_obj_send_event(override,LV_EVENT_VALUE_CHANGED,NULL);
    }
    dashboard_update();
    assert(dashboard_snapshot().mode==SIMULATION && dashboard_snapshot().feed==270);
    check_dashboard_layout(root);save_frame("controls");
    lv_slider_set_value(override,100,LV_ANIM_OFF);
    lv_obj_send_event(override,LV_EVENT_VALUE_CHANGED,NULL);dashboard_update();
    assert(dashboard_snapshot().feed==180);
    /* The per-axis target also requires an explicit confirmation. */
    press(root,S_J_ZERO_X);
    assert(has_label(lv_layer_top(),tr(NULL,S_ZERO_WORK_X)));
    press(lv_layer_top(),S_CANCEL);
    int32_t machine_x=dashboard_snapshot().x_um,machine_z=dashboard_snapshot().z_um;
    press(root,S_WORK_ZERO);
    check_dashboard_layout(lv_layer_top());save_frame("coordinate-confirm");
    assert(!dashboard_snapshot().work_frame);press(lv_layer_top(),S_CANCEL);
    assert(!dashboard_snapshot().work_frame && !lv_obj_get_child_count(lv_layer_top()));
    press(root,S_WORK_ZERO);press(lv_layer_top(),S_ACCEPT);
    model_t datum=dashboard_snapshot();assert(datum.work_frame);
    assert(datum.x_um==machine_x && datum.z_um==machine_z && model_display_x(&datum)==0 && model_display_z(&datum)==0);
    save_frame("coordinates-work");
    /* Switch readout without moving the virtual axes or changing the datum. */
    assert(has_label(root,tr(NULL,S_WORK_FRAME)));
    press(root,S_WORK_TAG);
    assert(!dashboard_snapshot().work_frame && dashboard_snapshot().x_um==machine_x);
    press(root,S_MACHINE_TAG);assert(dashboard_snapshot().work_frame);
    press(root,S_WORK_TAG);assert(!dashboard_snapshot().work_frame);
    /* A stop while the confirmation is open closes it and keeps the datum. */
    press(root,S_WORK_ZERO);assert(lv_obj_get_child_count(lv_layer_top())==1);
    press(root,S_STOP);assert(!lv_obj_get_child_count(lv_layer_top()));
    assert(dashboard_snapshot().mode==HOLD && dashboard_snapshot().work_x_um==datum.work_x_um);
    assert(dashboard_post_event(EV_NEW_SIM));dashboard_update();
    assert(dashboard_post_event(EV_INC_1000));dashboard_update();
    for(unsigned i=0;i<974;i++) { assert(dashboard_post_event(EV_STEP));dashboard_update(); }
    press(root,S_WORK_ZERO);press(lv_layer_top(),S_ACCEPT);
    for(unsigned i=0;i<1999;i++) { assert(dashboard_post_event(EV_X_MINUS));dashboard_update(); }
    model_t wide=dashboard_snapshot();assert(model_display_x(&wide)==-1999000);
    check_dashboard_layout(root);save_frame("coordinates-range");
    assert(dashboard_post_event(EV_STOP));dashboard_update();
    assert(dashboard_post_event(EV_NEW_SIM));assert(dashboard_post_event(EV_INC_10));dashboard_update();
    wifi_snapshot_t fixture={.state=NET_ONLINE,.revision=1,.count=8,.saved_count=2};
    strcpy(fixture.active_ssid,"TEST_HOME");strcpy(fixture.ip,"192.0.2.10");
    strcpy(fixture.saved_ssids[0],"TEST_HOME");strcpy(fixture.saved_ssids[1],"TEST_OFFLINE");
    for(unsigned i=0;i<fixture.count;i++) {
        snprintf(fixture.ssids[i],33,"TEST_NETWORK_%u",i);fixture.rssi[i]=(int8_t)(-35-(int)i*5);fixture.secured[i]=true;
    }
    strcpy(fixture.ssids[0],"TEST_HOME");wifi_service_host_fixture(&fixture);
    assert(dashboard_set_view(VIEW_WIFI));dashboard_update();
    check_dashboard_layout(root);save_frame("wifi");
    press(root,S_WIFI_SCAN); /* Host backend cannot scan or connect. */
    assert(has_label(root,tr(NULL,S_WIFI_REJECTED)));
    /* Saved entries are selectable; host still refuses real network activity. */
    assert(has_label(root,"TEST_HOME\nПодключено · -35 dBm"));
    lv_obj_t *saved_row=find_button(root,"TEST_OFFLINE\nВне зоны сети");assert(saved_row);
    lv_obj_scroll_to_view(saved_row,LV_ANIM_OFF);check_dashboard_layout(root);
    save_frame("wifi-list-bottom");
    press_text(root,"TEST_OFFLINE\nВне зоны сети");
    lv_obj_t *wifi_parent=lv_obj_get_parent(lv_obj_get_parent(saved_row));unsigned skip=1;
    lv_obj_t *wifi_password=find_class(wifi_parent,&lv_textarea_class,&skip);assert(wifi_password);
    lv_textarea_set_text(wifi_password,"testonly123");lv_obj_send_event(wifi_password,LV_EVENT_FOCUSED,NULL);
    assert(wifi_editor_is_open());skip=0;
    lv_obj_t *wifi_keyboard=find_class(lv_layer_top(),&lv_keyboard_class,&skip);assert(wifi_keyboard);
    skip=0;lv_obj_t *editor_input=find_class(lv_layer_top(),&lv_textarea_class,&skip);assert(editor_input);
    assert(lv_textarea_get_password_mode(editor_input));
    lv_obj_update_layout(lv_layer_top());lv_buttonmatrix_t *matrix=(lv_buttonmatrix_t *)wifi_keyboard;
    for(unsigned i=0;i<matrix->btn_cnt;i++) {
        assert(matrix->button_areas[i].x2-matrix->button_areas[i].x1+1>=44);
        assert(matrix->button_areas[i].y2-matrix->button_areas[i].y1+1>=44);
    }
    save_frame("wifi-keyboard");
    press(lv_layer_top(),S_INPUT_SHOW);assert(!lv_textarea_get_password_mode(editor_input));
    save_frame("wifi-password-visible");
    press(lv_layer_top(),S_INPUT_HIDE);assert(lv_textarea_get_password_mode(editor_input));
    lv_textarea_set_text(editor_input,"");
    keyboard_press(wifi_keyboard,"1");keyboard_press(wifi_keyboard,"ABC");keyboard_press(wifi_keyboard,"A");
    keyboard_press(wifi_keyboard,"abc");keyboard_press(wifi_keyboard,"a");keyboard_press(wifi_keyboard,"1#");
    keyboard_press(wifi_keyboard,"@");keyboard_press(wifi_keyboard,"2");keyboard_press(wifi_keyboard,"3");
    keyboard_press(wifi_keyboard,"4");keyboard_press(wifi_keyboard,"5");
    assert(!strcmp(lv_textarea_get_text(editor_input),"1Aa@2345"));
    press(lv_layer_top(),S_CANCEL);assert(!wifi_editor_is_open());assert(!strcmp(lv_textarea_get_text(wifi_password),"testonly123"));
    lv_obj_send_event(wifi_password,LV_EVENT_FOCUSED,NULL);skip=0;
    editor_input=find_class(lv_layer_top(),&lv_textarea_class,&skip);
    lv_textarea_set_text(editor_input,"1Aa@2345");press(lv_layer_top(),S_INPUT_DONE);
    assert(!wifi_editor_is_open() && !strcmp(lv_textarea_get_text(wifi_password),"1Aa@2345"));
    press(root,S_CONNECT);assert(!strcmp(lv_textarea_get_text(wifi_password),"1Aa@2345"));
    fixture.revision++;fixture.state=NET_FAILED;fixture.error=263;fixture.ip[0]=0;
    wifi_service_host_fixture(&fixture);dashboard_update();
    char timeout_text[256];snprintf(timeout_text,sizeof(timeout_text),tr(NULL,S_WIFI_CODE),tr(NULL,S_WIFI_ERR_TIMEOUT),263);
    assert(has_label(root,timeout_text));save_frame("wifi-timeout");
    assert(dashboard_set_view(VIEW_HOME));dashboard_update();assert(!*lv_textarea_get_text(wifi_password));
    assert(!wifi_editor_is_open());
    wifi_service_host_fixture(NULL);
    lv_obj_t *step=find_button(root,tr(NULL,S_X_PLUS));
    lv_obj_t *ack=find_button(root,tr(NULL,S_RESET));
    assert(step && ack);
    lv_obj_send_event(step,LV_EVENT_CLICKED,NULL); dashboard_update();
    assert(dashboard_snapshot().x_um==25440);
    assert(dashboard_snapshot().rpm==1250);
    for(int i=0;i<20;i++) lv_obj_send_event(step,LV_EVENT_CLICKED,NULL);
    dashboard_update(); assert(dashboard_snapshot().mode==FAULT);
    assert(dashboard_snapshot().rpm==0 && dashboard_snapshot().feed==0);
    check_dashboard_layout(root);
    lv_obj_send_event(ack,LV_EVENT_CLICKED,NULL); dashboard_update();
    assert(dashboard_snapshot().mode==HOLD);
    check_dashboard_layout(root);
    int32_t x=dashboard_snapshot().x_um;
    lv_obj_send_event(step,LV_EVENT_CLICKED,NULL); dashboard_update();
    assert(dashboard_snapshot().x_um==x);
    assert(dashboard_post_event(EV_EMERGENCY)); dashboard_update();
    assert(dashboard_snapshot().mode==FAULT);
    assert(dashboard_post_event(EV_ACK)); dashboard_update();
    assert(dashboard_snapshot().mode==HOLD);
    assert(!dashboard_post_event((event_t)255)); dashboard_update();
    assert(dashboard_snapshot().mode==FAULT);
    press(root,S_DIAG); assert(dashboard_get_view()==VIEW_DIAGNOSTICS);
    press(root,S_TEST_TOUCH); assert(dashboard_snapshot().fault==F_TOUCH);
    press(root,S_NEW_SIM); assert(dashboard_snapshot().mode==FAULT);
    save_frame("diagnostics");
    press(root,S_RESOURCES);
    diag_record_t *metrics=&dashboard_diagnostics()->record;
    metrics->resources_valid=true;metrics->internal_free=220000;metrics->internal_min=180000;
    metrics->internal_largest=160000;metrics->psram_total=8388608;metrics->psram_free=6200000;
    metrics->psram_min=5900000;metrics->owner_stack=2048;metrics->touch_stack=1900;metrics->wifi_stack=3000;
    lv_tick_inc(1000);dashboard_update();check_dashboard_layout(root);save_frame("diagnostics-resources");
    press(root,S_DIAG_CAN);
    assert(has_label(root,"TWAI · профиль выключен") && !find_button(root,tr(NULL,S_TEST_CONNECT)));
    assert(lv_obj_has_flag(find_button(root,tr(NULL,S_DIAG_CAN)),LV_OBJ_FLAG_CLICKABLE));
    metrics->can=(diag_can_snapshot){.state=DIAG_CAN_RUNNING,.heartbeat_frames=1702,
        .invalid_frames=4,.bus_errors=17,.rx_errors=23,.rx_missed=UINT32_MAX,.rx_overruns=8};
    dashboard_set_controller_link(true);
    lv_tick_inc(1000);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"TWAI · работает") && has_label(root,"Heartbeat · подключён"));
    assert(has_label(root,"1702") && has_label(root,"4294967295") && has_label(root,"23"));
    save_frame("diagnostics-can");

    dashboard_set_controller_link(false);
    lv_tick_inc(1000);dashboard_update();
    assert(has_label(root,"Heartbeat · нет связи") && has_label(root,"TWAI · работает"));
    metrics->can.state=DIAG_CAN_BUS_OFF;
    lv_tick_inc(1000);dashboard_update();check_dashboard_layout(root);
    assert(has_label(root,"TWAI · bus-off"));
    metrics->can.state=DIAG_CAN_UNAVAILABLE;
    lv_tick_inc(1000);dashboard_update();
    assert(has_label(root,"TWAI · данные недоступны") && !has_label(root,"1702"));
    press(root,S_DIAG_CAN);
    assert(!has_label(root,"TWAI · данные недоступны") && find_button(root,tr(NULL,S_TEST_CONNECT)));
    press(root,S_ACK); assert(dashboard_snapshot().mode==HOLD);
    press(root,S_NEW_SIM); assert(dashboard_snapshot().mode==SIMULATION);
    press(root,S_TEST_CONNECT); assert(dashboard_snapshot().connected);
    lv_tick_inc(500);dashboard_update();check_dashboard_layout(root);
    assert(dashboard_snapshot().mode==DISCONNECTED);
    press(root,S_ACK);press(root,S_NEW_SIM);
    press(root,S_TEST_DISPLAY);assert(dashboard_snapshot().fault==F_DISPLAY);
    press(root,S_ACK);press(root,S_NEW_SIM);
    for(unsigned i=0;i<70;i++) { assert(dashboard_post_event(EV_INC_10));dashboard_update(); }
    event_t sample_events[]={EV_EMERGENCY,EV_ACK,EV_NEW_SIM,EV_STOP,EV_ACK,EV_NEW_SIM,EV_INC_100,EV_INC_10};
    for(unsigned i=0;i<sizeof(sample_events)/sizeof(*sample_events);i++) {
        lv_tick_inc(50);assert(dashboard_post_event(sample_events[i]));dashboard_update();
    }
    check_dashboard_layout(root);
    press(root,S_LOG); assert(dashboard_get_view()==VIEW_LOG);
    save_frame("journal");
    for(int i=0;i<10;i++)press(root,S_NEXT); /* Clamps to oldest retained page. */
    for(int i=0;i<10;i++)press(root,S_PREVIOUS);
    journal_preview(root);
    assert(!dashboard_set_view((dashboard_view_t)99));
    press(root,S_HOME); assert(dashboard_get_view()==VIEW_HOME);
    press(root,S_X_PLUS); assert(dashboard_snapshot().x_um==25440);
    int32_t tool_test_x=dashboard_snapshot().x_um,tool_test_z=dashboard_snapshot().z_um;
    press(root,S_TOOLS);assert(dashboard_get_view()==VIEW_TOOLS);
    char second_tool[80];snprintf(second_tool,sizeof(second_tool),tr(NULL,S_FMT_TOOL_ROW),2,tr(NULL,S_TOOL_SHORT_2));
    press(root,S_TOOL_DEC_XZ);assert(find_button(root,"-0,100"));press(root,S_TOOL_INC_XZ);
    press_text(root,"0,000");press_text(root,"9");press(root,S_CANCEL);
    assert(find_button(root,"0,000"));
    press_text(root,"0,000");press_text(root,"1");press_text(root,",");press_text(root,"2");press_text(root,"5");press_text(root,"0");press(root,S_ACCEPT);
    assert(dashboard_snapshot().tools.geometry[0].x_um==0); /* Draft only. */
    press_text(root,second_tool);assert(find_button(root,"1,250")); /* Dirty row cannot be discarded. */
    press(root,S_ACTIVATE);assert(dashboard_snapshot().tool==1);
    press(root,S_CANCEL); /* Discard draft. */
    press_text(root,"0,000");press_text(root,"±");press_text(root,"1");press_text(root,",");press_text(root,"2");press_text(root,"5");press_text(root,"0");press(root,S_ACCEPT);press(root,S_SAVE);
    assert(dashboard_snapshot().tools.geometry[0].x_um==-1250);
    press_text(root,second_tool);
    press_text(root,"0,400");press_text(root,"1");press_text(root,",");press_text(root,"2");press_text(root,",");press_text(root,"3");press(root,S_ACCEPT);
    assert(find_button(root,tr(NULL,S_ACCEPT))); /* Invalid number keeps keypad open. */
    press(root,S_CLEAR);press_text(root,"0");press_text(root,",");press_text(root,"8");press_text(root,"0");press_text(root,"0");
    save_frame("tools-keypad");press(root,S_ACCEPT);
    assert(dashboard_post_event(EV_TOUCH_FAULT));dashboard_update();press(root,S_SAVE);
    assert(dashboard_snapshot().tools.geometry[1].radius_um==400);
    assert(dashboard_post_event(EV_ACK));dashboard_update();press(root,S_SAVE);press(root,S_ACTIVATE);
    assert(dashboard_snapshot().tool==2 && dashboard_snapshot().tools.geometry[1].radius_um==800);
    assert(dashboard_snapshot().x_um==tool_test_x && dashboard_snapshot().z_um==tool_test_z);
    save_frame("tools");press(root,S_HOME);check_dashboard_layout(root);
    assert(has_label(root,"T02") && has_label(root,"0.800"));
    firmware_navigation(root,wifi_password);
    tool_storage_preview(root);
    assert(dashboard_post_event(EV_ACK));
    assert(dashboard_post_event(EV_NEW_SIM));
    dashboard_update();
    program_view_preview(root);
    thread_reference_preview(root);
    part_catalog_preview_ui(root);
    ota_preview(root);
    assert(has_label(root,"--:--") && has_label(root,"36 °C") && has_label(root,"24.1 В"));
    dashboard_set_device_time(61,0);
    check_dashboard_layout(root);
    assert(has_label(root,"00:01") && has_label(root,tr(NULL,S_UPTIME)));
    assert(!has_label(root,"--:--") && has_label(root,"36 °C") && has_label(root,"24.1 В"));
    dashboard_set_device_time(99u*3600u+59u*60u,0);
    assert(has_label(root,"99:59"));
    check_dashboard_layout(root);
    dashboard_set_device_time(100u*3600u,0);
    assert(has_label(root,"4 д"));
    check_dashboard_layout(root);
    dashboard_set_device_time(UINT64_MAX,0);
    assert(has_label(root,"999+ д"));
    check_dashboard_layout(root);
    assert(dashboard_post_event(EV_ACK));
    assert(dashboard_post_event(EV_NEW_SIM));
    dashboard_update();
    dashboard_set_device_time(3661,UINT64_C(1798052399));
    assert(has_label(root,"23:59") && has_label(root,"23.12.2026"));
    check_dashboard_layout(root);
    dashboard_set_device_time(3662,UINT64_C(1798052400));
    assert(has_label(root,"00:00") && has_label(root,"24.12.2026"));
    check_dashboard_layout(root);
    save_frame("clock-almaty");
    dashboard_set_device_time(3662,0);
    assert(has_label(root,"01:01") && has_label(root,tr(NULL,S_UPTIME)) && !has_label(root,"24.12.2026"));
    save_frame("device-status");
    puts("LVGL 9 render and Cyrillic coverage passed"); return 0;
}
