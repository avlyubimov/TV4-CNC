#include "gcode_plot.h"
#include <ctype.h>

enum { BLOCK_BYTES = 160, SCALE = 1000000 };
enum { AXIS_X = 1, AXIS_Z = 2 };
typedef enum { MOTION_NONE, MOTION_RAPID, MOTION_LINEAR } motion_mode;
typedef struct {
    motion_mode motion;
    bool relative, inches;
    unsigned known_axes;
    int32_t x, z;
} plot_state;
typedef struct {
    int motion_code, distance_code, unit_code;
    unsigned axes;
    int64_t x_reals, z_reals;
    bool stop, delimiter, has_word;
} plot_block;

static bool digit(char c) { return c >= '0' && c <= '9'; }
static bool space(char c) { return c == ' ' || c == '\t'; }

/* Up to six fractional digits, independent of the device locale. */
static bool read_number(const char **cursor, int64_t *value) {
    const char *p = *cursor;
    while (space(*p)) p++;
    bool negative = *p == '-';
    if (*p == '-' || *p == '+') p++;
    bool has_digit = digit(*p);
    int64_t whole = 0;
    while (digit(*p)) {
        whole = whole * 10 + (*p++ - '0');
        if (whole > SCALE) return false;
    }
    int32_t fraction = 0, place = SCALE;
    if (*p == '.') {
        p++;
        has_digit |= digit(*p);
        while (digit(*p)) {
            if (place == 1) return false;
            place /= 10;
            fraction += (*p++ - '0') * place;
        }
    }
    if (!has_digit) return false;
    *value = (whole * SCALE + fraction) * (negative ? -1 : 1);
    *cursor = p;
    return true;
}

static gcode_plot_status modal(int *value, int code) {
    if (*value >= 0) return GCODE_PLOT_INVALID;
    *value = code;
    return GCODE_PLOT_OK;
}

static gcode_plot_status g_word(plot_block *block, int code) {
    switch (code) {
    case 0: case 1: case 80: return modal(&block->motion_code, code);
    case 20: case 21: return modal(&block->unit_code, code);
    case 90: case 91: return modal(&block->distance_code, code);
    case 18: case 40: case 49: case 54: case 94: case 95: case 97: return GCODE_PLOT_OK;
    default: return GCODE_PLOT_UNSUPPORTED;
    }
}

static gcode_plot_status m_word(plot_block *block, int code) {
    switch (code) {
    case 2: case 30: block->stop = true; return GCODE_PLOT_OK;
    case 3: case 4: case 5: case 7: case 8: case 9: return GCODE_PLOT_OK;
    default: return GCODE_PLOT_UNSUPPORTED;
    }
}

static gcode_plot_status parse_block(const char *p, plot_block *block) {
    *block = (plot_block){.motion_code = -1, .distance_code = -1, .unit_code = -1};
    unsigned seen = 0;
    while (*p) {
        if (space(*p)) { p++; continue; }
        if (*p == ';') break;
        if (*p == '(') {
            while (*++p && *p != ')') if (*p == '(') return GCODE_PLOT_INVALID;
            if (!*p) return GCODE_PLOT_INVALID;
            p++;
            continue;
        }
        if (*p == '%' && !block->has_word) {
            while (space(*++p)) {}
            if (*p) return GCODE_PLOT_INVALID;
            block->delimiter = true;
            break;
        }
        int letter = toupper((unsigned char)*p++);
        if (letter < 'A' || letter > 'Z') return GCODE_PLOT_UNSUPPORTED;
        if (letter != 'G' && letter != 'M') {
            unsigned bit = 1u << (unsigned)(letter - 'A');
            if (seen & bit) return GCODE_PLOT_INVALID;
            seen |= bit;
        }
        int64_t value;
        if (!read_number(&p, &value)) return GCODE_PLOT_INVALID;
        block->has_word = true;
        switch (letter) {
        case 'X': block->axes |= AXIS_X; block->x_reals = value; break;
        case 'Z': block->axes |= AXIS_Z; block->z_reals = value; break;
        case 'F': case 'S':
            if (value < 0) return GCODE_PLOT_INVALID;
            break;
        case 'N': case 'T':
            if (value < 0 || value % SCALE) return GCODE_PLOT_INVALID;
            break;
        case 'G': case 'M': {
            if (value < 0 || value % SCALE) return GCODE_PLOT_UNSUPPORTED;
            int code = (int)(value / SCALE);
            gcode_plot_status status = letter == 'G' ? g_word(block, code) : m_word(block, code);
            if (status != GCODE_PLOT_OK) return status;
            break;
        }
        default: return GCODE_PLOT_UNSUPPORTED;
        }
    }
    return GCODE_PLOT_OK;
}

static bool coordinate(int64_t real, int32_t previous, bool relative, bool inches, int32_t *out) {
    int64_t magnitude = real < 0 ? -real : real;
    int64_t um = inches ? (magnitude * 254 + 5000) / 10000 : (magnitude + 500) / 1000;
    int64_t target = (real < 0 ? -um : um) + (relative ? previous : 0);
    if (target < INT32_MIN || target > INT32_MAX) return false;
    *out = (int32_t)target;
    return true;
}

static gcode_plot_status apply_block(const plot_block *block, plot_state *state, gcode_plot *plot) {
    if (block->motion_code >= 0) {
        state->motion = block->motion_code == 0 ? MOTION_RAPID :
                        block->motion_code == 1 ? MOTION_LINEAR : MOTION_NONE;
    }
    if (block->distance_code >= 0) state->relative = block->distance_code == 91;
    if (block->unit_code >= 0) state->inches = block->unit_code == 20;
    if (!block->axes) return GCODE_PLOT_OK;
    if (state->motion == MOTION_NONE || (state->relative && state->known_axes != (AXIS_X | AXIS_Z)))
        return GCODE_PLOT_UNSUPPORTED;

    if ((block->axes & AXIS_X) && !coordinate(block->x_reals, state->x, state->relative, state->inches, &state->x))
        return GCODE_PLOT_LIMIT;
    if ((block->axes & AXIS_Z) && !coordinate(block->z_reals, state->z, state->relative, state->inches, &state->z))
        return GCODE_PLOT_LIMIT;
    state->known_axes |= block->axes;
    if (state->known_axes != (AXIS_X | AXIS_Z)) return GCODE_PLOT_OK;
    if (plot->count && plot->points[plot->count-1].x_um == state->x &&
        plot->points[plot->count-1].z_um == state->z) return GCODE_PLOT_OK;
    if (plot->count == GCODE_PLOT_POINTS) return GCODE_PLOT_LIMIT;
    plot->points[plot->count++] = (gcode_plot_point){state->x, state->z, state->motion == MOTION_RAPID};
    return GCODE_PLOT_OK;
}

void gcode_plot_read(FILE *file, gcode_plot *plot) {
    *plot = (gcode_plot){.line = 1};
    plot_state state = {0};
    char buffer[BLOCK_BYTES];
    unsigned length = 0, bytes = 0;
    bool skip_lf = false, enclosed = false, started = false;
    for (;;) {
        int ch = fgetc(file);
        if (ch != EOF && ++bytes > GCODE_PLOT_BYTES) { plot->status = GCODE_PLOT_LIMIT; break; }
        if (skip_lf) {
            skip_lf = false;
            if (ch == '\n') continue;
        }
        if (ch != EOF && ch != '\r' && ch != '\n') {
            if (!ch || length == sizeof(buffer)-1) {
                plot->status = ch ? GCODE_PLOT_LIMIT : GCODE_PLOT_INVALID;
                break;
            }
            buffer[length++] = (char)ch;
            continue;
        }
        if (ferror(file)) { plot->status = GCODE_PLOT_IO; break; }
        buffer[length] = '\0';
        plot_block block;
        plot->status = parse_block(buffer, &block);
        if (plot->status != GCODE_PLOT_OK) break;
        if (block.delimiter) {
            if (enclosed) break;
            if (started) { plot->status = GCODE_PLOT_INVALID; break; }
            enclosed = true;
        }
        started |= block.has_word;
        plot->status = apply_block(&block, &state, plot);
        if (plot->status != GCODE_PLOT_OK || block.stop || ch == EOF) break;
        plot->line++;
        length = 0;
        skip_lf = ch == '\r';
    }
    if (plot->status == GCODE_PLOT_OK && plot->count < 2) plot->status = GCODE_PLOT_EMPTY;
    if (plot->status != GCODE_PLOT_OK) plot->count = 0;
}
