#define _POSIX_C_SOURCE 200809L

#include "storage.h"

#include "app.h"
#include "storage_platform.h"

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STORAGE_LINE_CAPACITY 2048U
#define STORAGE_FIELD_LIMIT 10U

typedef struct {
    int list_id;
    int video_id;
} PendingItem;

static int string_is_valid(const char *text, size_t capacity)
{
    return text != NULL && text[0] != '\0' &&
           memchr(text, '\0', capacity) != NULL;
}

static int video_is_valid_for_storage(const Video *video)
{
    if (video == NULL || video->id <= 0 ||
        !string_is_valid(video->title, sizeof video->title) ||
        !string_is_valid(video->category, sizeof video->category) ||
        (video->type != VIDEO_FILM && video->type != VIDEO_SERIES) ||
        video->duration_minutes <= 0 || !isfinite(video->rating_total) ||
        video->user_rating < 0 || video->user_rating > 5) {
        return 0;
    }
    if (video->rating_count == 0U) {
        return video->rating_total == 0.0 && video->user_rating == 0;
    }
    return video->rating_total >= (double)video->rating_count &&
           video->rating_total <= 5.0 * (double)video->rating_count;
}

static int app_state_is_valid(const AppState *app)
{
    size_t i;
    size_t j;
    int max_video_id = 0;
    int max_watchlist_id = 0;
    if (app == NULL || app->user.id <= 0 ||
        !string_is_valid(app->user.username, sizeof app->user.username) ||
        app->next_video_id <= 0 ||
        app->catalog.count > app->catalog.capacity ||
        (app->catalog.count > 0U && app->catalog.items == NULL) ||
        app->user.watchlists.count > app->user.watchlists.capacity ||
        (app->user.watchlists.count > 0U &&
         app->user.watchlists.items == NULL) ||
        app->user.history.count > app->user.history.capacity ||
        (app->user.history.count > 0U && app->user.history.items == NULL) ||
        app->user.watchlists.next_id <= 0) {
        return 0;
    }

    for (i = 0U; i < app->catalog.count; ++i) {
        const Video *video = &app->catalog.items[i];
        if (!video_is_valid_for_storage(video)) {
            return 0;
        }
        if (video->id > max_video_id) {
            max_video_id = video->id;
        }
        for (j = i + 1U; j < app->catalog.count; ++j) {
            if (app->catalog.items[j].id == video->id) {
                return 0;
            }
        }
    }
    if (app->next_video_id <= max_video_id) {
        return 0;
    }

    for (i = 0U; i < app->user.watchlists.count; ++i) {
        const Watchlist *list = &app->user.watchlists.items[i];
        if (list->id <= 0 || !string_is_valid(list->name, sizeof list->name) ||
            list->count > list->capacity ||
            (list->count > 0U && list->video_ids == NULL)) {
            return 0;
        }
        if (list->id > max_watchlist_id) {
            max_watchlist_id = list->id;
        }
        for (j = i + 1U; j < app->user.watchlists.count; ++j) {
            if (app->user.watchlists.items[j].id == list->id) {
                return 0;
            }
        }
        for (j = 0U; j < list->count; ++j) {
            size_t k;
            if (list->video_ids[j] <= 0 ||
                catalog_find_by_id(&app->catalog, list->video_ids[j]) == NULL) {
                return 0;
            }
            for (k = j + 1U; k < list->count; ++k) {
                if (list->video_ids[k] == list->video_ids[j]) {
                    return 0;
                }
            }
        }
    }
    if (app->user.watchlists.next_id <= max_watchlist_id) {
        return 0;
    }

    for (i = 0U; i < app->user.history.count; ++i) {
        const HistoryEntry *entry = &app->user.history.items[i];
        if (entry->video_id <= 0 || entry->watched_at < 0 ||
            catalog_find_by_id(&app->catalog, entry->video_id) == NULL) {
            return 0;
        }
    }

    if (app->playback.status == PLAYBACK_STOPPED) {
        return app->playback.video_id == 0 &&
               app->playback.progress_minutes == 0;
    }
    if (app->playback.status == PLAYBACK_PLAYING) {
        const Video *video = catalog_find_by_id(&app->catalog,
                                                app->playback.video_id);
        return video != NULL && app->playback.progress_minutes >= 0 &&
               app->playback.progress_minutes <= video->duration_minutes;
    }
    return 0;
}

static int write_escaped(FILE *stream, const char *text)
{
    const unsigned char *cursor = (const unsigned char *)text;
    while (*cursor != '\0') {
        const char *escape = NULL;
        switch (*cursor) {
        case '\\': escape = "\\\\"; break;
        case '|':  escape = "\\|"; break;
        case '\n': escape = "\\n"; break;
        case '\r': escape = "\\r"; break;
        case '\t': escape = "\\t"; break;
        default:
            if (fputc((int)*cursor, stream) == EOF) {
                return 0;
            }
            ++cursor;
            continue;
        }
        if (fputs(escape, stream) == EOF) {
            return 0;
        }
        ++cursor;
    }
    return 1;
}

static int write_state(FILE *stream, const AppState *app)
{
    size_t i;
    size_t j;
    if (fprintf(stream, "CINEFLOW|2\nUSER|%d|", app->user.id) < 0 ||
        !write_escaped(stream, app->user.username) ||
        fprintf(stream, "\nMETA|%d|%d\n", app->next_video_id,
                app->user.watchlists.next_id) < 0) {
        return 0;
    }
    for (i = 0U; i < app->catalog.count; ++i) {
        const Video *video = &app->catalog.items[i];
        if (fprintf(stream, "VIDEO|%d|%d|%d|%a|%u|%d|", video->id,
                    (int)video->type, video->duration_minutes,
                    video->rating_total, video->rating_count,
                    video->user_rating) < 0 ||
            !write_escaped(stream, video->title) || fputc('|', stream) == EOF ||
            !write_escaped(stream, video->category) || fputc('\n', stream) == EOF) {
            return 0;
        }
        if (fprintf(stream, "PROGRESS|%d|%d|%lld\n", video->id,
                    video->resume_seconds, video->last_played) < 0 ||
            fprintf(stream, "INFO|%d|%d|", video->id, video->year) < 0 ||
            !write_escaped(stream, video->description) ||
            fputc('\n', stream) == EOF) {
            return 0;
        }
    }
    for (i = 0U; i < app->user.watchlists.count; ++i) {
        const Watchlist *list = &app->user.watchlists.items[i];
        if (fprintf(stream, "WATCHLIST|%d|", list->id) < 0 ||
            !write_escaped(stream, list->name) || fputc('\n', stream) == EOF) {
            return 0;
        }
        for (j = 0U; j < list->count; ++j) {
            if (fprintf(stream, "ITEM|%d|%d\n", list->id,
                        list->video_ids[j]) < 0) {
                return 0;
            }
        }
    }
    for (i = 0U; i < app->user.history.count; ++i) {
        if (fprintf(stream, "HISTORY|%d|%lld\n",
                    app->user.history.items[i].video_id,
                    app->user.history.items[i].watched_at) < 0) {
            return 0;
        }
    }
    return !ferror(stream);
}

static int split_fields(char *line, char **fields, size_t max_fields,
                        size_t *field_count)
{
    size_t count = 1U;
    char *cursor;
    fields[0] = line;
    for (cursor = line; *cursor != '\0'; ++cursor) {
        if (*cursor == '\\') {
            if (cursor[1] == '\0') {
                return 0;
            }
            ++cursor;
        } else if (*cursor == '|') {
            if (count >= max_fields) {
                return 0;
            }
            *cursor = '\0';
            fields[count++] = cursor + 1;
        }
    }
    *field_count = count;
    return 1;
}

static int unescape_field(const char *source, char *destination,
                          size_t destination_capacity)
{
    size_t out = 0U;
    size_t i;
    for (i = 0U; source[i] != '\0'; ++i) {
        unsigned char value = (unsigned char)source[i];
        if (value == (unsigned char)'\\') {
            ++i;
            switch (source[i]) {
            case '\\': value = (unsigned char)'\\'; break;
            case '|': value = (unsigned char)'|'; break;
            case 'n': value = (unsigned char)'\n'; break;
            case 'r': value = (unsigned char)'\r'; break;
            case 't': value = (unsigned char)'\t'; break;
            default: return 0;
            }
        } else if (value < 0x20U) {
            return 0;
        }
        if (out + 1U >= destination_capacity) {
            return 0;
        }
        destination[out++] = (char)value;
    }
    if (out == 0U) {
        return 0;
    }
    destination[out] = '\0';
    return 1;
}

static int parse_long(const char *text, long min_value, long max_value,
                      long *value)
{
    char *end;
    long parsed;
    if (text == NULL || text[0] == '\0') {
        return 0;
    }
    if (!((text[0] >= '0' && text[0] <= '9') || text[0] == '-' ||
          text[0] == '+')) {
        return 0;
    }
    errno = 0;
    parsed = strtol(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0' ||
        parsed < min_value || parsed > max_value) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int parse_unsigned(const char *text, unsigned int *value)
{
    char *end;
    unsigned long parsed;
    if (text == NULL || text[0] == '\0' || text[0] == '-') {
        return 0;
    }
    errno = 0;
    parsed = strtoul(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0' ||
        parsed > UINT_MAX) {
        return 0;
    }
    *value = (unsigned int)parsed;
    return 1;
}

static int parse_nonnegative_ll(const char *text, long long *value)
{
    char *end;
    long long parsed;
    if (text == NULL || text[0] == '\0' || text[0] == '-') {
        return 0;
    }
    errno = 0;
    parsed = strtoll(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0' || parsed < 0) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int parse_double_value(const char *text, double *value)
{
    char *end;
    double parsed;
    if (text == NULL || text[0] == '\0') {
        return 0;
    }
    errno = 0;
    parsed = strtod(text, &end);
    if (errno == ERANGE || end == text || *end != '\0' || !isfinite(parsed)) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static Status append_pending_item(PendingItem **items, size_t *count,
                                  size_t *capacity, int list_id, int video_id)
{
    PendingItem *new_items;
    size_t new_capacity;
    if (*count == *capacity) {
        if (*capacity == 0U) {
            new_capacity = 8U;
        } else if (*capacity > (size_t)-1 / 2U) {
            return STATUS_NO_MEMORY;
        } else {
            new_capacity = *capacity * 2U;
        }
        if (new_capacity > (size_t)-1 / sizeof **items) {
            return STATUS_NO_MEMORY;
        }
        new_items = realloc(*items, new_capacity * sizeof **items);
        if (new_items == NULL) {
            return STATUS_NO_MEMORY;
        }
        *items = new_items;
        *capacity = new_capacity;
    }
    (*items)[*count].list_id = list_id;
    (*items)[*count].video_id = video_id;
    ++*count;
    return STATUS_OK;
}

/* Read a complete text record and reject embedded NULs or overlong lines. */
static int read_record_line(FILE *stream, char *line, size_t capacity,
                            size_t *length)
{
    size_t used = 0U;
    int ch;
    while ((ch = fgetc(stream)) != EOF) {
        if (ch == '\0') {
            return -2;
        }
        if (ch == '\n') {
            line[used] = '\0';
            *length = used;
            return 1;
        }
        if (used + 1U >= capacity) {
            return -2;
        }
        line[used++] = (char)ch;
    }
    if (ferror(stream)) {
        return -1;
    }
    if (used == 0U) {
        return 0;
    }
    line[used] = '\0';
    *length = used;
    return 1;
}

static Status parse_record(AppState *app, char **fields, size_t count,
                           int *have_user, int *have_meta,
                           int *max_video_id, int *max_watchlist_id,
                           PendingItem **pending, size_t *pending_count,
                           size_t *pending_capacity)
{
    long a;
    long b;
    long c;
    long d;
    if (strcmp(fields[0], "USER") == 0) {
        char username[sizeof app->user.username];
        if (count != 3U || *have_user ||
            !parse_long(fields[1], 1L, INT_MAX, &a) ||
            !unescape_field(fields[2], username, sizeof username)) {
            return STATUS_CORRUPT_DATA;
        }
        app->user.id = (int)a;
        memcpy(app->user.username, username, strlen(username) + 1U);
        *have_user = 1;
        return STATUS_OK;
    }
    if (strcmp(fields[0], "META") == 0) {
        if (count != 3U || *have_meta ||
            !parse_long(fields[1], 1L, INT_MAX, &a) ||
            !parse_long(fields[2], 1L, INT_MAX, &b)) {
            return STATUS_CORRUPT_DATA;
        }
        app->next_video_id = (int)a;
        app->user.watchlists.next_id = (int)b;
        *have_meta = 1;
        return STATUS_OK;
    }
    if (strcmp(fields[0], "VIDEO") == 0) {
        Video video;
        Status status;
        memset(&video, 0, sizeof video);
        if (count != 9U ||
            !parse_long(fields[1], 1L, INT_MAX, &a) ||
            !parse_long(fields[2], VIDEO_FILM, VIDEO_SERIES, &b) ||
            !parse_long(fields[3], 1L, INT_MAX, &c) ||
            !parse_double_value(fields[4], &video.rating_total) ||
            !parse_unsigned(fields[5], &video.rating_count) ||
            !parse_long(fields[6], 0L, 5L, &d) ||
            !unescape_field(fields[7], video.title, sizeof video.title) ||
            !unescape_field(fields[8], video.category,
                            sizeof video.category)) {
            return STATUS_CORRUPT_DATA;
        }
        video.id = (int)a;
        video.type = (VideoType)b;
        video.duration_minutes = (int)c;
        video.user_rating = (int)d;
        status = catalog_add(&app->catalog, &video);
        if (status == STATUS_NO_MEMORY) {
            return status;
        }
        if (status != STATUS_OK) {
            return STATUS_CORRUPT_DATA;
        }
        if (video.id > *max_video_id) {
            *max_video_id = video.id;
        }
        return STATUS_OK;
    }
    if (strcmp(fields[0], "PROGRESS") == 0) {
        Video *video;
        long long played;
        if (count != 4U || !parse_long(fields[1], 1L, INT_MAX, &a) ||
            !parse_long(fields[2], -1L, INT_MAX, &b) ||
            !parse_nonnegative_ll(fields[3], &played) ||
            (video = catalog_find_by_id_mut(&app->catalog, (int)a)) == NULL) {
            return STATUS_CORRUPT_DATA;
        }
        video->resume_seconds = (int)b;
        video->last_played = played;
        return STATUS_OK;
    }
    if (strcmp(fields[0], "INFO") == 0) {
        Video *video;
        if (count != 4U || !parse_long(fields[1], 1L, INT_MAX, &a) ||
            !parse_long(fields[2], 0L, 9999L, &b) ||
            (video = catalog_find_by_id_mut(&app->catalog, (int)a)) == NULL ||
            (fields[3][0] != '\0' &&
             !unescape_field(fields[3], video->description,
                             sizeof video->description))) {
            return STATUS_CORRUPT_DATA;
        }
        video->year = (int)b;
        return STATUS_OK;
    }
    if (strcmp(fields[0], "WATCHLIST") == 0) {
        char name[101];
        size_t i;
        int generated_id;
        Status status;
        if (count != 3U || !parse_long(fields[1], 1L, INT_MAX, &a) ||
            a == INT_MAX || !unescape_field(fields[2], name, sizeof name)) {
            return STATUS_CORRUPT_DATA;
        }
        for (i = 0U; i < app->user.watchlists.count; ++i) {
            if (app->user.watchlists.items[i].id == (int)a) {
                return STATUS_CORRUPT_DATA;
            }
        }
        status = watchlist_create(&app->user.watchlists, name, &generated_id);
        if (status == STATUS_NO_MEMORY) {
            return status;
        }
        if (status != STATUS_OK) {
            return STATUS_CORRUPT_DATA;
        }
        app->user.watchlists.items[app->user.watchlists.count - 1U].id = (int)a;
        if ((int)a > *max_watchlist_id) {
            *max_watchlist_id = (int)a;
        }
        return STATUS_OK;
    }
    if (strcmp(fields[0], "ITEM") == 0) {
        Status status;
        if (count != 3U || !parse_long(fields[1], 1L, INT_MAX, &a) ||
            !parse_long(fields[2], 1L, INT_MAX, &b)) {
            return STATUS_CORRUPT_DATA;
        }
        status = append_pending_item(pending, pending_count, pending_capacity,
                                     (int)a, (int)b);
        return status;
    }
    if (strcmp(fields[0], "HISTORY") == 0) {
        long long watched_at;
        Status status;
        if (count != 3U || !parse_long(fields[1], 1L, INT_MAX, &a) ||
            !parse_nonnegative_ll(fields[2], &watched_at)) {
            return STATUS_CORRUPT_DATA;
        }
        status = history_add(&app->user.history, (int)a, watched_at);
        return status == STATUS_INVALID ? STATUS_CORRUPT_DATA : status;
    }
    return STATUS_CORRUPT_DATA;
}

static Status load_stream(FILE *stream, AppState *candidate)
{
    char line[STORAGE_LINE_CAPACITY];
    int have_header = 0;
    int have_user = 0;
    int have_meta = 0;
    int max_video_id = 0;
    int max_watchlist_id = 0;
    PendingItem *pending = NULL;
    size_t pending_count = 0U;
    size_t pending_capacity = 0U;
    Status result = STATUS_OK;
    for (;;) {
        int read_status;
        size_t length = 0U;
        char *fields[STORAGE_FIELD_LIMIT];
        size_t field_count = 0U;
        read_status = read_record_line(stream, line, sizeof line, &length);
        if (read_status == 0) {
            break;
        }
        if (read_status == -1) {
            result = STATUS_IO_ERROR;
            break;
        }
        if (read_status == -2) {
            result = STATUS_CORRUPT_DATA;
            break;
        }
        line[length] = '\0';
        if (length > 0U && line[length - 1U] == '\r') {
            line[--length] = '\0';
        }
        if (!have_header) {
            if (strcmp(line, "CINEFLOW|1") != 0 &&
                strcmp(line, "CINEFLOW|2") != 0) {
                result = STATUS_CORRUPT_DATA;
                break;
            }
            have_header = 1;
            continue;
        }
        if (!split_fields(line, fields, STORAGE_FIELD_LIMIT, &field_count)) {
            result = STATUS_CORRUPT_DATA;
            break;
        }
        result = parse_record(candidate, fields, field_count, &have_user,
                              &have_meta, &max_video_id, &max_watchlist_id,
                              &pending, &pending_count, &pending_capacity);
        if (result != STATUS_OK) {
            break;
        }
    }
    if (result == STATUS_OK && ferror(stream)) {
        result = STATUS_IO_ERROR;
    }
    if (result == STATUS_OK && (!have_header || !have_user || !have_meta ||
        candidate->next_video_id <= max_video_id ||
        candidate->user.watchlists.next_id <= max_watchlist_id)) {
        result = STATUS_CORRUPT_DATA;
    }
    if (result == STATUS_OK) {
        size_t i;
        for (i = 0U; i < pending_count; ++i) {
            Watchlist *list = watchlist_find_by_id(
                &candidate->user.watchlists, pending[i].list_id);
            if (list == NULL || catalog_find_by_id(&candidate->catalog,
                                                   pending[i].video_id) == NULL) {
                result = STATUS_CORRUPT_DATA;
                break;
            }
            result = watchlist_add_video(list, pending[i].video_id);
            if (result == STATUS_DUPLICATE || result == STATUS_INVALID) {
                result = STATUS_CORRUPT_DATA;
                break;
            }
            if (result != STATUS_OK) {
                break;
            }
        }
    }
    if (result == STATUS_OK && !app_state_is_valid(candidate)) {
        result = STATUS_CORRUPT_DATA;
    }
    free(pending);
    return result;
}

Status storage_load(const char *path, AppState *app)
{
    FILE *stream;
    AppState candidate;
    AppState previous;
    Status status;
    if (path == NULL || path[0] == '\0' || app == NULL) {
        return STATUS_INVALID;
    }
    if (app_init(&candidate) != STATUS_OK) {
        return STATUS_INVALID;
    }
    stream = fopen(path, "rb");
    if (stream == NULL) {
        int open_error = errno;
        app_free(&candidate);
        errno = open_error;
        return STATUS_IO_ERROR;
    }
    status = load_stream(stream, &candidate);
    if (fclose(stream) != 0 && status == STATUS_OK) {
        status = STATUS_IO_ERROR;
    }
    if (status != STATUS_OK) {
        app_free(&candidate);
        return status;
    }

    previous = *app;
    *app = candidate;
    app_free(&previous);
    return STATUS_OK;
}

Status storage_save(const char *path, const AppState *app)
{
    size_t path_length;
    char *temp_path;
    FILE *stream = NULL;
    int write_ok;
    int sync_ok;
    int close_ok;
    Status result = STATUS_IO_ERROR;
    if (path == NULL || path[0] == '\0' || app == NULL) {
        return STATUS_INVALID;
    }
    if (!app_state_is_valid(app)) {
        return STATUS_INVALID;
    }
    path_length = strlen(path);
    if (path_length > (size_t)-1 - 64U) {
        return STATUS_NO_MEMORY;
    }
    temp_path = malloc(path_length + 64U);
    if (temp_path == NULL) {
        return STATUS_NO_MEMORY;
    }
    if (!storage_platform_create_temp(path, temp_path, path_length + 64U,
                                      &stream)) {
        free(temp_path);
        return STATUS_IO_ERROR;
    }
    write_ok = write_state(stream, app);
    sync_ok = write_ok && storage_platform_sync_file(stream);
    close_ok = fclose(stream) == 0;
    if (write_ok && sync_ok && close_ok) {
        if (storage_platform_replace(temp_path, path)) {
            result = STATUS_OK;
        }
    }
    if (result != STATUS_OK) {
        storage_platform_remove(temp_path);
    }
    free(temp_path);
    return result;
}

Status app_load(AppState *app, const char *path)
{
    return storage_load(path, app);
}

Status app_save(const AppState *app, const char *path)
{
    return storage_save(path, app);
}
