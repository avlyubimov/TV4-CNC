#include "profile_outline.h"

#include <assert.h>

static int32_t maximum_radius(const profile_outline *outline) {
    int32_t maximum=0;
    for(unsigned i=0;i<outline->count;i++) {
        if(i)assert(outline->points[i].z_um>=outline->points[i-1].z_um);
        assert(outline->points[i].starts_contour==(i==0));
        if(outline->points[i].radial_um>maximum)maximum=outline->points[i].radial_um;
    }
    return maximum;
}

int main(void) {
    profile_outline outline;
    assert(profile_thread_outline(&outline,PROFILE_THREAD_60,1250));
    assert(outline.count==16);
    assert(outline.points[1].z_um==156 && outline.points[1].radial_um==0);
    assert(outline.points[2].z_um==547 && maximum_radius(&outline)==677);
    assert(outline.points[15].z_um==3750 && outline.points[15].radial_um==0);

    assert(profile_thread_outline(&outline,PROFILE_THREAD_WHITWORTH,1337));
    assert(outline.count==55 && maximum_radius(&outline)==856);
    assert(outline.points[9].z_um==669 && outline.points[9].radial_um==856);
    assert(outline.points[54].z_um==4011 && outline.points[54].radial_um==0);

    assert(!profile_thread_outline(&outline,PROFILE_THREAD_60,0) && !outline.count);
    assert(!profile_thread_outline(&outline,PROFILE_THREAD_60,UINT32_MAX) && !outline.count);
    return 0;
}
