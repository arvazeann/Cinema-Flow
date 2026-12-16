#include "history.h"

#include <stdlib.h>

static Status history_reserve(WatchHistory *history, size_t needed)
{
    size_t capacity;
    HistoryEntry *items;
    if (needed <= history->capacity) {
        return STATUS_OK;
    }
    if (needed > (size_t)-1 / sizeof *history->items) {
        return STATUS_NO_MEMORY;
    }
    capacity = history->capacity == 0U ? 8U : history->capacity;
    while (capacity < needed) {
        if (capacity > (size_t)-1 / 2U) {
            capacity = needed;
            break;
        }
        capacity *= 2U;
    }
    if (capacity > (size_t)-1 / sizeof *history->items) {
        return STATUS_NO_MEMORY;
    }
    items = realloc(history->items, capacity * sizeof *history->items);
    if (items == NULL) {
        return STATUS_NO_MEMORY;
    }
    history->items = items;
    history->capacity = capacity;
    return STATUS_OK;
}

Status history_add(WatchHistory *history, int video_id, long long watched_at)
{
    Status status;
    if (history == NULL || video_id <= 0 || watched_at < 0 ||
        (history->count > 0U && history->items == NULL) ||
        history->count > history->capacity) {
        return STATUS_INVALID;
    }
    if (history->count == (size_t)-1) {
        return STATUS_NO_MEMORY;
    }
    status = history_reserve(history, history->count + 1U);
    if (status != STATUS_OK) {
        return status;
    }
    history->items[history->count].video_id = video_id;
    history->items[history->count].watched_at = watched_at;
    ++history->count;
    return STATUS_OK;
}

int history_contains(const WatchHistory *history, int video_id)
{
    size_t i;
    if (history == NULL || video_id <= 0 ||
        (history->count > 0U && history->items == NULL) ||
        history->count > history->capacity) {
        return 0;
    }
    for (i = 0U; i < history->count; ++i) {
        if (history->items[i].video_id == video_id) {
            return 1;
        }
    }
    return 0;
}

void history_remove_video(WatchHistory *history, int video_id)
{
    size_t i = 0U;
    if (history == NULL || video_id <= 0 ||
        (history->count > 0U && history->items == NULL) ||
        history->count > history->capacity) {
        return;
    }
    while (i < history->count) {
        if (history->items[i].video_id == video_id) {
            if (i + 1U < history->count) {
                size_t remaining = history->count - i - 1U;
                size_t j;
                for (j = 0U; j < remaining; ++j) {
                    history->items[i + j] = history->items[i + j + 1U];
                }
            }
            --history->count;
        } else {
            ++i;
        }
    }
}

void history_clear(WatchHistory *history)
{
    if (history != NULL &&
        (history->count == 0U || history->items != NULL) &&
        history->count <= history->capacity) {
        history->count = 0U;
    }
}

void history_free(WatchHistory *history)
{
    if (history == NULL) {
        return;
    }
    free(history->items);
    history->items = NULL;
    history->count = 0U;
    history->capacity = 0U;
}
