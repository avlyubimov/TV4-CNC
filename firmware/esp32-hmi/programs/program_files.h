#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "gcode_plot.h"

enum {
    PROGRAM_LIST_CAPACITY = 4, PROGRAM_NAME_SIZE = 64, PROGRAM_DIRECTORY_SIZE = 128,
    PROGRAM_ROWS = 10, PROGRAM_COLUMNS = 23, PROGRAM_FILTER_CHARS = 12,
    PROGRAM_FILTER_SIZE = PROGRAM_FILTER_CHARS * 2 + 1,
    PROGRAM_ROW_BYTES = 2 * (PROGRAM_COLUMNS - 1) + 1, /* UTF-8 Cyrillic */
};

typedef struct {
    char name[PROGRAM_NAME_SIZE];
    bool directory;
} program_item;
typedef enum {
    PROGRAM_LIST, PROGRAM_PREVIEW, PROGRAM_PLOT, PROGRAM_FIND_LINE, PROGRAM_FIND_BLOCK,
} program_request_kind;
typedef struct {
    uint32_t offset;
    uint32_t line;
    bool continuation; /* Page starts inside a wrapped physical line. */
} program_cursor;
typedef struct {
    uint32_t size;
    int64_t modified;
} program_file_stamp;
typedef struct {
    program_request_kind kind;
    /* File name for preview or an exclusive boundary for directory paging. */
    char name[PROGRAM_NAME_SIZE];
    bool before;
    bool anchor_directory;
    /* Substring to compare against each eligible entry. Never a path. */
    char filter[PROGRAM_FILTER_SIZE];
    /* Canonical path relative to the card root. Empty means the root. */
    char directory[PROGRAM_DIRECTORY_SIZE];
    /* A zero line opens a file. A known cursor requires the original stamp. */
    /* FIND uses cursor.line as physical line or N word and ignores the byte offset. */
    program_cursor cursor;
    program_file_stamp stamp;
} program_request;
typedef enum {
    PROGRAM_OK, PROGRAM_UNAVAILABLE, PROGRAM_CARD_ERROR, PROGRAM_READ_ERROR,
    PROGRAM_FILE_CHANGED, PROGRAM_NOT_TEXT, PROGRAM_RESTART_REQUIRED,
    PROGRAM_LINE_MISSING, PROGRAM_SEARCH_LIMIT,
} program_status;
typedef struct {
    program_status status;
    program_request_kind kind;
    union {
        struct {
            unsigned count;
            /* Counts across all pages of this directory, within DIR_ENTRY_LIMIT. */
            unsigned folders, programs, skipped; /* Matching entries before the displayed page. */
            uint64_t card_bytes; /* Physical capacity from CSD, zero when unavailable. */
            bool previous, next, truncated;
            program_item items[PROGRAM_LIST_CAPACITY];
        } list;
        struct {
            char name[PROGRAM_NAME_SIZE];
            unsigned count;
            bool more;
            program_cursor first, next;
            program_file_stamp stamp;
            uint32_t line[PROGRAM_ROWS];
            char rows[PROGRAM_ROWS][PROGRAM_ROW_BYTES];
        } preview;
        gcode_plot plot;
    };
} program_result;

/* Read a mounted volume without modifying it. Results are for display. */
void program_read_files(const char *root, const program_request *request, program_result *result);
