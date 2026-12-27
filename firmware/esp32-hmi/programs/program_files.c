#include "program_files.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

enum { DIR_ENTRY_LIMIT = 256, STORAGE_PATH_SIZE = 256 };

/* ASCII and the two-byte Unicode block containing the Russian alphabet. */
static int next_name_character(const char **text)
{
    unsigned first = (unsigned char)**text;
    if (!first) return 0;
    ++*text;
    if (first < 0x80) return (int)first;

    unsigned second = (unsigned char)**text;
    if ((first != 0xd0 && first != 0xd1) || second < 0x80 || second > 0xbf)
        return -1;
    ++*text;
    return (int)((first & 31u) * 64u + (second & 63u));
}

static int sort_key(int c)
{
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (c >= 0x0410 && c <= 0x042f) c += 32;
    /* Ё sorts after Е. Even keys leave a place between Е and Ж. */
    if (c == 0x0401 || c == 0x0451) return 2 * 0x0435 + 1;
    return 2 * c;
}

static bool query_valid(const char *filter)
{
    if (strnlen(filter, PROGRAM_FILTER_SIZE) == PROGRAM_FILTER_SIZE) return false;
    unsigned length = 0;
    int c;
    while ((c = next_name_character(&filter)) != 0) {
        if (++length > PROGRAM_FILTER_CHARS || c < 32 || c == 127 || c == '/' || c == '\\')
            return false;
    }
    return true;
}

/* Compare at character boundaries with the exact folding used for sorting.
 * No wildcard expansion or directory recursion. */
static bool name_matches(const char *text, const char *filter)
{
    if (!*filter) return true;
    while (*text) {
        const char *a = text, *b = filter;
        while (*a && *b && sort_key(next_name_character(&a)) == sort_key(next_name_character(&b))) {
            if (!*b) return true;
        }
        next_name_character(&text);
    }
    return false;
}

static int name_order(const char *a, const char *b)
{
    for (;;) {
        int first = sort_key(next_name_character(&a));
        int second = sort_key(next_name_character(&b));
        if (first != second || !first) return first - second;
    }
}

static bool component_valid(const char *name)
{
    size_t length = strnlen(name, PROGRAM_NAME_SIZE);
    if (length == 0 || length == PROGRAM_NAME_SIZE || name[0] == '.')
        return false;
    int c;
    while ((c = next_name_character(&name)) != 0) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '_' || c == '-' || c == ' ' ||
              (c >= 0x0410 && c <= 0x044f) || c == 0x0401 || c == 0x0451))
            return false;
    }
    return true;
}

static bool file_name_valid(const char *name)
{
    if (!component_valid(name))
        return false;
    const char *extension = strrchr(name, '.');
    return extension && (!name_order(extension, ".nc") || !name_order(extension, ".ngc") ||
                         !name_order(extension, ".tap") || !name_order(extension, ".gcode"));
}

static bool physical_stat(const char *path, struct stat *info)
{
#ifdef ESP_PLATFORM
    return stat(path, info) == 0;
#else
    return lstat(path, info) == 0;
#endif
}

static bool resolve_directory(const char *root, const char *directory,
                              char path[STORAGE_PATH_SIZE])
{
    size_t length = strlen(root);
    if (length >= STORAGE_PATH_SIZE || strnlen(directory, PROGRAM_DIRECTORY_SIZE) == PROGRAM_DIRECTORY_SIZE)
        return false;
    memcpy(path, root, length + 1);
    while (*directory) {
        size_t count = strcspn(directory, "/");
        if (!count || count >= PROGRAM_NAME_SIZE || length + count + 1 >= STORAGE_PATH_SIZE)
            return false;
        char component[PROGRAM_NAME_SIZE];
        memcpy(component, directory, count);
        component[count] = '\0';
        if (!component_valid(component)) return false;

        path[length++] = '/';
        memcpy(path + length, component, count + 1);
        length += count;
        struct stat info;
        if (!physical_stat(path, &info) || !S_ISDIR(info.st_mode)) return false;
        directory += count;
        if (*directory && !*++directory) return false;
    }
    return true;
}

static int compare_items(const char *a, bool a_directory, const char *b, bool b_directory)
{
    if (a_directory != b_directory) return a_directory ? -1 : 1;
    int order = name_order(a, b);
    return order ? order : strcmp(a, b);
}

static int compare_item(const char *name, bool directory, const program_item *item)
{
    return compare_items(name, directory, item->name, item->directory);
}

static void keep_item(program_result *result, const char *name, bool directory, bool before)
{
    unsigned count = result->list.count;
    program_item *items = result->list.items;
    if (count == PROGRAM_LIST_CAPACITY) {
        if (before) {
            result->list.previous = true;
            if (compare_item(name, directory, &items[0]) < 0) return;
            memmove(items, items + 1, (count - 1) * sizeof(*items));
        } else {
            result->list.next = true;
            if (compare_item(name, directory, &items[count - 1]) > 0) return;
        }
        count--;
    }
    unsigned position = count;
    while (position && compare_item(name, directory, &items[position - 1]) < 0) {
        items[position] = items[position - 1];
        position--;
    }
    items[position].directory = directory;
    strcpy(items[position].name, name);
    result->list.count = count + 1;
}

static program_status list_files(const char *directory, const program_request *request, program_result *result)
{
    bool anchored = request->name[0] != '\0';
    if ((anchored && !(request->anchor_directory ? component_valid(request->name) : file_name_valid(request->name))) ||
        (request->before && !anchored))
        return PROGRAM_FILE_CHANGED;
    if (!query_valid(request->filter)) return PROGRAM_FILE_CHANGED;
    DIR *dir = opendir(directory);
    if (!dir)
        return PROGRAM_READ_ERROR;

    program_status status = PROGRAM_OK;
    unsigned examined = 0;
    for (; examined <= DIR_ENTRY_LIMIT; ++examined) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno)
                status = PROGRAM_READ_ERROR;
            break;
        }
        if (examined == DIR_ENTRY_LIMIT) {
            result->list.truncated = true;
            break;
        }
        bool folder = entry->d_type == DT_DIR;
        if (folder ? !component_valid(entry->d_name) :
                     entry->d_type != DT_REG || !file_name_valid(entry->d_name))
            continue;
        if (!name_matches(entry->d_name, request->filter)) continue;
        if (folder)
            ++result->list.folders;
        else
            ++result->list.programs;
        if (anchored) {
            int order = compare_items(entry->d_name, folder, request->name, request->anchor_directory);
            if (request->before ? order >= 0 : order <= 0) {
                result->list.skipped++;
                if (request->before) result->list.next = true;
                else result->list.previous = true;
                continue;
            }
        }
        keep_item(result, entry->d_name, folder, request->before);
    }
    if (request->before) {
        unsigned total = result->list.folders + result->list.programs;
        result->list.skipped = total - result->list.skipped - result->list.count;
    }
    if (closedir(dir) != 0)
        status = PROGRAM_READ_ERROR;
    return status;
}

/* Use bounded reads in the storage worker. Count physical lines exactly as the
 * preview does: CR, LF and CRLF delimit records, display wraps do not. */
static program_status locate_line(FILE *file, program_cursor *cursor, uint32_t size, bool block)
{
    uint32_t target = cursor->line, line = 1;
    if ((!target && !block) || (block && target > 999999u)) return PROGRAM_LINE_MISSING;
    enum { START, BOM_SECOND, BOM_THIRD, NUMBER, SKIP } state = START;
    uint32_t beginning = 0, value = 0;
    bool digits = false, after_cr = false;
    for (uint32_t pos = 0; pos < size && pos < GCODE_PLOT_BYTES; pos++) {
        int c = fgetc(file);
        if (c == EOF) return PROGRAM_READ_ERROR;
        if (after_cr && c == '\n') {
            after_cr = false;
            beginning = pos + 1;
            continue;
        }
        if (!block && line == target) {
            cursor->offset = pos;
            return PROGRAM_OK;
        }
        if ((c < 32 && c != '\t' && c != '\r' && c != '\n') || c == 127)
            return PROGRAM_NOT_TEXT;
        after_cr = c == '\r';
        if (block) {
            /* Match only an initial N word. A delimiter or actual EOF must
             * prove the number complete, including at the scan boundary. */
            if (!pos && c == 0xef) state = BOM_SECOND;
            else if (state == BOM_SECOND) state = c == 0xbb ? BOM_THIRD : SKIP;
            else if (state == BOM_THIRD) state = c == 0xbf ? START : SKIP;
            else if (state == START) {
                if (c == 'N' || c == 'n') state = NUMBER;
                else if (c != ' ' && c != '\t') state = SKIP;
            } else if (state == NUMBER) {
                if (c >= '0' && c <= '9') {
                    digits = true;
                    value = value * 10u + (unsigned)(c - '0');
                    if (value > target) state = SKIP;
                } else {
                    bool boundary = c == ' ' || c == '\t' || after_cr || c == '\n' ||
                                    c == ';' || c == '(' || (c >= 'A' && c <= 'Z') ||
                                    (c >= 'a' && c <= 'z');
                    if (digits && value == target && boundary) goto found;
                    state = SKIP;
                }
            }
        }
        if (after_cr || c == '\n') {
            line++;
            beginning = pos + 1;
            state = START;
            digits = false;
            value = 0;
        }
    }
    if (size > GCODE_PLOT_BYTES) return PROGRAM_SEARCH_LIMIT;
    if (!block || !digits || state != NUMBER || value != target) return PROGRAM_LINE_MISSING;
found:
    *cursor = (program_cursor){.line = line, .offset = beginning};
    return PROGRAM_OK;
}

/* Store only glyphs in the panel font. Do not feed a re-encoded preview
 * back to the parser. Invalid prefixes cannot consume following ASCII code. */
static int preview_char(FILE *file, int first, bool at_start)
{
    if (first < 128) return first=='\t' ? ' ' : first;
    unsigned remaining = first>=0xc2 && first<=0xdf ? 1 :
                         first>=0xe0 && first<=0xef ? 2 :
                         first>=0xf0 && first<=0xf4 ? 3 : 0;
    if (!remaining) return '?';
    unsigned value = (unsigned)first & (0x3fu >> remaining);
    for (unsigned i = 0; i < remaining; i++) {
        int c = fgetc(file);
        if (c < 0x80 || c > 0xbf) {
            if (c != EOF && ungetc(c, file) == EOF) return EOF;
            return '?';
        }
        value = (value << 6) | ((unsigned)c & 63u);
    }
    if (remaining == 3 || (remaining == 2 && value < 0x800)) return '?';
    if (at_start && value == 0xfeff) return 0; /* UTF-8 BOM at byte zero only. */
    if ((value >= 0x0400 && value <= 0x045f) || value == 0xb0 || value == 0xb1 ||
        value == 0xd7 || value == 0xb7) return (int)value;
    return '?';
}

static program_status read_preview(FILE *file, program_cursor cursor, program_result *result)
{
    if (fseek(file, (long)cursor.offset, SEEK_SET) != 0) return PROGRAM_READ_ERROR;
    result->preview.first = cursor;
    bool wrapped = false;
    for (unsigned row = 0; row < PROGRAM_ROWS; row++) {
        int c = fgetc(file);
        if (c == EOF) break;
        result->preview.line[row] = cursor.line;
        char *text = result->preview.rows[row];
        /* 317 px at 14 px. Conservative glyph advances keep even repeated
         * wide Cyrillic letters inside one visual row, preserving byte cursors. */
        unsigned width = 0;
        bool at_start = !cursor.offset && !row;
        while (c != EOF && c != '\n' && c != '\r') {
            if (c != '\t' && (c < 32 || c == 127)) return PROGRAM_NOT_TEXT;
            unsigned advance = c < 128 ? 14u : 16u;
            if (width + advance > 317u || (size_t)(text-result->preview.rows[row]) + 2 >= PROGRAM_ROW_BYTES) break;
            int cp = preview_char(file, c, at_start);
            at_start = false;
            if (cp == 0) {
                c = fgetc(file);
                continue;
            }
            if (cp == EOF) return PROGRAM_READ_ERROR;
            if (cp >= 128) {
                *text++ = (char)(0xc0 | (cp >> 6));
                *text++ = (char)(0x80 | (cp & 63));
            } else *text++ = (char)cp;
            width += advance;
            c = fgetc(file);
        }
        *text = '\0';
        result->preview.count++;
        wrapped = c != EOF && c != '\r' && c != '\n';
        if (c == '\r') {
            c = fgetc(file);
            if (c != EOF && c != '\n' && ungetc(c, file) == EOF) return PROGRAM_READ_ERROR;
            cursor.line++;
        } else if (c == '\n') cursor.line++;
        else if (c != EOF && ungetc(c, file) == EOF) return PROGRAM_READ_ERROR;
    }
    long offset = ftell(file);
    if (offset < 0 || offset > INT32_MAX) return PROGRAM_READ_ERROR;
    result->preview.next = (program_cursor){.offset = (uint32_t)offset, .line = cursor.line, .continuation = wrapped};
    result->preview.more = fgetc(file) != EOF;
    return ferror(file) ? PROGRAM_READ_ERROR : PROGRAM_OK;
}

static bool file_stamp(const char *path, program_file_stamp *stamp)
{
    struct stat info;
    if (!physical_stat(path, &info) || !S_ISREG(info.st_mode)) return false;
    if (info.st_size < 0 || info.st_size > INT32_MAX) return false;
    *stamp = (program_file_stamp){.size = (uint32_t)info.st_size, .modified = info.st_mtime};
    return true;
}

static bool same_stamp(program_file_stamp a, program_file_stamp b) {
    return a.size == b.size && a.modified == b.modified;
}

static program_status read_program(const char *directory, const program_request *request, program_result *result)
{
    const char *name = request->name;
    if (!file_name_valid(name))
        return PROGRAM_FILE_CHANGED;
    char path[STORAGE_PATH_SIZE];
    int length = snprintf(path, sizeof(path), "%s/%s", directory, name);
    if (length < 0 || (size_t)length >= sizeof(path))
        return PROGRAM_FILE_CHANGED;

    program_file_stamp stamp;
    if (!file_stamp(path, &stamp)) return PROGRAM_FILE_CHANGED;
    bool plot = request->kind == PROGRAM_PLOT;
    program_cursor cursor = request->cursor;
    bool find = request->kind == PROGRAM_FIND_LINE || request->kind == PROGRAM_FIND_BLOCK;
    if (find) {
        if (!same_stamp(stamp, request->stamp)) return PROGRAM_FILE_CHANGED;
    } else if (cursor.line || plot) {
        if (!same_stamp(stamp, request->stamp) || cursor.offset > stamp.size ||
            cursor.line > cursor.offset + 1) return PROGRAM_FILE_CHANGED;
    } else cursor = (program_cursor){.line = 1};
    program_file_stamp original = stamp;
    if (plot && stamp.size > GCODE_PLOT_BYTES) {
        result->plot.status = GCODE_PLOT_LIMIT;
        return PROGRAM_OK;
    }
    FILE *file = fopen(path, "rb");
    if (!file)
        return PROGRAM_READ_ERROR;

    program_status status = PROGRAM_OK;
    if (plot) {
        gcode_plot_read(file, &result->plot);
        if (result->plot.status == GCODE_PLOT_IO) status = PROGRAM_READ_ERROR;
    } else {
        result->preview.stamp = original;
        strcpy(result->preview.name, name);
        if (find) status = locate_line(file, &cursor, stamp.size, request->kind == PROGRAM_FIND_BLOCK);
        if (status == PROGRAM_OK) status = read_preview(file, cursor, result);
    }
    if (fclose(file) != 0) return PROGRAM_READ_ERROR;
    if ((status == PROGRAM_OK || status == PROGRAM_LINE_MISSING || status == PROGRAM_SEARCH_LIMIT) &&
        (!file_stamp(path, &stamp) || !same_stamp(stamp, original)))
        return PROGRAM_FILE_CHANGED;
    return status;
}

void program_read_files(const char *root, const program_request *request, program_result *result)
{
    *result = (program_result){.kind = request->kind};
    char directory[STORAGE_PATH_SIZE];
    if (!resolve_directory(root, request->directory, directory)) {
        result->status = PROGRAM_FILE_CHANGED;
        return;
    }
    result->status = request->kind == PROGRAM_LIST ? list_files(directory, request, result) :
                     read_program(directory, request, result);
}
