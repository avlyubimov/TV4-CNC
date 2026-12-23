#include "profile_outline.h"

#include <stddef.h>

enum { PROFILE_SCALE=1000000 };
typedef struct {
    int32_t axial, radial;
} pitch_point;

/* One period, in millionths of the pitch. The 60-degree basic form has
 * P/8 crests, P/4 roots and a radial height of 5/8 times sqrt(3)*P/2. */
static const pitch_point basic_60[]={
    {0,0}, {125000,0}, {437500,541266}, {562500,541266}, {875000,0}, {1000000,0},
};

/* ISO Tr: 30-degree basic flanks and height P/2. */
static const pitch_point trapezoid[]={
    {0,0}, {183013,0}, {316987,500000}, {683013,500000}, {816987,0}, {1000000,0},
};

/* Nominal NPT form: 60-degree flanks, 0.8P height and equal basic truncations. */
static const pitch_point npt[]={
    {0,0}, {19060,0}, {480940,800000}, {519060,800000}, {980940,0}, {1000000,0},
};

/* Whitworth 55-degree basic form. The shoulders and roots sample arcs of
 * radius 0.137329*P with a crest-to-root distance of 0.640327*P. */
static const pitch_point whitworth[]={
    {0, 0},
    {30453, 3419},
    {60906, 14245},
    {91359, 34797},
    {121812, 73918},
    {378188, 566409},
    {408641, 605530},
    {439094, 626082},
    {469547, 636908},
    {500000, 640327},
    {530453, 636908},
    {560906, 626082},
    {591359, 605530},
    {621812, 566409},
    {878188, 73918},
    {908641, 34797},
    {939094, 14245},
    {969547, 3419},
    {1000000, 0},
};

static int32_t scaled_pitch(uint32_t pitch,int32_t fraction) {
    return (int32_t)(((int64_t)pitch*fraction+PROFILE_SCALE/2)/PROFILE_SCALE);
}

bool profile_thread_outline(profile_outline *outline, profile_thread_form form, uint32_t pitch_um) {
    outline->count=0;
    if(!pitch_um || pitch_um>INT32_MAX/PROFILE_THREAD_PITCHES)return false;

    const pitch_point *points;
    size_t count;
    bool tapered=form==PROFILE_THREAD_BSPT || form==PROFILE_THREAD_NPT;
    switch(form) {
    case PROFILE_THREAD_60:
        points=basic_60;count=sizeof(basic_60)/sizeof(*basic_60);break;
    case PROFILE_THREAD_WHITWORTH:
    case PROFILE_THREAD_BSPT:
        points=whitworth;count=sizeof(whitworth)/sizeof(*whitworth);break;
    case PROFILE_THREAD_TRAPEZOID:
        points=trapezoid;count=sizeof(trapezoid)/sizeof(*trapezoid);break;
    case PROFILE_THREAD_NPT:
        points=npt;count=sizeof(npt)/sizeof(*npt);break;
    default:
        return false;
    }

    for(unsigned period=0;period<PROFILE_THREAD_PITCHES;period++) {
        for(size_t i=period!=0;i<count;i++) {
            int32_t z=(int32_t)(pitch_um*period)+scaled_pitch(pitch_um,points[i].axial);
            /* Half the diametral taper is the radial change. */
            int32_t rise=tapered?(int32_t)(((int64_t)z+16)/32):0;
            outline->points[outline->count]=(profile_point){
                .z_um=z,
                .radial_um=scaled_pitch(pitch_um,points[i].radial)+rise,
                .starts_contour=outline->count==0,
            };
            outline->count++;
        }
    }
    return true;
}
