#include "gcode_plot.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

_Static_assert(GCODE_PLOT_BYTES <= UINT16_MAX + 1u, "source positions require wider fields");

enum { BLOCK_BYTES = 160, SCALE = 1000000 };
enum { AXIS_X = 1, AXIS_Z = 2 };
typedef enum { MOTION_NONE, MOTION_RAPID, MOTION_LINEAR, MOTION_CW, MOTION_CCW } motion_mode;
static const double turn = 6.28318530717958647692;
typedef struct {
    motion_mode motion;
    bool relative, inches, absolute_center, diameter_x;
    unsigned known_axes;
    int32_t x, z;
} plot_state;
typedef struct {
    int motion_code, distance_code, unit_code, center_code, lathe_code;
    unsigned axes, center_axes;
    int64_t x_reals, z_reals, i_reals, k_reals, radius;
    bool radius_set, stop, delimiter, has_word;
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
    case 0: case 1: case 2: case 3: case 80: return modal(&block->motion_code, code);
    case 7: case 8: return modal(&block->lathe_code, code);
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

static gcode_plot_status reject_word(gcode_plot *plot,const char *word,gcode_plot_reason reason) {
    plot->reason = reason;
    unsigned n = 0;
    plot->word[n++] = *word++;
    while (space(*word)) word++;
    while (n < sizeof(plot->word)-1 &&
           (digit(*word) || *word == '.' || *word == '-' || *word == '+'))
        plot->word[n++] = *word++;
    plot->word[n] = 0;
    return reason == PLOT_REASON_CODE ? GCODE_PLOT_UNSUPPORTED : GCODE_PLOT_INVALID;
}

static gcode_plot_status parse_block(const char *p, plot_block *block, gcode_plot *plot) {
    *block = (plot_block){.motion_code = -1, .distance_code = -1, .unit_code = -1,
                          .center_code = -1, .lathe_code = -1};
    unsigned seen = 0;
    while (*p) {
        if (space(*p)) { p++; continue; }
        if (*p == ';') break;
        if (*p == '(') {
            while (*++p && *p != ')') if (*p == '(') break;
            if (*p != ')') {
                plot->reason = PLOT_REASON_COMMENT;
                return GCODE_PLOT_INVALID;
            }
            p++;
            continue;
        }
        if (*p == '%' && !block->has_word) {
            while (space(*++p)) {}
            if (*p) return GCODE_PLOT_INVALID;
            block->delimiter = true;
            break;
        }
        const char *word = p;
        int letter = toupper((unsigned char)*p++);
        if (letter < 'A' || letter > 'Z') return GCODE_PLOT_UNSUPPORTED;
        if (letter != 'G' && letter != 'M') {
            unsigned bit = 1u << (unsigned)(letter - 'A');
            if (seen & bit) return reject_word(plot, word, PLOT_REASON_DUPLICATE);
            seen |= bit;
        }
        int64_t value;
        if (!read_number(&p, &value)) return reject_word(plot, word, PLOT_REASON_NUMBER);
        block->has_word = true;
        switch (letter) {
        case 'X': block->axes |= AXIS_X; block->x_reals = value; break;
        case 'Z': block->axes |= AXIS_Z; block->z_reals = value; break;
        case 'I': block->center_axes |= AXIS_X; block->i_reals = value; break;
        case 'K': block->center_axes |= AXIS_Z; block->k_reals = value; break;
        case 'R': block->radius_set = true; block->radius = value; break;
        case 'F': case 'S':
            if (value < 0) return reject_word(plot, word, PLOT_REASON_NUMBER);
            break;
        case 'N': case 'T':
            if (value < 0 || value % SCALE) return reject_word(plot, word, PLOT_REASON_NUMBER);
            break;
        case 'G': case 'M': {
            if (letter == 'G' && (value == 90LL * SCALE + SCALE / 10 || value == 91LL * SCALE + SCALE / 10)) {
                gcode_plot_status status = modal(&block->center_code, (int)(value / SCALE));
                if (status != GCODE_PLOT_OK) return reject_word(plot, word, PLOT_REASON_CONFLICT);
                break;
            }
            if (value < 0 || value % SCALE) return reject_word(plot, word, PLOT_REASON_CODE);
            int code = (int)(value / SCALE);
            gcode_plot_status status = letter == 'G' ? g_word(block, code) : m_word(block, code);
            if (status == GCODE_PLOT_INVALID) return reject_word(plot, word, PLOT_REASON_CONFLICT);
            if (status == GCODE_PLOT_UNSUPPORTED) return reject_word(plot, word, PLOT_REASON_CODE);
            break;
        }
        default: return reject_word(plot, word, PLOT_REASON_CODE);
        }
    }
    return GCODE_PLOT_OK;
}

static bool coordinate(int64_t real, int32_t previous, bool relative, bool inches,
                       unsigned divisor, int32_t *out) {
    int64_t magnitude = real < 0 ? -real : real;
    int64_t numerator = inches ? magnitude * 254 : magnitude;
    int64_t denominator = (inches ? 10000 : 1000) * divisor;
    int64_t um = (numerator + denominator / 2) / denominator;
    int64_t target = (real < 0 ? -um : um) + (relative ? previous : 0);
    if (target < INT32_MIN || target > INT32_MAX) return false;
    *out = (int32_t)target;
    return true;
}

static gcode_plot_status append_point(gcode_plot *plot, int32_t x, int32_t z) {
    if (plot->count && plot->points[plot->count-1].x_um == x &&
        plot->points[plot->count-1].z_um == z) return GCODE_PLOT_OK;
    if (plot->count == GCODE_PLOT_POINTS) {
        plot->reason = PLOT_REASON_POINTS;
        return GCODE_PLOT_LIMIT;
    }
    plot->points[plot->count++] = (gcode_plot_point){.x_um=x, .z_um=z};
    return GCODE_PLOT_OK;
}

static gcode_plot_status arc_center(const plot_block *block, const plot_state *start,
                                    int32_t x, int32_t z, double *cx, double *cz) {
    if (block->radius_set) {
        if (block->center_axes || !block->axes) return GCODE_PLOT_INVALID;
        int32_t specified;
        if (!coordinate(block->radius, 0, false, start->inches, 1, &specified)) return GCODE_PLOT_LIMIT;
        double dx = (double)x - start->x, dz = (double)z - start->z;
        double chord = hypot(dx, dz), radius = fabs((double)specified);
        if (chord == 0 || chord > 2 * radius) return GCODE_PLOT_INVALID;
        double offset = sqrt(radius * radius - chord * chord / 4);
        if ((start->motion == MOTION_CW) != (specified < 0)) offset = -offset;
        *cz = ((double)start->z + z) / 2 - dx * offset / chord;
        *cx = ((double)start->x + x) / 2 + dz * offset / chord;
    } else {
        if (!block->center_axes || (start->absolute_center && block->center_axes != (AXIS_X | AXIS_Z)))
            return GCODE_PLOT_INVALID;
        /* In G18 the I center value stays radial even when the X word is a diameter. */
        int32_t i, k;
        if (!coordinate(block->i_reals, start->x, !start->absolute_center, start->inches, 1, &i) ||
            !coordinate(block->k_reals, start->z, !start->absolute_center, start->inches, 1, &k))
            return GCODE_PLOT_LIMIT;
        *cx = i;
        *cz = k;
    }
    return GCODE_PLOT_OK;
}

static gcode_plot_status append_arc(const plot_block *block, const plot_state *start,
                                    int32_t x, int32_t z, gcode_plot *plot) {
    double cx, cz;
    gcode_plot_status status = arc_center(block, start, x, z, &cx, &cz);
    if (status != GCODE_PLOT_OK) return status;
    double radius = hypot(start->x - cx, start->z - cz);
    double mismatch = fabs(radius - hypot(x - cx, z - cz));
    if (radius == 0 || mismatch > 500 || (mismatch > 5 && mismatch > radius / 1000))
        return GCODE_PLOT_INVALID;

    /* The preview has Z to the right and X up, as viewed from +Y. */
    double angle = atan2(start->x - cx, start->z - cz);
    double sweep = atan2(x - cx, z - cz) - angle;
    if (sweep == 0 && (x != start->x || z != start->z)) return GCODE_PLOT_INVALID;
    if (start->motion == MOTION_CW && sweep >= 0) sweep -= turn;
    if (start->motion == MOTION_CCW && sweep <= 0) sweep += turn;
    unsigned pieces = (unsigned)fmax(1, ceil(fabs(sweep) / (turn / 24) - 1e-9));
    if (pieces > GCODE_PLOT_POINTS - plot->count) {
        plot->reason = PLOT_REASON_POINTS;
        return GCODE_PLOT_LIMIT;
    }
    for (unsigned i = 1; i < pieces; i++) {
        double position = angle + sweep * i / pieces;
        double partial_x = cx + radius * sin(position), partial_z = cz + radius * cos(position);
        if (partial_x < INT32_MIN || partial_x > INT32_MAX || partial_z < INT32_MIN || partial_z > INT32_MAX)
            return GCODE_PLOT_LIMIT;
        status = append_point(plot, (int32_t)llround(partial_x), (int32_t)llround(partial_z));
        if (status != GCODE_PLOT_OK) return status;
    }
    return append_point(plot, x, z);
}

static gcode_plot_status apply_block(const plot_block *block, plot_state *state, gcode_plot *plot) {
    if (block->motion_code >= 0) {
        static const motion_mode moves[] = {MOTION_RAPID, MOTION_LINEAR, MOTION_CW, MOTION_CCW};
        state->motion = block->motion_code <= 3 ? moves[block->motion_code] : MOTION_NONE;
    }
    if (block->distance_code >= 0) state->relative = block->distance_code == 91;
    if (block->unit_code >= 0) state->inches = block->unit_code == 20;
    if (block->center_code >= 0) state->absolute_center = block->center_code == 90;
    if (block->lathe_code >= 0) state->diameter_x = block->lathe_code == 7;
    bool arc = state->motion == MOTION_CW || state->motion == MOTION_CCW;
    bool center = block->center_axes || block->radius_set;
    if (center && !arc) return GCODE_PLOT_INVALID;
    if (!block->axes && !center) return GCODE_PLOT_OK;
    if (state->motion == MOTION_NONE) return GCODE_PLOT_UNSUPPORTED;
    if (state->relative && state->known_axes != (AXIS_X | AXIS_Z)) {
        plot->reason = PLOT_REASON_START;
        return GCODE_PLOT_UNSUPPORTED;
    }

    int32_t x = state->x, z = state->z;
    unsigned x_divisor = state->diameter_x ? 2 : 1;
    if ((block->axes & AXIS_X) &&
        !coordinate(block->x_reals, state->x, state->relative, state->inches, x_divisor, &x))
        return GCODE_PLOT_LIMIT;
    if ((block->axes & AXIS_Z) && !coordinate(block->z_reals, state->z, state->relative, state->inches, 1, &z))
        return GCODE_PLOT_LIMIT;
    gcode_plot_status status = GCODE_PLOT_OK;
    if (arc) {
        if (state->known_axes != (AXIS_X | AXIS_Z)) {
            plot->reason = PLOT_REASON_START;
            return GCODE_PLOT_UNSUPPORTED;
        }
        status = append_arc(block, state, x, z, plot);
        if (status == GCODE_PLOT_INVALID) plot->reason = PLOT_REASON_ARC;
    }
    state->x = x;
    state->z = z;
    state->known_axes |= block->axes;
    if (arc || state->known_axes != (AXIS_X | AXIS_Z)) return status;
    return append_point(plot, x, z);
}

void gcode_plot_read(FILE *file, gcode_plot *plot) {
    *plot = (gcode_plot){.line = 1};
    plot_state state = {0};
    char buffer[BLOCK_BYTES];
    unsigned length = 0, bytes = 0, start = 0;
    bool skip_lf = false, enclosed = false, started = false;
    for (;;) {
        int ch = fgetc(file);
        if (ch != EOF && ++bytes > GCODE_PLOT_BYTES) { plot->status = GCODE_PLOT_LIMIT; break; }
        if (skip_lf) {
            skip_lf = false;
            if (ch == '\n') { start = bytes; continue; }
        }
        if (ch != EOF && ch != '\r' && ch != '\n') {
            if (!ch || length == sizeof(buffer)-1) {
                plot->status = ch ? GCODE_PLOT_LIMIT : GCODE_PLOT_INVALID;
                if (ch) plot->reason = PLOT_REASON_LENGTH;
                break;
            }
            buffer[length++] = (char)ch;
            continue;
        }
        if (ferror(file)) { plot->status = GCODE_PLOT_IO; break; }
        buffer[length] = '\0';
        plot_block block;
        /* A UTF-8 signature is not a G word. Keep physical byte offsets intact. */
        bool bom = !start && length >= 3 && !memcmp(buffer, "\xef\xbb\xbf", 3);
        plot->status = parse_block(buffer + (bom ? 3 : 0), &block, plot);
        if (plot->status != GCODE_PLOT_OK) break;
        if (block.delimiter) {
            if (enclosed) break;
            if (started) { plot->status = GCODE_PLOT_INVALID; break; }
            enclosed = true;
        }
        started |= block.has_word;
        unsigned first = plot->count;
        plot->status = apply_block(&block, &state, plot);
        /* All tessellation points of an arc belong to one source block. */
        for (unsigned i = first; i < plot->count; i++) {
            plot->points[i].offset = (uint16_t)start;
            plot->points[i].line = (uint16_t)plot->line;
            plot->points[i].motion = (uint8_t)(state.motion - MOTION_RAPID);
        }
        if (plot->status != GCODE_PLOT_OK || block.stop || ch == EOF) break;
        start = bytes;
        plot->line++;
        length = 0;
        skip_lf = ch == '\r';
    }
    if (plot->status == GCODE_PLOT_OK && plot->count < 2) plot->status = GCODE_PLOT_EMPTY;
    if (plot->status != GCODE_PLOT_OK) {
        plot->count = 0;
        plot->line_offset = start;
        if(plot->status!=GCODE_PLOT_EMPTY && plot->status!=GCODE_PLOT_IO) {
            unsigned n=length<sizeof(plot->excerpt)?length:sizeof(plot->excerpt)-1;
            for(unsigned i=0;i<n;i++) {
                unsigned char c=(unsigned char)buffer[i];
                plot->excerpt[i]=(c>=32 && c<127)?(char)c:c=='\t'?' ':'?';
            }
            plot->excerpt[n]='\0';
        }
    }
}
