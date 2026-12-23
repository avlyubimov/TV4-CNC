#include "part_catalog.h"

#include <math.h>

typedef struct {
    const char *designation;
    part_dimensions dimensions;
    unsigned taper_denominator;
} part_entry;

static const part_entry cones[]={
    {"1:5", {0}, 5}, {"1:10", {0}, 10}, {"1:20", {0}, 20}, {"1:50", {0}, 50},
};
static const part_entry spheres[]={
    {"6,3 мм", {6300,0,6300}, 0}, {"8 мм", {8000,0,8000}, 0},
    {"10 мм", {10000,0,10000}, 0}, {"12,5 мм", {12500,0,12500}, 0},
    {"16 мм", {16000,0,16000}, 0}, {"20 мм", {20000,0,20000}, 0},
    {"25 мм", {25000,0,25000}, 0}, {"31,5 мм", {31500,0,31500}, 0},
};
/* Nominal envelope dimensions d × D × B, checked against SKF's catalog. */
static const part_entry bearings[]={
    {"608", {22000,8000,7000}, 0}, {"6000", {26000,10000,8000}, 0},
    {"6201", {32000,12000,10000}, 0}, {"6202", {35000,15000,11000}, 0},
};
static const part_entry washers[]={
    {"M4", {9000,4300,800}, 0}, {"M5", {10000,5300,1000}, 0},
    {"M6", {12000,6400,1600}, 0}, {"M8", {16000,8400,1600}, 0},
    {"M10", {20000,10500,2000}, 0}, {"M12", {24000,13000,2500}, 0},
    {"M16", {30000,17000,3000}, 0}, {"M20", {37000,21000,3000}, 0},
};
static const struct {
    const part_entry *entries;
    size_t count;
} catalog[PART_GROUPS]={
    [PART_CONE]={cones,sizeof(cones)/sizeof(*cones)},
    [PART_SPHERE]={spheres,sizeof(spheres)/sizeof(*spheres)},
    [PART_BEARING]={bearings,sizeof(bearings)/sizeof(*bearings)},
    [PART_WASHER]={washers,sizeof(washers)/sizeof(*washers)},
};

size_t part_catalog_count(part_group group) {
    return (unsigned)group<PART_GROUPS?catalog[group].count:0;
}

const char *part_catalog_designation(part_group group,size_t index) {
    return index<part_catalog_count(group)?catalog[group].entries[index].designation:NULL;
}

static void cone_outline(profile_outline *outline,part_dimensions dimensions) {
    int32_t length=(int32_t)dimensions.length_um;
    int32_t small=(int32_t)(dimensions.inside_um/2);
    int32_t large=(int32_t)(dimensions.outside_um/2);
    *outline=(profile_outline){.count=5,.points={
        {0,small,true}, {length,large,false}, {length,-large,false},
        {0,-small,false}, {0,small,false},
    }};
}

enum { CIRCLE_STEPS=32 };

static void append_circle(profile_outline *outline,uint32_t diameter_um) {
    static const double full_turn=6.28318530717958647692;
    double radius=diameter_um/2.0;
    unsigned first=outline->count;
    for(unsigned i=0;i<CIRCLE_STEPS;i++) {
        double angle=full_turn*i/CIRCLE_STEPS;
        outline->points[outline->count++]=(profile_point){
            .z_um=(int32_t)lround(radius*cos(angle)),
            .radial_um=(int32_t)lround(radius*sin(angle)),
            .starts_contour=i==0,
        };
    }
    outline->points[outline->count]=outline->points[first];
    outline->points[outline->count++].starts_contour=false;
}

static void ring_outline(profile_outline *outline,part_dimensions dimensions) {
    int32_t length=(int32_t)dimensions.length_um;
    int32_t inside=(int32_t)(dimensions.inside_um/2);
    int32_t outside=(int32_t)(dimensions.outside_um/2);
    *outline=(profile_outline){.count=10,.points={
        {0,inside,true}, {0,outside,false}, {length,outside,false},
        {length,inside,false}, {0,inside,false},
        {0,-inside,true}, {0,-outside,false}, {length,-outside,false},
        {length,-inside,false}, {0,-inside,false},
    }};
}

bool part_catalog_preview(part_group group,size_t index,uint32_t cone_small_um,uint32_t cone_length_um,
                          part_dimensions *dimensions,profile_outline *outline) {
    *dimensions=(part_dimensions){0};outline->count=0;
    if(index>=part_catalog_count(group))return false;

    const part_entry *entry=&catalog[group].entries[index];
    if(group==PART_CONE) {
        unsigned denominator=entry->taper_denominator;
        uint64_t outside=(uint64_t)cone_small_um+((uint64_t)cone_length_um+denominator/2)/denominator;
        if(!cone_small_um || !cone_length_um || outside>INT32_MAX || cone_length_um>INT32_MAX)return false;
        *dimensions=(part_dimensions){.outside_um=(uint32_t)outside,
            .inside_um=cone_small_um,.length_um=cone_length_um};
        cone_outline(outline,*dimensions);
    } else {
        *dimensions=entry->dimensions;
        if(group==PART_SPHERE)append_circle(outline,dimensions->outside_um);
        else ring_outline(outline,*dimensions);
    }
    return true;
}


bool part_catalog_end_view(part_group group,size_t index,profile_outline *outline) {
    outline->count=0;
    if((group!=PART_BEARING && group!=PART_WASHER) || index>=part_catalog_count(group))return false;
    part_dimensions dimensions=catalog[group].entries[index].dimensions;
    append_circle(outline,dimensions.outside_um);
    append_circle(outline,dimensions.inside_um);
    return true;
}
