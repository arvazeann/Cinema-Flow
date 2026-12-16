#include "video.h"

#include <limits.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int video_is_valid(const Video *video)
{
    if (video == NULL || video->id <= 0 ||
        memchr(video->title, '\0', sizeof video->title) == NULL ||
        memchr(video->category, '\0', sizeof video->category) == NULL ||
        video->title[0] == '\0' || video->category[0] == '\0' ||
        (video->type != VIDEO_FILM && video->type != VIDEO_SERIES) ||
        video->duration_minutes <= 0 || !isfinite(video->rating_total) ||
        video->user_rating < 0 || video->user_rating > 5) {
        return 0;
    }

    if (video->rating_count == 0U) {
        return video->rating_total == 0.0 && video->user_rating == 0;
    }

    if (video->rating_total < (double)video->rating_count ||
        video->rating_total > 5.0 * (double)video->rating_count) {
        return 0;
    }
    return video->user_rating == 0 || video->user_rating <= 5;
}

static Status catalog_reserve(VideoCatalog *catalog, size_t needed)
{
    size_t new_capacity;
    Video *new_items;

    if (needed <= catalog->capacity) {
        return STATUS_OK;
    }
    if (needed > (size_t)-1 / sizeof *catalog->items) {
        return STATUS_NO_MEMORY;
    }

    new_capacity = catalog->capacity == 0U ? 4U : catalog->capacity;
    while (new_capacity < needed) {
        if (new_capacity > (size_t)-1 / 2U) {
            new_capacity = needed;
            break;
        }
        new_capacity *= 2U;
    }
    if (new_capacity > (size_t)-1 / sizeof *catalog->items) {
        return STATUS_NO_MEMORY;
    }

    /* Keep the old allocation intact if realloc fails. */
    new_items = realloc(catalog->items, new_capacity * sizeof *catalog->items);
    if (new_items == NULL) {
        return STATUS_NO_MEMORY;
    }
    catalog->items = new_items;
    catalog->capacity = new_capacity;
    return STATUS_OK;
}

const Video *catalog_find_by_id(const VideoCatalog *catalog, int id)
{
    size_t i;
    if (catalog == NULL || id <= 0 ||
        (catalog->count > 0U && catalog->items == NULL) ||
        catalog->count > catalog->capacity) {
        return NULL;
    }
    for (i = 0U; i < catalog->count; ++i) {
        if (catalog->items[i].id == id) {
            return &catalog->items[i];
        }
    }
    return NULL;
}

Video *catalog_find_by_id_mut(VideoCatalog *catalog, int id)
{
    return (Video *)catalog_find_by_id(catalog, id);
}

Status catalog_add(VideoCatalog *catalog, const Video *video)
{
    Status status;
    if (catalog == NULL || video == NULL ||
        (catalog->count > 0U && catalog->items == NULL) ||
        catalog->count > catalog->capacity || !video_is_valid(video)) {
        return STATUS_INVALID;
    }
    if (catalog_find_by_id(catalog, video->id) != NULL) {
        return STATUS_DUPLICATE;
    }
    if (catalog->count == (size_t)-1) {
        return STATUS_NO_MEMORY;
    }
    status = catalog_reserve(catalog, catalog->count + 1U);
    if (status != STATUS_OK) {
        return status;
    }
    catalog->items[catalog->count++] = *video;
    return STATUS_OK;
}

Status catalog_update(VideoCatalog *catalog, int id, const Video *updated)
{
    Video replacement;
    Video *current;
    if (catalog == NULL || updated == NULL || id <= 0 ||
        updated->id != id || !video_is_valid(updated) ||
        (catalog->count > 0U && catalog->items == NULL) ||
        catalog->count > catalog->capacity) {
        return STATUS_INVALID;
    }
    current = catalog_find_by_id_mut(catalog, id);
    if (current == NULL) {
        return STATUS_NOT_FOUND;
    }
    replacement = *updated;
    if (replacement.resume_seconds > 0 &&
        replacement.resume_seconds / 60 >= replacement.duration_minutes) {
        replacement.resume_seconds = 0;
    }
    *current = replacement;
    return STATUS_OK;
}

Status catalog_remove(VideoCatalog *catalog, int id)
{
    size_t i;
    if (catalog == NULL || id <= 0 ||
        (catalog->count > 0U && catalog->items == NULL) ||
        catalog->count > catalog->capacity) {
        return STATUS_INVALID;
    }
    for (i = 0U; i < catalog->count; ++i) {
        if (catalog->items[i].id == id) {
            if (i + 1U < catalog->count) {
                memmove(&catalog->items[i], &catalog->items[i + 1U],
                        (catalog->count - i - 1U) * sizeof *catalog->items);
            }
            --catalog->count;
            return STATUS_OK;
        }
    }
    return STATUS_NOT_FOUND;
}

double video_average_rating(const Video *video)
{
    if (video == NULL || video->rating_count == 0U) {
        return 0.0;
    }
    return video->rating_total / (double)video->rating_count;
}

Status video_set_user_rating(Video *video, int rating)
{
    double next_total;
    unsigned int next_count;
    if (video == NULL || rating < 1 || rating > 5 || !video_is_valid(video)) {
        return STATUS_INVALID;
    }

    next_total = video->rating_total;
    next_count = video->rating_count;
    if (video->user_rating == 0) {
        if (next_count == UINT_MAX) {
            return STATUS_INVALID;
        }
        next_total += (double)rating;
        ++next_count;
    } else {
        next_total += (double)(rating - video->user_rating);
    }
    if (!isfinite(next_total) || next_total < (double)next_count ||
        next_total > 5.0 * (double)next_count) {
        return STATUS_INVALID;
    }

    /* Commit only after all validation has passed. */
    video->rating_total = next_total;
    video->rating_count = next_count;
    video->user_rating = rating;
    return STATUS_OK;
}

void catalog_free(VideoCatalog *catalog)
{
    if (catalog == NULL) {
        return;
    }
    free(catalog->items);
    catalog->items = NULL;
    catalog->count = 0U;
    catalog->capacity = 0U;
}
