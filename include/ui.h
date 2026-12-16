#ifndef CINEFLOW_UI_H
#define CINEFLOW_UI_H

#include <stddef.h>

#define UI_BOLD "\033[1m"
#define UI_DIM "\033[2m"
#define UI_RED "\033[1;31m"
#define UI_GREEN "\033[32m"
#define UI_YELLOW "\033[33m"

#define UI_EOF (-2)

void ui_start(void);
void ui_stop(void);
int ui_closed(void);              /* input berakhir atau Ctrl+C */
void ui_toggle_color(void);
int ui_color_enabled(void);
int ui_page_size(void);

void ui_begin(const char *title); /* bersihkan layar + header */
void ui_frame_start(void);        /* gambar ulang tanpa berkedip (player) */
void ui_frame_end(void);
int ui_width(void);               /* lebar isi kotak */
void ui_rule(void);
void ui_row(const char *color, const char *format, ...);
void ui_split(const char *color, const char *left, const char *right);
void ui_wrap(const char *text, int max_lines);
void ui_end(const char *keys);    /* footer, pesan, prompt */

void ui_message(int success, const char *format, ...);
int ui_key(void);                 /* satu tombol, huruf kecil; 27 = Esc */
int ui_prompt(const char *label, char *buffer, size_t capacity);
int ui_confirm(const char *question);

#endif
