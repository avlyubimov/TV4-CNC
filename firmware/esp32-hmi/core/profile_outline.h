#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { PROFILE_OUTLINE_POINTS=96, PROFILE_THREAD_PITCHES=3 };
typedef struct {
    int32_t z_um;
    int32_t radial_um;
    bool starts_contour;
} profile_point;
typedef struct {
    unsigned count;
    profile_point points[PROFILE_OUTLINE_POINTS];
} profile_outline;

typedef enum {
    PROFILE_THREAD_60, PROFILE_THREAD_WHITWORTH, PROFILE_THREAD_TRAPEZOID,
    PROFILE_THREAD_BSPT, PROFILE_THREAD_NPT,
} profile_thread_form;

/* Basic axial-section profile for a single-start thread. The radial origin is
 * the first root level. The tapered forms use a 1:16 diametral slope. */
bool profile_thread_outline(profile_outline *outline, profile_thread_form form, uint32_t pitch_um);
