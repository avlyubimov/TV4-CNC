#include "program_files.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>

enum { DIR_ENTRY_LIMIT = 256 };

static int name_order(const char *a, const char *b)
{
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
        ++a;
        ++b;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static bool file_name_valid(const char *name)
{
    size_t length = strnlen(name, PROGRAM_NAME_SIZE);
    if (length < 4 || length == PROGRAM_NAME_SIZE || name[0] == '.')
        return false;
    for (size_t i = 0; i < length; i++) {
        char c = name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '_' || c == '-' || c == ' '))
            return false;
    }
    const char *extension = strrchr(name, '.');
    return extension && (!name_order(extension, ".nc") || !name_order(extension, ".ngc") ||
                         !name_order(extension, ".tap") || !name_order(extension, ".gcode"));
}

static int compare_names(const char *a, const char *b)
{
    int order = name_order(a, b);
    return order ? order : strcmp(a, b);
}

static void keep_file(program_result *result, const char *name, bool before)
{
    unsigned count = result->list.count;
    char (*names)[PROGRAM_NAME_SIZE] = result->list.names;
    if (count == PROGRAM_LIST_CAPACITY) {
        if (before) {
            result->list.previous = true;
            if (compare_names(name, names[0]) < 0) return;
            memmove(names, names + 1, (count - 1) * sizeof(*names));
        } else {
            result->list.next = true;
            if (compare_names(name, names[count - 1]) > 0) return;
        }
        count--;
    }
    unsigned position = count;
    while (position && compare_names(name, names[position - 1]) < 0) {
        memcpy(names[position], names[position - 1], sizeof(*names));
        position--;
    }
    strcpy(names[position], name);
    result->list.count = count + 1;
}

static program_status list_files(const char *root, const program_request *request, program_result *result)
{
    bool anchored = request->name[0] != '\0';
    if ((anchored && !file_name_valid(request->name)) || (request->before && !anchored))
        return PROGRAM_FILE_CHANGED;
    DIR *dir = opendir(root);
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
        if (entry->d_type != DT_REG || !file_name_valid(entry->d_name)) continue;
        if (anchored) {
            int order = compare_names(entry->d_name, request->name);
            if (request->before && order >= 0) { result->list.next = true; continue; }
            if (!request->before && order <= 0) { result->list.previous = true; continue; }
        }
        keep_file(result, entry->d_name, request->before);
    }
    if (closedir(dir) != 0)
        status = PROGRAM_READ_ERROR;
    return status;
}

static program_status read_preview(FILE *file, program_cursor cursor, program_result *result)
{
    if (fseek(file, (long)cursor.offset, SEEK_SET) != 0) return PROGRAM_READ_ERROR;
    result->preview.first = cursor;
    for (unsigned row = 0; row < PROGRAM_ROWS; row++) {
        int c = fgetc(file);
        if (c == EOF) break;
        result->preview.line[row] = cursor.line;
        unsigned column = 0;
        while (c != EOF && c != '\n' && c != '\r' && column < PROGRAM_COLUMNS - 1) {
            if (c != '\t' && (c < 32 || c == 127)) return PROGRAM_NOT_TEXT;
            result->preview.rows[row][column++] = c == '\t' ? ' ' : c > 126 ? '?' : (char)c;
            c = fgetc(file);
        }
        result->preview.count++;
        if (c == '\r') {
            c = fgetc(file);
            if (c != EOF && c != '\n' && ungetc(c, file) == EOF) return PROGRAM_READ_ERROR;
            cursor.line++;
        } else if (c == '\n') cursor.line++;
        else if (c != EOF && ungetc(c, file) == EOF) return PROGRAM_READ_ERROR;
    }
    long offset = ftell(file);
    if (offset < 0 || offset > INT32_MAX) return PROGRAM_READ_ERROR;
    result->preview.next = (program_cursor){.offset = (uint32_t)offset, .line = cursor.line};
    result->preview.more = fgetc(file) != EOF;
    return ferror(file) ? PROGRAM_READ_ERROR : PROGRAM_OK;
}

static bool file_stamp(const char *path, program_file_stamp *stamp)
{
    struct stat info;
#ifdef ESP_PLATFORM
    if (stat(path, &info) != 0 || !S_ISREG(info.st_mode)) return false;
#else
    if (lstat(path, &info) != 0 || !S_ISREG(info.st_mode)) return false;
#endif
    if (info.st_size < 0 || info.st_size > INT32_MAX) return false;
    *stamp = (program_file_stamp){.size = (uint32_t)info.st_size, .modified = info.st_mtime};
    return true;
}

static bool same_stamp(program_file_stamp a, program_file_stamp b) {
    return a.size == b.size && a.modified == b.modified;
}

static program_status read_program(const char *root, const program_request *request, program_result *result)
{
    const char *name = request->name;
    if (!file_name_valid(name))
        return PROGRAM_FILE_CHANGED;
    char path[192];
    int length = snprintf(path, sizeof(path), "%s/%s", root, name);
    if (length < 0 || (size_t)length >= sizeof(path))
        return PROGRAM_FILE_CHANGED;

    program_file_stamp stamp;
    if (!file_stamp(path, &stamp)) return PROGRAM_FILE_CHANGED;
    bool plot = request->kind == PROGRAM_PLOT;
    program_cursor cursor = request->cursor;
    if (cursor.line || plot) {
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
        status = read_preview(file, cursor, result);
    }
    if (fclose(file) != 0) return PROGRAM_READ_ERROR;
    if (status == PROGRAM_OK && (!file_stamp(path, &stamp) || !same_stamp(stamp, original)))
        return PROGRAM_FILE_CHANGED;
    return status;
}

void program_read_files(const char *root, const program_request *request, program_result *result)
{
    *result = (program_result){.kind = request->kind};
    result->status = request->kind == PROGRAM_LIST ? list_files(root, request, result) :
                     read_program(root, request, result);
}
