#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

enum { GCODE_PLOT_POINTS = 96, GCODE_PLOT_BYTES = 64 * 1024 };
typedef enum {
    GCODE_PLOT_OK, GCODE_PLOT_EMPTY, GCODE_PLOT_UNSUPPORTED, GCODE_PLOT_INVALID,
    GCODE_PLOT_LIMIT, GCODE_PLOT_IO,
} gcode_plot_status;

typedef struct {
    int32_t x_um, z_um;
    bool rapid;
} gcode_plot_point;

typedef struct {
    gcode_plot_status status;
    unsigned line, count;
    gcode_plot_point points[GCODE_PLOT_POINTS];
} gcode_plot;

/* Display preview of programmed coordinates. No machine state or command sink. */
void gcode_plot_read(FILE *file, gcode_plot *plot);
