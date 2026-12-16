#include "player.h"

#include "terminal_platform.h"
#include "ui.h"

#include <stdio.h>
#include <string.h>

#define ART_MAX 7

static void plot(char art[ART_MAX][80], int width, int x, int y,
                 const char *sprite)
{
    int i;
    if (y < 0 || y >= ART_MAX) return;
    for (i = 0; sprite[i] != '\0'; ++i) {
        if (x + i >= 0 && x + i < width) art[y][x + i] = sprite[i];
    }
}

/* Semua adegan dibuat sesuai lebar kotak, jadi tidak pernah keluar batas. */
static void draw_art(const Video *video, unsigned int tick, int height)
{
    char art[ART_MAX][80];
    int width = ui_width() > 79 ? 79 : ui_width();
    int t = (int)(tick % 100000U);
    int x;
    int y;
    for (y = 0; y < ART_MAX; ++y) {
        memset(art[y], ' ', (size_t)width);
        art[y][width] = '\0';
    }
    if (strstr(video->category, "Science") != NULL) {
        for (y = 0; y < ART_MAX; ++y) {
            for (x = 0; x < width; ++x) {
                if (((x + t * (1 + y % 3)) * 7 + y * 13) % 43 == 0) {
                    art[y][x] = y % 2 == 0 ? '.' : '*';
                }
            }
        }
        x = t % (width + 16) - 12;
        plot(art, width, x + 3, 2, "__");
        plot(art, width, x, 3, t % 2 ? "~=[__o>" : "-=[__o>");
    } else if (strstr(video->category, "Nature") != NULL ||
               strstr(video->category, "Mystery") != NULL) {
        static const char *const wave[] = {"~~^~~~  ", "  ~~~^~~"};
        x = width - 8 - (t / 3) % (width / 2);
        plot(art, width, x, 0, " _ ");
        plot(art, width, x, 1, "(_)");
        x = (t / 2) % (width + 10) - 8;
        plot(art, width, x + 3, 2, "|\\");
        plot(art, width, x + 3, 3, "|_\\");
        plot(art, width, x, 4, "\\_____/");
        for (y = 5; y < ART_MAX; ++y) {
            for (x = 0; x < width; ++x) art[y][x] = wave[y % 2][(x + t) % 8];
        }
    } else {
        for (x = 0; x < width; ++x) {
            art[0][x] = (x + t) % 4 == 0 ? 'o' : '-';
            art[6][x] = art[0][x];
        }
        x = width / 2 - 5;
        plot(art, width, x, 2, t % 8 < 4 ? "  \\o/  " : "   o   ");
        plot(art, width, x, 3, t % 8 < 4 ? "   |   " : "  /|\\  ");
        plot(art, width, x, 4, "  / \\  ");
        plot(art, width, (t / 2) % width, 1, "*");
        plot(art, width, width - 1 - (t / 3) % width, 5, "+");
    }
    /* Terminal pendek: ambil baris tengah. */
    for (y = (ART_MAX - height) / 2; y < (ART_MAX - height) / 2 + height; ++y) {
        ui_row(NULL, "%s", art[y]);
    }
}

static void format_time(char *text, size_t capacity, int seconds)
{
    (void)snprintf(text, capacity, "%d:%02d:%02d", seconds / 3600,
                   seconds / 60 % 60, seconds % 60);
}

static void draw(const Video *video, double elapsed, unsigned int tick,
                 const char *state, int speed)
{
    double total = (double)video->duration_minutes * 60.0;
    int columns;
    int rows;
    int height;
    int bar;
    int filled;
    int percent = (int)(elapsed * 100.0 / total);
    char now_text[24];
    char total_text[24];
    char left[64];
    char progress[100];
    char speed_text[16];
    int i;

    terminal_size(&columns, &rows);
    height = rows - 13;
    height = height < 1 ? 1 : height > ART_MAX ? ART_MAX : height;
    ui_frame_start();
    ui_rule();
    ui_split(UI_RED, "CINEFLOW", "NOW PLAYING");
    ui_rule();
    draw_art(video, tick, height);
    ui_rule();
    ui_row(UI_BOLD, "%s", video->title);

    bar = ui_width() - 7;
    filled = (int)(elapsed * bar / total);
    progress[0] = '[';
    for (i = 0; i < bar; ++i) {
        progress[i + 1] = i < filled ? '=' : i == filled ? '>' : '-';
    }
    (void)snprintf(progress + bar + 1, sizeof progress - (size_t)bar - 1U,
                   "]%3d%%", percent);
    ui_row(NULL, "%s", progress);

    format_time(now_text, sizeof now_text, (int)elapsed);
    format_time(total_text, sizeof total_text, (int)total);
    (void)snprintf(left, sizeof left, "%s / %s", now_text, total_text);
    (void)snprintf(speed_text, sizeof speed_text, "Speed %dx", speed);
    {
        char line[120];
        (void)snprintf(line, sizeof line, ui_width() >= 46 ? "%-22s %s" : "%s  %s",
                       left, state);
        ui_split(strcmp(state, "PAUSED") == 0 ? UI_YELLOW : UI_GREEN, line,
                 speed_text);
    }
}

PlayerResult player_run(AppState *app, int video_id)
{
    const Video *video;
    double elapsed;
    double previous;
    double animation = 0.0;
    double total;
    int paused = 0;
    int speed = 1;
    int last_columns = 0;
    int last_rows = 0;
    PlayerResult result = PLAYER_BACK;

    if (!terminal_interactive()) {
        ui_message(0, "Player membutuhkan terminal interaktif.");
        return PLAYER_BACK;
    }
    if (app_play(app, video_id) != STATUS_OK) {
        ui_message(0, "Film tidak dapat diputar.");
        return PLAYER_BACK;
    }
    video = catalog_find_by_id(&app->catalog, video_id);
    total = (double)video->duration_minutes * 60.0;
    elapsed = app->playback.progress_seconds;
    previous = terminal_monotonic_seconds();
    fputs("\033[2J", stdout);

    for (;;) {
        double now = terminal_monotonic_seconds();
        double delta = now - previous;
        int columns;
        int rows;
        int key;
        previous = now;
        if (!paused && delta > 0.0) {
            elapsed += delta * speed;
            animation += delta;
        }
        if (elapsed > total) elapsed = total;
        app->playback.progress_seconds = elapsed;
        app->playback.progress_minutes = (int)(elapsed / 60.0);

        key = terminal_key();
        if (key == TERMINAL_CLOSED || ui_closed()) break;
        if (key == 's' || key == 'S' || key == 27 || key == '0') break;
        if (key == 'm' || key == 'M') {
            result = PLAYER_MENU;
            break;
        }
        if (key == 'p' || key == 'P') paused = 1;
        if (key == ' ') paused = !paused;
        if (key == 'r' || key == 'R') paused = 0;
        if (key == 'f' || key == 'F') speed = speed == 1 ? 10 : speed == 10 ? 60 : 1;

        terminal_size(&columns, &rows);
        if (columns != last_columns || rows != last_rows) {
            fputs("\033[2J", stdout);
            last_columns = columns;
            last_rows = rows;
        }
        if (elapsed >= total) break;
        draw(video, elapsed, (unsigned int)(animation * 6.0),
             paused ? "PAUSED" : "PLAYING", speed);
        ui_end(ui_width() >= 58
                   ? "P Pause  R Resume  S Stop  M Menu  F Speed  (Space: P/R)"
                   : "P Pause  R Resume  S Stop\nM Menu   F Speed");
        ui_frame_end();
        terminal_sleep_millis(100U);
    }

    if (elapsed >= total) {
        (void)app_finish_playback(app, 1);
        draw(video, total, 0U, "COMPLETED", speed);
        ui_end("Tekan tombol apa saja untuk kembali");
        ui_frame_end();
        terminal_flush_input();
        (void)ui_key();
    } else {
        (void)app_finish_playback(app, 0);
        ui_message(1, "Posisi tontonan disimpan.");
    }
    terminal_flush_input();
    return result;
}
