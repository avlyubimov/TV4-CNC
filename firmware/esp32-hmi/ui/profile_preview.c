#include "profile_preview.h"

static int map_axis(int32_t start,int32_t point,int width,int64_t span) {
    return (int)(((int64_t)point-start)*width/span);
}

static void draw_profile(lv_event_t *event) {
    const profile_outline *outline=lv_event_get_user_data(event);
    if(outline->count<2)return;
    lv_obj_t *canvas=lv_event_get_current_target(event);
    lv_area_t area;
    lv_obj_get_coords(canvas,&area);
    const int margin=8;
    int width=lv_area_get_width(&area)-2*margin;
    int height=lv_area_get_height(&area)-2*margin;
    if(width<1 || height<1)return;

    int32_t min_z=outline->points[0].z_um,max_z=min_z;
    int32_t min_r=outline->points[0].radial_um,max_r=min_r;
    for(unsigned i=1;i<outline->count;i++) {
        const profile_point *p=&outline->points[i];
        if(p->z_um<min_z)min_z=p->z_um;
        if(p->z_um>max_z)max_z=p->z_um;
        if(p->radial_um<min_r)min_r=p->radial_um;
        if(p->radial_um>max_r)max_r=p->radial_um;
    }
    int64_t z_span=(int64_t)max_z-min_z,r_span=(int64_t)max_r-min_r;
    if(!z_span && !r_span)return;
    bool width_limited=z_span*height>=r_span*width;
    int64_t span=width_limited?z_span:r_span;
    int pixels=width_limited?width:height;
    int left=area.x1+margin+(width-map_axis(min_z,max_z,pixels,span))/2;
    int bottom=area.y2-margin-(height-map_axis(min_r,max_r,pixels,span))/2;

    lv_layer_t *layer=lv_event_get_layer(event);
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.width=1;
    if(min_r<0 && max_r>0) {
        line.color=lv_color_hex(0x50687b);
        line.p1.x=area.x1+margin;
        line.p2.x=area.x2-margin;
        line.p1.y=line.p2.y=bottom-map_axis(min_r,0,pixels,span);
        lv_draw_line(layer,&line);
    }

    line.color=lv_color_hex(0x6cd6ff);
    line.width=2;
    line.p2.x=left+map_axis(min_z,outline->points[0].z_um,pixels,span);
    line.p2.y=bottom-map_axis(min_r,outline->points[0].radial_um,pixels,span);
    for(unsigned i=1;i<outline->count;i++) {
        const profile_point *p=&outline->points[i];
        line.p1=line.p2;
        line.p2.x=left+map_axis(min_z,p->z_um,pixels,span);
        line.p2.y=bottom-map_axis(min_r,p->radial_um,pixels,span);
        if(!p->starts_contour)lv_draw_line(layer,&line);
    }
}

void profile_preview_attach(lv_obj_t *canvas,const profile_outline *outline) {
    lv_obj_add_event_cb(canvas,draw_profile,LV_EVENT_DRAW_MAIN_END,(void *)outline);
}
