#include "program_files.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>

enum { DIR_ENTRY_LIMIT = 256, PREVIEW_READ_LIMIT = 2048 };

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

static int compare_names(const void *a, const void *b)
{
    int order = name_order(a, b);
    return order ? order : strcmp(a, b);
}

static program_status list_files(const char *root, program_result *result)
{
    DIR *dir = opendir(root);
    if (!dir)
        return PROGRAM_READ_ERROR;

    program_status status = PROGRAM_OK;
    unsigned examined = 0;
    for (; examined < DIR_ENTRY_LIMIT; ++examined) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno)
                status = PROGRAM_READ_ERROR;
            break;
        }
        if (entry->d_type != DT_REG || !file_name_valid(entry->d_name))
            continue;
        if (result->list.count == PROGRAM_LIST_CAPACITY) {
            result->list.more = true;
            break;
        }
        strcpy(result->list.names[result->list.count++], entry->d_name);
    }
    if (examined == DIR_ENTRY_LIMIT)
        result->list.more = true;
    if (closedir(dir) != 0)
        status = PROGRAM_READ_ERROR;
    if (status == PROGRAM_OK)
        qsort(result->list.names, result->list.count, sizeof(result->list.names[0]), compare_names);
    return status;
}

static program_status read_preview(FILE *file, program_result *result)
{
    unsigned consumed = 0, column = 0, row = 0;
    bool long_line = false;
    while (row < PROGRAM_ROWS && consumed < PREVIEW_READ_LIMIT) {
        int c = fgetc(file);
        if (c == EOF)
            break;
        ++consumed;
        if (c == '\r')
            continue;
        if (c == '\n') {
            if (long_line)
                result->preview.rows[row][PROGRAM_COLUMNS - 2] = '>';
            row++;
            column = 0;
            long_line = false;
            continue;
        }
        if (c != '\t' && (c < 32 || c == 127))
            return PROGRAM_NOT_TEXT;
        if (column < PROGRAM_COLUMNS - 1)
            result->preview.rows[row][column++] = c == '\t' ? ' ' : c > 126 ? '?' : (char)c;
        else
            long_line = true;
    }
    if (ferror(file))
        return PROGRAM_READ_ERROR;
    if (column > 0 && row < PROGRAM_ROWS) {
        if (long_line || consumed == PREVIEW_READ_LIMIT)
            result->preview.rows[row][column - 1] = '>';
        ++row;
    }
    result->preview.count = row;
    result->preview.more = !feof(file) && fgetc(file) != EOF;
    return ferror(file) ? PROGRAM_READ_ERROR : PROGRAM_OK;
}

static program_status preview_file(const char *root, const char *name, program_result *result)
{
    if (!file_name_valid(name))
        return PROGRAM_FILE_CHANGED;
    char path[192];
    int length = snprintf(path, sizeof(path), "%s/%s", root, name);
    if (length < 0 || (size_t)length >= sizeof(path))
        return PROGRAM_FILE_CHANGED;

    struct stat info;
#ifdef ESP_PLATFORM
    if (stat(path, &info) != 0 || !S_ISREG(info.st_mode))
#else
    if (lstat(path, &info) != 0 || !S_ISREG(info.st_mode))
#endif
        return PROGRAM_FILE_CHANGED;
    FILE *file = fopen(path, "rb");
    if (!file)
        return PROGRAM_READ_ERROR;

    strcpy(result->preview.name, name);
    program_status status = read_preview(file, result);
    return fclose(file) == 0 ? status : PROGRAM_READ_ERROR;
}

void program_read_files(const char *root, const program_request *request, program_result *result)
{
    *result = (program_result){.kind = request->kind};
    result->status = request->kind == PROGRAM_LIST ? list_files(root, result) :
                     preview_file(root, request->name, result);
}
