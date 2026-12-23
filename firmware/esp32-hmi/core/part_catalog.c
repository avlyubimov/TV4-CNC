#include "part_catalog.h"

#include <math.h>

typedef struct {
    const char *designation;
    part_dimensions dimensions;
    unsigned taper_millionths;
} part_entry;

static const part_entry cones[]={
    {"1:5", {0}, 200000}, {"1:10", {0}, 100000}, {"1:20", {0}, 50000}, {"1:50", {0}, 20000},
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
/* Gauge diameter and change in diameter per unit length, DIN 228 / ISO 296.
 * The preview uses a selected segment extending from this gauge plane. */
static const part_entry morse[]={
    {"MT0", {9045,0,0}, 52050}, {"MT1", {12065,0,0}, 49880},
    {"MT2", {17780,0,0}, 49950}, {"MT3", {23825,0,0}, 50200},
    {"MT4", {31267,0,0}, 51940}, {"MT5", {44399,0,0}, 52630},
    {"MT6", {63348,0,0}, 52140},
};
static const struct {
    const part_entry *entries;
    size_t count;
} catalog[PART_GROUPS]={
    [PART_CONE]={cones,sizeof(cones)/sizeof(*cones)},
    [PART_SPHERE]={spheres,sizeof(spheres)/sizeof(*spheres)},
    [PART_BEARING]={bearings,sizeof(bearings)/sizeof(*bearings)},
    [PART_WASHER]={washers,sizeof(washers)/sizeof(*washers)},
    [PART_MORSE]={morse,sizeof(morse)/sizeof(*morse)},
};

static const struct {
    const char *designation;
    part_groove_dimensions dimensions;
} grooves[]={
    {"DSH-10", {10000,9540,9600,1100,false}},
    {"DSH-12", {12000,11390,11500,1100,false}},
    {"DSH-16", {16000,15090,15200,1100,false}},
    {"DSH-20", {20000,18870,19000,1300,false}},
    {"DHO-12", {12000,12500,12610,1100,true}},
    {"DHO-16", {16000,16800,16910,1100,true}},
    {"DHO-20", {20000,21000,21130,1100,true}},
    {"DHO-25", {25000,26200,26410,1300,true}},
};

size_t part_catalog_count(part_group group) {
    if(group==PART_GROOVE)return sizeof(grooves)/sizeof(*grooves);
    return (unsigned)group<PART_GROUPS?catalog[group].count:0;
}

const char *part_catalog_designation(part_group group,size_t index) {
    if(index>=part_catalog_count(group))return NULL;
    return group==PART_GROOVE?grooves[index].designation:catalog[group].entries[index].designation;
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
    if(group==PART_GROOVE || index>=part_catalog_count(group))return false;

    const part_entry *entry=&catalog[group].entries[index];
    if(group==PART_CONE || group==PART_MORSE) {
        enum { TAPER_SCALE=1000000 };
        uint64_t change=((uint64_t)cone_length_um*entry->taper_millionths+TAPER_SCALE/2)/TAPER_SCALE;
        if(!cone_length_um || cone_length_um>INT32_MAX)return false;
        if(group==PART_MORSE) {
            if(change>=entry->dimensions.outside_um)return false;
            *dimensions=(part_dimensions){.outside_um=entry->dimensions.outside_um,
                .inside_um=entry->dimensions.outside_um-(uint32_t)change,.length_um=cone_length_um};
        } else {
            uint64_t outside=(uint64_t)cone_small_um+change;
            if(!cone_small_um || outside>INT32_MAX)return false;
            *dimensions=(part_dimensions){.outside_um=(uint32_t)outside,
                .inside_um=cone_small_um,.length_um=cone_length_um};
        }
        cone_outline(outline,*dimensions);
    } else if(group==PART_SPHERE) {
        return part_sphere_preview(entry->dimensions.outside_um,dimensions,outline);
    } else {
        *dimensions=entry->dimensions;
        ring_outline(outline,*dimensions);
    }
    return true;
}

bool part_sphere_preview(uint32_t diameter_um,part_dimensions *dimensions,profile_outline *outline) {
    *dimensions=(part_dimensions){0};outline->count=0;
    if(diameter_um<2 || diameter_um>INT32_MAX)return false;
    *dimensions=(part_dimensions){.outside_um=diameter_um,.length_um=diameter_um};
    append_circle(outline,diameter_um);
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


bool part_catalog_groove(size_t index,part_groove_dimensions *dimensions,profile_outline *outline) {
    *dimensions=(part_groove_dimensions){0};outline->count=0;
    if(index>=part_catalog_count(PART_GROOVE))return false;
    *dimensions=grooves[index].dimensions;
    int32_t base=(int32_t)dimensions->base_um;
    int32_t near_surface=(int32_t)(dimensions->bore?dimensions->groove_min_um:dimensions->groove_max_um);
    int32_t step=(near_surface-base)/2;
    int32_t width=(int32_t)dimensions->width_min_um;
    *outline=(profile_outline){.count=6,.points={
        {0,0,true}, {width,0,false}, {width,step,false},
        {2*width,step,false}, {2*width,0,false}, {3*width,0,false},
    }};
    return true;
}
