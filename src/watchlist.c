#include "watchlist.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int valid_name(const char *name)
{
    size_t i;
    if (name == NULL || name[0] == '\0') {
        return 0;
    }
    for (i = 0U; i < 101U; ++i) {
        if (name[i] == '\0') {
            return 1;
        }
    }
    return 0;
}

static Status reserve_watchlists(WatchlistCollection *lists, size_t needed)
{
    size_t capacity;
    Watchlist *items;
    if (needed <= lists->capacity) {
        return STATUS_OK;
    }
    if (needed > (size_t)-1 / sizeof *lists->items) {
        return STATUS_NO_MEMORY;
    }
    capacity = lists->capacity == 0U ? 4U : lists->capacity;
    while (capacity < needed) {
        if (capacity > (size_t)-1 / 2U) {
            capacity = needed;
            break;
        }
        capacity *= 2U;
    }
    if (capacity > (size_t)-1 / sizeof *lists->items) {
        return STATUS_NO_MEMORY;
    }
    items = realloc(lists->items, capacity * sizeof *lists->items);
    if (items == NULL) {
        return STATUS_NO_MEMORY;
    }
    lists->items = items;
    lists->capacity = capacity;
    return STATUS_OK;
}

static Status reserve_video_ids(Watchlist *list, size_t needed)
{
    size_t capacity;
    int *ids;
    if (needed <= list->capacity) {
        return STATUS_OK;
    }
    if (needed > (size_t)-1 / sizeof *list->video_ids) {
        return STATUS_NO_MEMORY;
    }
    capacity = list->capacity == 0U ? 4U : list->capacity;
    while (capacity < needed) {
        if (capacity > (size_t)-1 / 2U) {
            capacity = needed;
            break;
        }
        capacity *= 2U;
    }
    if (capacity > (size_t)-1 / sizeof *list->video_ids) {
        return STATUS_NO_MEMORY;
    }
    ids = realloc(list->video_ids, capacity * sizeof *list->video_ids);
    if (ids == NULL) {
        return STATUS_NO_MEMORY;
    }
    list->video_ids = ids;
    list->capacity = capacity;
    return STATUS_OK;
}

Status watchlist_create(WatchlistCollection *lists, const char *name,
                        int *created_id)
{
    int id;
    Status status;
    Watchlist item;
    if (lists == NULL || !valid_name(name) ||
        (lists->count > 0U && lists->items == NULL) ||
        lists->count > lists->capacity || lists->next_id < 0) {
        return STATUS_INVALID;
    }
    id = lists->next_id == 0 ? 1 : lists->next_id;
    if (id == INT_MAX) {
        return STATUS_INVALID;
    }
    if (lists->count == (size_t)-1) {
        return STATUS_NO_MEMORY;
    }
    status = reserve_watchlists(lists, lists->count + 1U);
    if (status != STATUS_OK) {
        return status;
    }

    memset(&item, 0, sizeof item);
    item.id = id;
    memcpy(item.name, name, strlen(name) + 1U);
    lists->items[lists->count++] = item;
    lists->next_id = id + 1;
    if (created_id != NULL) {
        *created_id = id;
    }
    return STATUS_OK;
}

Watchlist *watchlist_find_by_id(WatchlistCollection *lists, int id)
{
    size_t i;
    if (lists == NULL || id <= 0 ||
        (lists->count > 0U && lists->items == NULL) ||
        lists->count > lists->capacity) {
        return NULL;
    }
    for (i = 0U; i < lists->count; ++i) {
        if (lists->items[i].id == id) {
            return &lists->items[i];
        }
    }
    return NULL;
}

const Watchlist *watchlist_find_by_id_const(const WatchlistCollection *lists,
                                            int id)
{
    size_t i;
    if (lists == NULL || id <= 0 ||
        (lists->count > 0U && lists->items == NULL) ||
        lists->count > lists->capacity) {
        return NULL;
    }
    for (i = 0U; i < lists->count; ++i) {
        if (lists->items[i].id == id) {
            return &lists->items[i];
        }
    }
    return NULL;
}

Status watchlist_rename(Watchlist *list, const char *new_name)
{
    if (list == NULL || !valid_name(new_name)) {
        return STATUS_INVALID;
    }
    memcpy(list->name, new_name, strlen(new_name) + 1U);
    return STATUS_OK;
}

Status watchlist_delete(WatchlistCollection *lists, int id)
{
    size_t i;
    if (lists == NULL || id <= 0 ||
        (lists->count > 0U && lists->items == NULL) ||
        lists->count > lists->capacity) {
        return STATUS_INVALID;
    }
    for (i = 0U; i < lists->count; ++i) {
        if (lists->items[i].id == id) {
            free(lists->items[i].video_ids);
            if (i + 1U < lists->count) {
                memmove(&lists->items[i], &lists->items[i + 1U],
                        (lists->count - i - 1U) * sizeof *lists->items);
            }
            --lists->count;
            return STATUS_OK;
        }
    }
    return STATUS_NOT_FOUND;
}

Status watchlist_add_video(Watchlist *list, int video_id)
{
    size_t i;
    Status status;
    if (list == NULL || video_id <= 0 ||
        (list->count > 0U && list->video_ids == NULL) ||
        list->count > list->capacity) {
        return STATUS_INVALID;
    }
    for (i = 0U; i < list->count; ++i) {
        if (list->video_ids[i] == video_id) {
            return STATUS_DUPLICATE;
        }
    }
    if (list->count == (size_t)-1) {
        return STATUS_NO_MEMORY;
    }
    status = reserve_video_ids(list, list->count + 1U);
    if (status != STATUS_OK) {
        return status;
    }
    list->video_ids[list->count++] = video_id;
    return STATUS_OK;
}

Status watchlist_remove_video(Watchlist *list, int video_id)
{
    size_t i;
    if (list == NULL || video_id <= 0 ||
        (list->count > 0U && list->video_ids == NULL) ||
        list->count > list->capacity) {
        return STATUS_INVALID;
    }
    for (i = 0U; i < list->count; ++i) {
        if (list->video_ids[i] == video_id) {
            if (i + 1U < list->count) {
                memmove(&list->video_ids[i], &list->video_ids[i + 1U],
                        (list->count - i - 1U) * sizeof *list->video_ids);
            }
            --list->count;
            return STATUS_OK;
        }
    }
    return STATUS_NOT_FOUND;
}

void watchlist_remove_video_id(Watchlist *list, int video_id)
{
    size_t i = 0U;
    if (list == NULL || video_id <= 0 ||
        (list->count > 0U && list->video_ids == NULL) ||
        list->count > list->capacity) {
        return;
    }
    while (i < list->count) {
        if (list->video_ids[i] == video_id) {
            if (i + 1U < list->count) {
                memmove(&list->video_ids[i], &list->video_ids[i + 1U],
                        (list->count - i - 1U) * sizeof *list->video_ids);
            }
            --list->count;
        } else {
            ++i;
        }
    }
}

void watchlists_free(WatchlistCollection *lists)
{
    size_t i;
    size_t item_count;
    if (lists == NULL) {
        return;
    }
    item_count = lists->items == NULL ? 0U : lists->count;
    if (item_count > lists->capacity) {
        item_count = lists->capacity;
    }
    for (i = 0U; i < item_count; ++i) {
        free(lists->items[i].video_ids);
    }
    free(lists->items);
    lists->items = NULL;
    lists->count = 0U;
    lists->capacity = 0U;
    lists->next_id = 1;
}
