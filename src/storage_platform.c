#define _POSIX_C_SOURCE 200809L

#include "storage_platform.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <sys/stat.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

int storage_platform_create_temp(const char *target, char *temp_path,
                                 size_t temp_path_capacity, FILE **stream)
{
    unsigned int attempt;
    if (target == NULL || temp_path == NULL || stream == NULL) {
        return 0;
    }
    *stream = NULL;
    for (attempt = 0U; attempt < 128U; ++attempt) {
        int descriptor;
        int written;
#ifdef _WIN32
        long process_id = (long)_getpid();
#else
        long process_id = (long)getpid();
#endif
        written = snprintf(temp_path, temp_path_capacity, "%s.tmp.%ld.%u",
                           target, process_id, attempt);
        if (written < 0 || (size_t)written >= temp_path_capacity) {
            errno = ENAMETOOLONG;
            return 0;
        }
#ifdef _WIN32
        descriptor = _open(temp_path, _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY,
                           _S_IREAD | _S_IWRITE);
#else
        descriptor = open(temp_path, O_CREAT | O_EXCL | O_WRONLY, 0600);
#endif
        if (descriptor < 0) {
            if (errno == EEXIST) {
                continue;
            }
            return 0;
        }
#ifdef _WIN32
        *stream = _fdopen(descriptor, "wb");
#else
        *stream = fdopen(descriptor, "wb");
#endif
        if (*stream == NULL) {
#ifdef _WIN32
            _close(descriptor);
#else
            close(descriptor);
#endif
            remove(temp_path);
            return 0;
        }
        return 1;
    }
    errno = EEXIST;
    return 0;
}

int storage_platform_sync_file(FILE *stream)
{
    if (stream == NULL || fflush(stream) != 0) {
        return 0;
    }
#ifdef _WIN32
    return _commit(_fileno(stream)) == 0;
#else
    return fsync(fileno(stream)) == 0;
#endif
}

int storage_platform_replace(const char *temp_path, const char *target_path)
{
    if (temp_path == NULL || target_path == NULL) {
        return 0;
    }
#ifdef _WIN32
    return MoveFileExA(temp_path, target_path,
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    if (rename(temp_path, target_path) != 0) {
        return 0;
    }
    /* The rename already committed. Directory sync is best-effort because
       reporting failure now could not restore the old target atomically. */
    {
        const char *slash = strrchr(target_path, '/');
        char *directory;
        size_t length;
        int descriptor;
        if (slash == NULL) {
            directory = (char *)".";
        } else if (slash == target_path) {
            directory = (char *)"/";
        } else {
            length = (size_t)(slash - target_path);
            directory = malloc(length + 1U);
            if (directory != NULL) {
                memcpy(directory, target_path, length);
                directory[length] = '\0';
            }
        }
        if (directory != NULL) {
            descriptor = open(directory, O_RDONLY);
            if (descriptor >= 0) {
                (void)fsync(descriptor);
                (void)close(descriptor);
            }
            if (slash != NULL && slash != target_path) {
                free(directory);
            }
        }
    }
    return 1;
#endif
}

void storage_platform_remove(const char *path)
{
    if (path != NULL) {
        (void)remove(path);
    }
}
