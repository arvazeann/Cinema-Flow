#ifndef CINEFLOW_TERMINAL_PLATFORM_H
#define CINEFLOW_TERMINAL_PLATFORM_H

#define TERMINAL_NO_KEY (-1)
#define TERMINAL_CLOSED (-2)

void terminal_init(void);        /* aktifkan ANSI/UTF-8, pasang handler Ctrl+C */
int terminal_interactive(void);  /* stdin dan stdout adalah terminal */
int terminal_begin(void);        /* mode baca per tombol */
void terminal_end(void);
int terminal_key(void);          /* tidak memblokir */
void terminal_flush_input(void);
void terminal_size(int *columns, int *rows);
int terminal_interrupted(void);
void terminal_make_directory(const char *path);
double terminal_monotonic_seconds(void);
void terminal_sleep_millis(unsigned int milliseconds);

#endif
