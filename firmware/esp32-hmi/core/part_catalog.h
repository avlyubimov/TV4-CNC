#pragma once

#include <stddef.h>
#include "profile_outline.h"

typedef enum {
    PART_CONE, PART_SPHERE, PART_BEARING, PART_WASHER, PART_MORSE, PART_GROOVE, PART_GROUPS,
} part_group;

typedef struct {
    uint32_t outside_um;
    /* Small end diameter for cones, bore diameter for ring-shaped parts. */
    uint32_t inside_um;
    uint32_t length_um;
} part_dimensions;

size_t part_catalog_count(part_group group);
const char *part_catalog_designation(part_group group, size_t index);

/* The cone uses the selected small diameter and length. Morse uses the selected length
 * from the gauge diameter; all other dimensions
 * come from the catalog. The outline is an axial section in radial and axial µm. */
bool part_catalog_preview(part_group group, size_t index, uint32_t cone_small_um,
                          uint32_t cone_length_um, part_dimensions *dimensions,
                          profile_outline *outline);

bool part_sphere_preview(uint32_t diameter_um, part_dimensions *dimensions, profile_outline *outline);

/* End view of the two concentric envelope diameters of a bearing or washer. */
bool part_catalog_end_view(part_group group, size_t index, profile_outline *outline);


typedef struct {
    uint32_t base_um, groove_min_um, groove_max_um, width_min_um;
    bool bore;
} part_groove_dimensions;

/* Selected nominal groove section relative to the shaft or bore surface.
 * The drawing uses the shallow end of the catalogued diameter range. */
bool part_catalog_groove(size_t index, part_groove_dimensions *dimensions, profile_outline *outline);
