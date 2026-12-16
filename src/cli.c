#include "cli.h"

#include "player.h"
#include "search.h"
#include "ui.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef enum {
    LIST_BROWSE,
    LIST_SEARCH,
    LIST_WATCHLIST,
    LIST_HISTORY,
    LIST_CONTINUE,
    LIST_MANAGE,
    LIST_PICK
} ListKind;

typedef struct {
    AppState *app;
    const char *data_path;
    int go_home;              /* diminta kembali ke menu utama */
    int list_id;              /* watchlist yang sedang dibuka */
} Ui;

#define BACK(key) ((key) == '0' || (key) == 27 || (key) == 'b')

static int done(const Ui *ui) { return ui->go_home || ui_closed(); }

/* Autosave setelah setiap perubahan, lalu tampilkan hasilnya. */
static void commit(Ui *ui, Status status, const char *success)
{
    if (status == STATUS_OK) {
        if (app_save(ui->app, ui->data_path) == STATUS_OK) {
            ui_message(1, "%s", success);
        } else {
            ui_message(0, "Perubahan belum tersimpan ke disk.");
        }
    } else if (status == STATUS_DUPLICATE) {
        ui_message(0, "Data tersebut sudah ada.");
    } else if (status == STATUS_NOT_FOUND) {
        ui_message(0, "Data tidak ditemukan.");
    } else {
        ui_message(0, "Tindakan gagal; data tidak diubah.");
    }
}

static void unknown_key(void)
{
    ui_message(0, "Pilihan tidak dikenal. Gunakan tombol yang tertera.");
}

/* ---------- informasi film ---------- */

static int in_watchlist(const AppState *app, int video_id)
{
    size_t i;
    size_t j;
    for (i = 0U; i < app->user.watchlists.count; ++i) {
        const Watchlist *list = &app->user.watchlists.items[i];
        for (j = 0U; j < list->count; ++j) {
            if (list->video_ids[j] == video_id) return 1;
        }
    }
    return 0;
}

static int progress_percent(const Video *video)
{
    return (int)((long long)video->resume_seconds * 100LL /
                 ((long long)video->duration_minutes * 60LL));
}

static void rating_text(const Video *video, char *text, size_t capacity)
{
    if (video->rating_count == 0U) {
        (void)snprintf(text, capacity, "Belum dirating");
    } else {
        (void)snprintf(text, capacity, "* %.1f/5", video_average_rating(video));
    }
}

static void status_text(const Video *video, char *text, size_t capacity)
{
    if (video->resume_seconds > 0) {
        (void)snprintf(text, capacity, "Lanjut %d%%", progress_percent(video));
    } else {
        (void)snprintf(text, capacity, "%s",
                       video->resume_seconds < 0 ? "Selesai" : "");
    }
}

static void meta_text(const Video *video, char *text, size_t capacity)
{
    char year[16] = "";
    if (video->year > 0) {
        (void)snprintf(year, sizeof year, "%d | ", video->year);
    }
    (void)snprintf(text, capacity, "%s%s | %s%d min", year, video->category,
                   video->type == VIDEO_SERIES ? "Series | " : "",
                   video->duration_minutes);
}

static void history_stats(const AppState *app, int video_id, int *count,
                          long long *latest)
{
    size_t i;
    *count = 0;
    *latest = 0;
    for (i = 0U; i < app->user.history.count; ++i) {
        const HistoryEntry *entry = &app->user.history.items[i];
        if (entry->video_id == video_id) {
            ++*count;
            if (entry->watched_at > *latest) *latest = entry->watched_at;
        }
    }
}

/* ---------- formulir katalog ---------- */

/* Kosong = pertahankan nilai lama saat edit, atau batal saat tambah. */
static int ask_text(const char *label, char *field, size_t capacity,
                    int editing, int optional)
{
    char prompt[300];
    char value[512];
    (void)snprintf(prompt, sizeof prompt, "%s%s", label,
                   editing ? " (Enter = tetap)"
                           : optional ? " (Enter = lewati)"
                                      : " (Enter = batal)");
    if (ui_prompt(prompt, value, capacity)) {
        memcpy(field, value, strlen(value) + 1U);
        return 1;
    }
    return !ui_closed() && (editing || optional);
}

static int ask_number(const char *label, int *field, int minimum, int maximum,
                      int editing, int optional)
{
    for (;;) {
        char text[32] = "";
        char *end;
        long value;
        if (!ask_text(label, text, sizeof text, editing, optional)) return 0;
        if (text[0] == '\0') return 1;
        errno = 0;
        value = strtol(text, &end, 10);
        if (errno == 0 && *end == '\0' && value >= minimum &&
            value <= maximum) {
            *field = (int)value;
            return 1;
        }
        printf("Masukkan angka %d sampai %d.\n", minimum, maximum);
    }
}

static int video_form(Video *video, int editing)
{
    int type = video->type == VIDEO_SERIES ? 2 : 1;
    if (!ask_text("Judul", video->title, sizeof video->title, editing, 0) ||
        !ask_text("Genre", video->category, sizeof video->category, editing, 0) ||
        !ask_number("Jenis: 1 Film, 2 Series", &type, 1, 2, editing, 0) ||
        !ask_number("Durasi (menit)", &video->duration_minutes, 1, 100000,
                    editing, 0) ||
        !ask_number("Tahun rilis", &video->year, 1888, 2100, editing, 1) ||
        !ask_text("Deskripsi", video->description, sizeof video->description,
                  editing, 1)) {
        ui_message(0, "Dibatalkan.");
        return 0;
    }
    video->type = type == 2 ? VIDEO_SERIES : VIDEO_FILM;
    return 1;
}

/* ---------- halaman detail ---------- */

static int list_has(const Watchlist *list, int video_id)
{
    size_t i;
    for (i = 0U; list != NULL && i < list->count; ++i) {
        if (list->video_ids[i] == video_id) return 1;
    }
    return 0;
}

/* Tambah/hapus film pada watchlist. Jika daftar lebih dari satu, pengguna
   memilih daftarnya; tanda [x] berarti film sudah ada di daftar itu. */
static void toggle_watchlist(Ui *ui, int video_id)
{
    WatchlistCollection *lists = &ui->app->user.watchlists;
    int target = 0;
    if (lists->count == 0U) {
        Status status = app_create_watchlist(ui->app, "My List", &target);
        if (status != STATUS_OK) {
            commit(ui, status, "");
            return;
        }
    } else if (lists->count == 1U) {
        target = lists->items[0].id;
    } else {
        size_t i;
        size_t shown = lists->count > 9U ? 9U : lists->count;
        int key;
        ui_begin("PILIH WATCHLIST");
        for (i = 0U; i < shown; ++i) {
            ui_row(NULL, "%u  [%c] %s", (unsigned)(i + 1U),
                   list_has(&lists->items[i], video_id) ? 'x' : ' ',
                   lists->items[i].name);
        }
        ui_end("1-9 Tambah/Hapus   0 Back");
        key = ui_key();
        if (key < '1' || key >= '1' + (int)shown) return;
        target = lists->items[key - '1'].id;
    }
    if (list_has(watchlist_find_by_id(lists, target), video_id)) {
        commit(ui, app_remove_video_from_watchlist(ui->app, target, video_id),
               "Dihapus dari watchlist.");
    } else {
        commit(ui, app_add_video_to_watchlist(ui->app, target, video_id),
               "Ditambahkan ke watchlist.");
    }
}

/* Rating 1-5, hanya untuk film yang sudah pernah ditonton. */
static void rate(Ui *ui, int video_id)
{
    int key;
    if (!history_contains(&ui->app->user.history, video_id)) {
        ui_message(0, "Tonton dulu film ini sebelum memberi rating.");
        return;
    }
    printf("\nRating 1-5 (0 batal) ");
    (void)fflush(stdout);
    key = ui_key();
    if (key >= '1' && key <= '5') {
        commit(ui, app_rate_watched_video(ui->app, video_id, key - '0'),
               "Rating disimpan.");
    } else if (!BACK(key)) {
        ui_message(0, "Rating harus 1 sampai 5.");
    }
}

/* Jalankan player, lalu simpan posisi tontonan. */
static void play(Ui *ui, int video_id)
{
    PlayerResult result = player_run(ui->app, video_id);
    if (app_save(ui->app, ui->data_path) != STATUS_OK) {
        ui_message(0, "Progress belum tersimpan ke disk.");
    }
    if (result == PLAYER_MENU) ui->go_home = 1;
}

/* Halaman detail satu film beserta aksinya (play, watchlist, rating). */
static void detail_screen(Ui *ui, int video_id)
{
    while (!done(ui)) {
        const Video *video = catalog_find_by_id(&ui->app->catalog, video_id);
        char text[200];
        char rating[32];
        int saved;
        int key;
        if (video == NULL) return;
        saved = in_watchlist(ui->app, video_id);

        ui_begin("MOVIE DETAIL");
        ui_row(UI_BOLD, "%s", video->title);
        meta_text(video, text, sizeof text);
        ui_row(UI_DIM, "%s", text);
        rating_text(video, rating, sizeof rating);
        if (video->user_rating > 0) {
            ui_row(UI_YELLOW, "%s   Rating Anda: %.*s%.*s", rating,
                   video->user_rating, "*****", 5 - video->user_rating, "-----");
        } else {
            ui_row(UI_YELLOW, "%s", rating);
        }
        ui_row(NULL, "");
        ui_wrap(video->description[0] != '\0' ? video->description
                                              : "Belum ada deskripsi.", 4);
        if (video->resume_seconds != 0) {
            ui_row(NULL, "");
            if (video->resume_seconds < 0) {
                ui_row(UI_GREEN, "Sudah selesai ditonton");
            } else {
                int filled = progress_percent(video) / 5;
                ui_row(UI_GREEN, "[%.*s%.*s] %d%% ditonton", filled,
                       "====================", 20 - filled,
                       "--------------------", progress_percent(video));
            }
        }
        ui_rule();
        ui_row(NULL, "1  %s", video->resume_seconds > 0 ? "Continue Watching"
                                                        : "Play");
        ui_row(NULL, "2  %s",
               ui->app->user.watchlists.count > 1U ? "Atur Watchlist"
               : saved ? "Remove from Watchlist" : "Add to Watchlist");
        ui_row(NULL, "3  Rate Movie");
        if (video->resume_seconds > 0) ui_row(NULL, "4  Play from Start");
        ui_end("0 Back");

        key = ui_key();
        if (key == UI_EOF || BACK(key)) return;
        if (key == '1') {
            play(ui, video_id);
        } else if (key == '2') {
            toggle_watchlist(ui, video_id);
        } else if (key == '3') {
            rate(ui, video_id);
        } else if (key == '4' && video->resume_seconds > 0) {
            catalog_find_by_id_mut(&ui->app->catalog, video_id)->resume_seconds = 0;
            play(ui, video_id);
        } else {
            unknown_key();
        }
    }
}

/* ---------- daftar film (satu pola untuk semua) ---------- */

typedef struct {
    int id;
    long long order;
} Entry;

static int compare_recent(const void *left, const void *right)
{
    const Entry *a = left;
    const Entry *b = right;
    if (a->order != b->order) return a->order < b->order ? 1 : -1;
    return (a->id > b->id) - (a->id < b->id);
}

static size_t collect(const Ui *ui, ListKind kind, const char *query,
                      Entry *entries)
{
    size_t i;
    size_t count = 0U;
    for (i = 0U; i < ui->app->catalog.count; ++i) {
        const Video *video = &ui->app->catalog.items[i];
        Entry entry = {video->id, 0};
        int include = 1;
        int watched;
        if (kind == LIST_SEARCH) include = search_matches(video, query);
        if (kind == LIST_WATCHLIST) {
            include = list_has(watchlist_find_by_id(
                &ui->app->user.watchlists, ui->list_id), video->id);
        }
        if (kind == LIST_HISTORY) {
            history_stats(ui->app, video->id, &watched, &entry.order);
            include = watched > 0;
        }
        if (kind == LIST_CONTINUE) {
            include = video->resume_seconds > 0;
            entry.order = video->last_played;
        }
        if (include) entries[count++] = entry;
    }
    if (kind == LIST_HISTORY || kind == LIST_CONTINUE) {
        qsort(entries, count, sizeof *entries, compare_recent);
    }
    return count;
}

static void draw_card(const Ui *ui, ListKind kind, int number,
                      const Video *video)
{
    char title[140];
    char meta[200];
    char right[48];
    (void)snprintf(title, sizeof title, "%d  %s", number, video->title);
    status_text(video, right, sizeof right);
    ui_split(UI_BOLD, title, right);
    (void)snprintf(meta, sizeof meta, "   ");
    if (kind == LIST_HISTORY) {
        int count;
        long long latest;
        time_t when;
        struct tm *local;
        char date[40] = "-";
        history_stats(ui->app, video->id, &count, &latest);
        when = (time_t)latest;
        local = localtime(&when);
        if (local != NULL) {
            (void)strftime(date, sizeof date, "%d %b %Y %H:%M", local);
        }
        (void)snprintf(meta + 3, sizeof meta - 3U, "%s | diputar %dx", date,
                       count);
        right[0] = '\0';
    } else {
        meta_text(video, meta + 3, sizeof meta - 3U);
        rating_text(video, right, sizeof right);
        /* Terminal sempit: info film lebih penting; rating ada di detail. */
        if (strlen(meta) + strlen(right) + 1U > (size_t)ui_width()) {
            right[0] = '\0';
        }
    }
    ui_split(UI_DIM, meta, right);
}

/* Satu layar daftar film untuk Browse, Search, Watchlist, History, dll. */
static void list_screen(Ui *ui, ListKind kind, const char *initial_query)
{
    static const char *const titles[] = {"BROWSE MOVIES", "SEARCH RESULTS",
        "MY WATCHLIST", "WATCH HISTORY", "CONTINUE WATCHING", "PILIH FILM",
        "TAMBAH FILM"};
    static const char *const empty[] = {"Katalog masih kosong.",
        "Tidak ada film yang cocok.", "Watchlist kosong. Tekan A untuk menambah film.",
        "Belum ada riwayat tontonan.", "Tidak ada tontonan yang belum selesai.",
        "Katalog masih kosong.", "Katalog masih kosong."};
    char query[101] = "";
    size_t page = 0U;
    if (initial_query != NULL) {
        (void)snprintf(query, sizeof query, "%s", initial_query);
    }
    while (!done(ui)) {
        Entry *entries = malloc((ui->app->catalog.count + 1U) * sizeof *entries);
        size_t count;
        size_t size = (size_t)ui_page_size();
        size_t pages;
        size_t i;
        char title[80];
        char keys[160];
        int key;
        int chosen = 0;
        if (entries == NULL) {
            ui_message(0, "Memori tidak cukup.");
            return;
        }
        count = collect(ui, kind, query, entries);
        pages = count == 0U ? 1U : (count + size - 1U) / size;
        if (page >= pages) page = pages - 1U;

        (void)snprintf(title, sizeof title, "%s %u/%u", titles[kind],
                       (unsigned)(page + 1U), (unsigned)pages);
        ui_begin(title);
        if (kind == LIST_SEARCH) {
            ui_row(NULL, "\"%s\" : %u hasil", query, (unsigned)count);
            ui_rule();
        }
        if (kind == LIST_WATCHLIST) {
            const Watchlist *list = watchlist_find_by_id(
                &ui->app->user.watchlists, ui->list_id);
            if (list == NULL) {
                free(entries);
                return;
            }
            ui_row(UI_BOLD, "%s (%u film)", list->name, (unsigned)count);
            ui_rule();
        }
        if (count == 0U) ui_row(NULL, "%s", empty[kind]);
        for (i = 0U; i < size && page * size + i < count; ++i) {
            if (i > 0U) ui_rule();
            draw_card(ui, kind, (int)i + 1, catalog_find_by_id(
                &ui->app->catalog, entries[page * size + i].id));
        }
        (void)snprintf(keys, sizeof keys, "%s%s0 Back%s",
                       count > 0U ? "1-9 Pilih  " : "",
                       pages > 1U ? "N/P Halaman  " : "",
                       kind == LIST_SEARCH ? "  S Cari lagi"
                       : kind == LIST_HISTORY && count > 0U ? "  C Hapus riwayat"
            : kind == LIST_WATCHLIST ? "\nA Tambah film  E Ganti nama  H Hapus"
                                                            : "");
        ui_end(keys);

        key = ui_key();
        if (key >= '1' && key <= '9' && (size_t)(key - '1') < size &&
            page * size + (size_t)(key - '1') < count) {
            chosen = entries[page * size + (size_t)(key - '1')].id;
        }
        free(entries);
        if (chosen != 0) {
            if (kind == LIST_PICK) {
                commit(ui, app_add_video_to_watchlist(ui->app, ui->list_id,
                                                      chosen),
                       "Film ditambahkan ke watchlist.");
                return;
            } else if (kind == LIST_MANAGE) {
                Video updated = *catalog_find_by_id(&ui->app->catalog, chosen);
                int action;
                printf("\n%s: E Edit, H Hapus, 0 Batal ", updated.title);
                (void)fflush(stdout);
                action = ui_key();
                if (action == 'e' && video_form(&updated, 1)) {
                    commit(ui, app_update_video(ui->app, chosen, &updated),
                           "Film diperbarui.");
                } else if (action == 'h' &&
                           ui_confirm("Hapus film beserta riwayatnya?")) {
                    commit(ui, app_remove_video(ui->app, chosen),
                           "Film dihapus.");
                }
            } else {
                detail_screen(ui, chosen);
            }
        } else if (key == UI_EOF || BACK(key)) {
            return;
        } else if (key == 'n' && page + 1U < pages) {
            ++page;
        } else if (key == 'p' && page > 0U) {
            --page;
        } else if (key == 's' && kind == LIST_SEARCH) {
            char next[101];
            if (ui_prompt("Cari judul/genre (Enter = batal)", next,
                          sizeof next)) {
                memcpy(query, next, strlen(next) + 1U);
                page = 0U;
            }
        } else if (key == 'a' && kind == LIST_WATCHLIST) {
            list_screen(ui, LIST_PICK, NULL);
        } else if (key == 'e' && kind == LIST_WATCHLIST) {
            char name[101];
            if (ui_prompt("Nama baru (Enter = batal)", name, sizeof name)) {
                commit(ui, app_rename_watchlist(ui->app, ui->list_id, name),
                       "Nama diperbarui.");
            }
        } else if (key == 'h' && kind == LIST_WATCHLIST) {
            if (ui_confirm("Hapus watchlist ini?")) {
                commit(ui, app_delete_watchlist(ui->app, ui->list_id),
                       "Watchlist dihapus.");
                return;
            }
        } else if (key == 'c' && kind == LIST_HISTORY && count > 0U) {
            if (ui_confirm("Hapus semua riwayat dan progress tontonan?")) {
                commit(ui, app_clear_history(ui->app), "Riwayat dihapus.");
            }
        } else {
            unknown_key();
        }
    }
}

/* Minta kata kunci judul/genre lalu tampilkan hasilnya. */
static void search_screen(Ui *ui)
{
    char query[101];
    ui_begin("SEARCH MOVIES");
    ui_row(NULL, "Ketik judul atau genre, lalu tekan Enter.");
    ui_end("Enter pada isian kosong = Back");
    if (ui_prompt("Cari", query, sizeof query)) {
        list_screen(ui, LIST_SEARCH, query);
    }
}

/* ---------- settings ---------- */

/* My Watchlist: daftar semua watchlist; pilih satu untuk melihat isinya. */
static void watchlist_screen(Ui *ui)
{
    while (!done(ui)) {
        const WatchlistCollection *lists = &ui->app->user.watchlists;
        size_t shown = lists->count > 9U ? 9U : lists->count;
        size_t i;
        int key;
        ui_begin("MY WATCHLIST");
        if (shown == 0U) ui_row(NULL, "Belum ada watchlist. Tekan A.");
        for (i = 0U; i < shown; ++i) {
            ui_row(NULL, "%u  %s (%u film)", (unsigned)(i + 1U),
                   lists->items[i].name, (unsigned)lists->items[i].count);
        }
        ui_end("1-9 Buka   A Buat watchlist   0 Back");
        key = ui_key();
        if (key == UI_EOF || BACK(key)) return;
        if (key == 'a') {
            char name[101];
            if (lists->count >= 9U) {
                ui_message(0, "Maksimal 9 watchlist.");
            } else if (ui_prompt("Nama watchlist (Enter = batal)", name,
                                 sizeof name)) {
                commit(ui, app_create_watchlist(ui->app, name, NULL),
                       "Watchlist dibuat.");
            }
        } else if (key >= '1' && key < '1' + (int)shown) {
            ui->list_id = lists->items[key - '1'].id;
            list_screen(ui, LIST_WATCHLIST, NULL);
        } else {
            unknown_key();
        }
    }
}

/* Tambah, edit, hapus film, dan pengaturan warna. */
static void settings_screen(Ui *ui)
{
    while (!done(ui)) {
        int key;
        ui_begin("SETTINGS");
        ui_row(NULL, "1  Tambah film");
        ui_row(NULL, "2  Edit atau hapus film");
        ui_row(NULL, "3  Warna: %s", ui_color_enabled() ? "ON" : "OFF");
        ui_end("0 Back");
        key = ui_key();
        if (key == UI_EOF || BACK(key)) return;
        if (key == '1') {
            Video video;
            memset(&video, 0, sizeof video);
            if (video_form(&video, 0)) {
                commit(ui, app_add_video(ui->app, &video, NULL),
                       "Film ditambahkan.");
            }
        } else if (key == '2') {
            list_screen(ui, LIST_MANAGE, NULL);
        } else if (key == '3') {
            ui_toggle_color();
        } else {
            unknown_key();
        }
    }
}

/* Menu utama. */
int cli_run(AppState *app, const char *data_path)
{
    Ui ui;
    if (app == NULL || data_path == NULL) return 1;
    ui.app = app;
    ui.data_path = data_path;
    ui.go_home = 0;
    ui.list_id = 0;
    while (!ui_closed()) {
        size_t i;
        unsigned saved = 0U;
        unsigned unfinished = 0U;
        int key;
        for (i = 0U; i < app->catalog.count; ++i) {
            saved += (unsigned)in_watchlist(app, app->catalog.items[i].id);
            unfinished += app->catalog.items[i].resume_seconds > 0;
        }
        ui.go_home = 0;
        ui_begin("Your Personal Movie Library");
        ui_row(NULL, "1  Browse Movies (%u)", (unsigned)app->catalog.count);
        ui_row(NULL, "2  Search Movies");
        ui_row(NULL, "3  My Watchlist (%u)", saved);
        ui_row(NULL, "4  Watch History");
        ui_row(NULL, "5  Continue Watching (%u)", unfinished);
        ui_row(NULL, "6  Settings");
        ui_row(NULL, "0  Exit");
        ui_end("Tekan angka (tanpa Enter)");
        key = ui_key();
        switch (key) {
        case '1': list_screen(&ui, LIST_BROWSE, NULL); break;
        case '2': search_screen(&ui); break;
        case '3': watchlist_screen(&ui); break;
        case '4': list_screen(&ui, LIST_HISTORY, NULL); break;
        case '5': list_screen(&ui, LIST_CONTINUE, NULL); break;
        case '6': settings_screen(&ui); break;
        case '0': return 0;
        case UI_EOF: return 0;
        default: unknown_key(); break;
        }
    }
    return 0;
}
