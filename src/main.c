#include "app.h"
#include "cli.h"
#include "terminal_platform.h"
#include "ui.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#define CINEFLOW_DATA_PATH "data/cineflow.db"
#define CINEFLOW_BACKUP_PATH "data/cineflow.db.v1.bak"

typedef struct {
    const char *title;
    const char *category;
    VideoType type;
    int duration_minutes;
    int year;                  /* film demo fiktif */
    const char *description;
} DemoVideo;

static const DemoVideo demos[] = {
    {"The Last Signal", "Science Fiction", VIDEO_FILM, 118, 2024,
     "Seorang operator radio menangkap sinyal dari kapal luar angkasa yang "
     "dinyatakan hilang puluhan tahun lalu."},
    {"Paper Moons", "Drama", VIDEO_FILM, 104, 2022,
     "Dua saudara menelusuri surat-surat lama ibu mereka dan menemukan sisi "
     "keluarga yang tidak pernah diceritakan."},
    {"Kitchen Stories", "Comedy", VIDEO_SERIES, 32, 2023,
     "Kekacauan sehari-hari di dapur restoran kecil yang selalu nyaris tutup."},
    {"Wild Earth", "Nature", VIDEO_SERIES, 48, 2025,
     "Perjalanan menyusuri hutan, laut, dan gurun beserta penghuninya."},
    {"The Quiet Harbor", "Mystery", VIDEO_FILM, 126, 2021,
     "Sebuah kapal kembali ke pelabuhan tanpa awak, dan seluruh kota memilih "
     "untuk diam."}
};

#define DEMO_COUNT (sizeof demos / sizeof demos[0])

static Status seed_demo_data(AppState *app)
{
    size_t i;
    for (i = 0U; i < DEMO_COUNT; ++i) {
        Video video = {0};
        Status status;
        (void)snprintf(video.title, sizeof video.title, "%s", demos[i].title);
        (void)snprintf(video.category, sizeof video.category, "%s",
                       demos[i].category);
        (void)snprintf(video.description, sizeof video.description, "%s",
                       demos[i].description);
        video.type = demos[i].type;
        video.duration_minutes = demos[i].duration_minutes;
        video.year = demos[i].year;
        status = app_add_video(app, &video, NULL);
        if (status != STATUS_OK) return status;
    }
    return app_create_watchlist(app, "My List", NULL);
}

/* Data lama belum punya tahun/deskripsi: lengkapi hanya untuk film demo. */
static void fill_demo_details(AppState *app)
{
    size_t i;
    size_t j;
    for (i = 0U; i < app->catalog.count; ++i) {
        Video *video = &app->catalog.items[i];
        for (j = 0U; j < DEMO_COUNT; ++j) {
            if (video->year == 0 && video->description[0] == '\0' &&
                video->duration_minutes == demos[j].duration_minutes &&
                strcmp(video->title, demos[j].title) == 0) {
                video->year = demos[j].year;
                (void)snprintf(video->description, sizeof video->description,
                               "%s", demos[j].description);
            }
        }
    }
}

/* Simpan salinan data format lama sebelum ditulis ulang sebagai versi 2. */
static int backup_old_format(void)
{
    FILE *source = fopen(CINEFLOW_DATA_PATH, "rb");
    FILE *target;
    char header[16] = "";
    int ch;
    int ok;
    if (source == NULL) return 1;
    if (fgets(header, sizeof header, source) == NULL ||
        strncmp(header, "CINEFLOW|1", 10U) != 0) {
        (void)fclose(source);
        return 1;
    }
    target = fopen(CINEFLOW_BACKUP_PATH, "wb");
    if (target == NULL) {
        (void)fclose(source);
        return 0;
    }
    rewind(source);
    while ((ch = fgetc(source)) != EOF) {
        if (fputc(ch, target) == EOF) break;
    }
    ok = !ferror(source) && !ferror(target);
    (void)fclose(source);
    if (fclose(target) != 0) ok = 0;
    return ok;
}

int main(void)
{
    AppState app;
    Status status;
    int result;
    if (app_init(&app) != STATUS_OK) {
        fputs("Gagal menginisialisasi CineFlow.\n", stderr);
        return 1;
    }
    terminal_make_directory("data");

    errno = 0;
    status = app_load(&app, CINEFLOW_DATA_PATH);
    if (status == STATUS_IO_ERROR && errno == ENOENT) {
        status = seed_demo_data(&app);
    } else if (status == STATUS_OK) {
        fill_demo_details(&app);
        if (!backup_old_format()) status = STATUS_IO_ERROR;
    }
    if (status != STATUS_OK) {
        fputs(status == STATUS_CORRUPT_DATA
                  ? "File data rusak atau versinya tidak didukung. Data tidak ditimpa.\n"
                  : "Gagal memuat data CineFlow.\n", stderr);
        app_free(&app);
        return 1;
    }

    ui_start();
    result = cli_run(&app, CINEFLOW_DATA_PATH);
    ui_stop();

    if (app_save(&app, CINEFLOW_DATA_PATH) == STATUS_OK) {
        puts("Data tersimpan. Sampai jumpa!");
    } else {
        fputs("Gagal menyimpan data; file sebelumnya tetap dipertahankan.\n",
              stderr);
        result = 1;
    }
    app_free(&app);
    return result;
}
