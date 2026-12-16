#ifndef CINEFLOW_VIDEO_H
#define CINEFLOW_VIDEO_H

#include "common.h"

typedef enum {
    VIDEO_FILM,
    VIDEO_SERIES
} VideoType;

typedef struct {
    int id;
    char title[101];
    char category[51];
    VideoType type;
    int duration_minutes;
    double rating_total;
    unsigned int rating_count;
    int user_rating;
    int year;                 /* 0 = belum diisi */
    char description[241];
    int resume_seconds;       /* 0 = belum, >0 = posisi, -1 = selesai */
    long long last_played;
} Video;

typedef struct {
    Video *items;
    size_t count;
    size_t capacity;
} VideoCatalog;

/* Cari video berdasarkan ID. */
const Video *catalog_find_by_id(const VideoCatalog *catalog, int id);
Video *catalog_find_by_id_mut(VideoCatalog *catalog, int id);
/* Tambah video ke array dinamis. */
Status catalog_add(VideoCatalog *catalog, const Video *video);
/* Ganti data video. */
Status catalog_update(VideoCatalog *catalog, int id, const Video *updated);
/* Hapus video. */
Status catalog_remove(VideoCatalog *catalog, int id);
/* Rata-rata rating. */
double video_average_rating(const Video *video);
/* Simpan rating pengguna. */
Status video_set_user_rating(Video *video, int rating);
/* Bebaskan memori katalog. */
void catalog_free(VideoCatalog *catalog);

#endif
