#ifndef CINEFLOW_COMMON_H
#define CINEFLOW_COMMON_H

#include <stddef.h>

typedef enum {
    STATUS_OK,
    STATUS_NOT_FOUND,
    STATUS_INVALID,
    STATUS_DUPLICATE,
    STATUS_BUSY,
    STATUS_NO_MEMORY,
    STATUS_IO_ERROR,
    STATUS_CORRUPT_DATA
} Status;

#endif
