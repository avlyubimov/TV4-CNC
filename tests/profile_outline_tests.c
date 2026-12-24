#include "profile_outline.h"
#include "part_catalog.h"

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

    assert(profile_thread_outline(&outline,PROFILE_THREAD_TRAPEZOID,4000));
    assert(outline.count==16 && maximum_radius(&outline)==2000);
    assert(outline.points[2].z_um==1268 && outline.points[3].z_um==2732);
    assert(outline.points[15].z_um==12000);

    assert(profile_thread_outline(&outline,PROFILE_THREAD_BSPT,3200));
    assert(outline.count==55 && outline.points[18].z_um==3200 && outline.points[18].radial_um==100);
    assert(outline.points[54].z_um==9600 && outline.points[54].radial_um==300);
    assert(profile_thread_outline(&outline,PROFILE_THREAD_NPT,3200));
    assert(outline.count==16 && outline.points[2].radial_um==2608);
    assert(outline.points[15].z_um==9600 && outline.points[15].radial_um==300);
    assert(!profile_thread_outline(&outline,PROFILE_THREAD_60,0) && !outline.count);
    assert(!profile_thread_outline(&outline,PROFILE_THREAD_60,UINT32_MAX) && !outline.count);
    part_dimensions dimensions;
    assert(part_catalog_count(PART_SPHERE)==8);
    assert(part_catalog_preview(PART_CONE,2,20000,40000,&dimensions,&outline));
    assert(dimensions.inside_um==20000 && dimensions.outside_um==22000 && dimensions.length_um==40000);
    assert(outline.count==5 && outline.points[1].z_um==40000 && outline.points[1].radial_um==11000);
    assert(outline.points[4].z_um==outline.points[0].z_um);
    assert(part_catalog_preview(PART_SPHERE,3,0,0,&dimensions,&outline));
    assert(dimensions.outside_um==12500 && outline.count==33);
    assert(outline.points[0].z_um==6250 && outline.points[8].radial_um==6250);
    assert(outline.points[16].z_um==-6250 && outline.points[24].radial_um==-6250);
    assert(outline.points[32].z_um==6250 && outline.points[32].radial_um==0);
    assert(part_catalog_preview(PART_BEARING,3,0,0,&dimensions,&outline));
    assert(dimensions.inside_um==15000 && dimensions.outside_um==35000 && dimensions.length_um==11000);
    assert(outline.count==10 && outline.points[5].starts_contour);
    assert(outline.points[2].z_um==11000 && outline.points[2].radial_um==17500);
    assert(part_catalog_preview(PART_WASHER,4,0,0,&dimensions,&outline));
    assert(dimensions.inside_um==10500 && dimensions.outside_um==20000 && dimensions.length_um==2000);
    assert(part_catalog_end_view(PART_WASHER,4,&outline) && outline.count==66);
    assert(outline.points[0].z_um==10000 && outline.points[33].z_um==5250 && outline.points[33].starts_contour);
    assert(!part_catalog_end_view(PART_CONE,0,&outline) && !outline.count);
    assert(!part_catalog_preview(PART_CONE,0,UINT32_MAX,20000,&dimensions,&outline) && !outline.count);
    assert(part_catalog_preview(PART_MORSE,2,0,20000,&dimensions,&outline));
    assert(dimensions.outside_um==17780 && dimensions.inside_um==16781 && dimensions.length_um==20000);
    assert(outline.count==5 && outline.points[1].radial_um==8890);
    assert(!part_catalog_preview(PART_MORSE,0,0,UINT32_MAX,&dimensions,&outline) && !outline.count);
    assert(!part_catalog_preview(PART_GROUPS,0,0,0,&dimensions,&outline) && !outline.count);
    part_groove_dimensions groove;
    assert(part_catalog_count(PART_GROOVE)==8);
    assert(part_catalog_groove(3,&groove,&outline));
    assert(!groove.bore && groove.base_um==20000 && groove.groove_min_um==18870 &&
           groove.groove_max_um==19000 && groove.width_min_um==1300);
    assert(outline.count==6 && outline.points[2].radial_um==-500 && outline.points[3].z_um==2600);
    assert(part_catalog_groove(6,&groove,&outline));
    assert(groove.bore && groove.groove_min_um==21000 && groove.groove_max_um==21130 &&
           groove.width_min_um==1100 && outline.points[2].radial_um==500);
    assert(!part_catalog_groove(8,&groove,&outline) && !outline.count);
    return 0;
}
