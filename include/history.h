#ifndef CINEFLOW_HISTORY_H
#define CINEFLOW_HISTORY_H

#include "common.h"
#include "video.h"

typedef struct {
    int video_id;
    long long watched_at;
} HistoryEntry;

typedef struct {
    HistoryEntry *items;
    size_t count;
    size_t capacity;
} WatchHistory;

/* Catat video yang ditonton. */
Status history_add(WatchHistory *history, int video_id, long long watched_at);
/* Apakah video pernah ditonton. */
int history_contains(const WatchHistory *history, int video_id);
/* Hapus riwayat satu video. */
void history_remove_video(WatchHistory *history, int video_id);
/* Kosongkan riwayat. */
void history_clear(WatchHistory *history);
void history_free(WatchHistory *history);

#endif
