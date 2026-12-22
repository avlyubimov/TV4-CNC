#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { PROGRAM_LIST_CAPACITY = 8, PROGRAM_NAME_SIZE = 64, PROGRAM_ROWS = 10, PROGRAM_COLUMNS = 64 };
typedef enum {
    PROGRAM_LIST, PROGRAM_PREVIEW,
} program_request_kind;
typedef struct {
    program_request_kind kind;
    char name[PROGRAM_NAME_SIZE];
} program_request;
typedef enum {
    PROGRAM_OK, PROGRAM_UNAVAILABLE, PROGRAM_CARD_ERROR, PROGRAM_READ_ERROR,
    PROGRAM_FILE_CHANGED, PROGRAM_NOT_TEXT, PROGRAM_RESTART_REQUIRED,
} program_status;
typedef struct {
    program_status status;
    program_request_kind kind;
    union {
        struct {
            unsigned count;
            bool more;
            char names[PROGRAM_LIST_CAPACITY][PROGRAM_NAME_SIZE];
        } list;
        struct {
            char name[PROGRAM_NAME_SIZE];
            unsigned count;
            bool more;
            char rows[PROGRAM_ROWS][PROGRAM_COLUMNS];
        } preview;
    };
} program_result;

/* Read only the root of a mounted volume. No file writes or command decoding. */
void program_read_files(const char *root, const program_request *request, program_result *result);
