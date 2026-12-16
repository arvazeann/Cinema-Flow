#ifndef CINEFLOW_APP_H
#define CINEFLOW_APP_H

#include "history.h"
#include "playback.h"
#include "video.h"
#include "watchlist.h"

typedef struct {
    int id;
    char username[51];
    WatchlistCollection watchlists;
    WatchHistory history;
} User;

typedef struct AppState {
    VideoCatalog catalog;
    User user;
    Playback playback;
    int next_video_id;
} AppState;

/* Siapkan state kosong. */
Status app_init(AppState *app);
/* Bebaskan seluruh memori. */
void app_free(AppState *app);
/* Tambah video ke katalog (fitur wajib). */
Status app_add_video(AppState *app, const Video *video, int *created_id);
/* Ubah data video. */
Status app_update_video(AppState *app, int id, const Video *updated);
/* Hapus video beserta relasinya. */
Status app_remove_video(AppState *app, int id);
/* Buat watchlist baru. */
Status app_create_watchlist(AppState *app, const char *name, int *created_id);
/* Ganti nama watchlist. */
Status app_rename_watchlist(AppState *app, int list_id, const char *new_name);
/* Hapus watchlist. */
Status app_delete_watchlist(AppState *app, int list_id);
/* Masukkan video ke watchlist. */
Status app_add_video_to_watchlist(AppState *app, int list_id, int video_id);
/* Keluarkan video dari watchlist. */
Status app_remove_video_from_watchlist(AppState *app, int list_id, int video_id);
/* Putar video yang ada di watchlist. */
Status app_play_from_watchlist(AppState *app, int list_id, int video_id);
/* Mulai pemutaran dan catat riwayat. */
Status app_play(AppState *app, int video_id);
/* Simpan posisi ke video lalu hentikan sesi. completed != 0 bila tamat. */
Status app_finish_playback(AppState *app, int completed);
/* Majukan posisi pemutaran. */
Status app_advance_playback(AppState *app, int minutes);
/* Hentikan pemutaran. */
Status app_stop_playback(AppState *app);
/* Beri rating video yang sudah ditonton. */
Status app_rate_watched_video(AppState *app, int video_id, int rating);
/* Kosongkan riwayat. */
Status app_clear_history(AppState *app);
/* Muat data dari file. */
Status app_load(AppState *app, const char *path);
/* Simpan data ke file. */
Status app_save(const AppState *app, const char *path);

#endif
