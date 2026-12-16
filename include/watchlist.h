#ifndef CINEFLOW_WATCHLIST_H
#define CINEFLOW_WATCHLIST_H

#include "common.h"
#include "video.h"

typedef struct {
    int id;
    char name[101];
    int *video_ids;
    size_t count;
    size_t capacity;
} Watchlist;

typedef struct {
    Watchlist *items;
    size_t count;
    size_t capacity;
    int next_id;
} WatchlistCollection;

/* Buat daftar tontonan. */
Status watchlist_create(WatchlistCollection *lists, const char *name,
                        int *created_id);
/* Cari daftar berdasarkan ID. */
Watchlist *watchlist_find_by_id(WatchlistCollection *lists, int id);
const Watchlist *watchlist_find_by_id_const(const WatchlistCollection *lists,
                                            int id);
/* Ganti nama daftar. */
Status watchlist_rename(Watchlist *list, const char *new_name);
/* Hapus daftar. */
Status watchlist_delete(WatchlistCollection *lists, int id);
/* Tambah video (tanpa duplikat). */
Status watchlist_add_video(Watchlist *list, int video_id);
/* Hapus video dari daftar. */
Status watchlist_remove_video(Watchlist *list, int video_id);
void watchlist_remove_video_id(Watchlist *list, int video_id);
void watchlists_free(WatchlistCollection *lists);

#endif
