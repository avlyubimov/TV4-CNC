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
    /* Offset and physical line in the original file. Each emitting block
     * consumes at least one byte, so both fit in 16 bits at the 64 KiB cap. */
    uint16_t offset,line;
    uint8_t motion; /* Effective G0..G3, including modal continuation. */
} gcode_plot_point;

/* Optional display context. The status remains the parser's sole verdict. */
typedef enum {
    PLOT_REASON_NONE, PLOT_REASON_CODE, PLOT_REASON_DUPLICATE, PLOT_REASON_NUMBER,
    PLOT_REASON_CONFLICT, PLOT_REASON_COMMENT, PLOT_REASON_START,
    PLOT_REASON_ARC, PLOT_REASON_POINTS, PLOT_REASON_LENGTH,
} gcode_plot_reason;

typedef struct {
    gcode_plot_status status;
    gcode_plot_reason reason;
    char word[16]; /* Bounded ASCII token, never used to interpret a command. */
    unsigned line, count;
    uint32_t line_offset; /* Start of the diagnostic line, including CRLF handling. */
    char excerpt[40]; /* Short display-only context from a rejected line. */
    gcode_plot_point points[GCODE_PLOT_POINTS];
} gcode_plot;

/* Display preview of programmed coordinates. No machine state or command sink. */
void gcode_plot_read(FILE *file, gcode_plot *plot);
