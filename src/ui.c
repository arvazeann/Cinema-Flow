#include "ui.h"

#include "terminal_platform.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int interactive;
static int color;
static int closed;
static int width = 58;
static char flash[200];
static int flash_success;

static const char *paint(const char *code)
{
    return color && code != NULL ? code : "";
}

static void measure(void)
{
    int columns;
    int rows;
    terminal_size(&columns, &rows);
    width = columns - 6;      /* "| " + " |" + sisa agar tidak wrap */
    if (width > 66) width = 66;
    if (width < 34) width = 34;
}

void ui_start(void)
{
    static char output_buffer[1 << 15];
    (void)setvbuf(stdout, output_buffer, _IOFBF, sizeof output_buffer);
    terminal_init();
    interactive = terminal_interactive();
    color = interactive && getenv("NO_COLOR") == NULL;
    if (interactive) {
        fputs("\033[?1049h", stdout);      /* layar alternatif */
        (void)terminal_begin();
    }
}

void ui_stop(void)
{
    if (interactive) {
        terminal_end();
        fputs("\033[0m\033[?25h\033[?1049l", stdout);
    }
    (void)fflush(stdout);
}

int ui_closed(void) { return closed || terminal_interrupted(); }
void ui_toggle_color(void) { color = interactive && !color; }
int ui_color_enabled(void) { return color; }
int ui_width(void) { return width; }

int ui_page_size(void)
{
    int columns;
    int rows;
    int size;
    terminal_size(&columns, &rows);
    size = (rows - 9) / 3;
    return size < 2 ? 2 : size > 9 ? 9 : size;
}

void ui_rule(void)
{
    int i;
    putchar('+');
    for (i = 0; i < width + 2; ++i) putchar('-');
    fputs("+\n", stdout);
}

/* Cetak tepat `columns` karakter: potong dengan "..." atau tambah spasi.
   Byte kontrol diganti '?' agar data tidak bisa merusak layar. */
static void put_padded(const char *text, int columns)
{
    int length = 0;
    int used = 0;
    int limit;
    const unsigned char *cursor;
    for (cursor = (const unsigned char *)text; *cursor != '\0'; ++cursor) {
        if ((*cursor & 0xC0U) != 0x80U) ++length;
    }
    limit = length > columns ? columns - 3 : columns;
    for (cursor = (const unsigned char *)text; *cursor != '\0'; ++cursor) {
        if ((*cursor & 0xC0U) != 0x80U) {
            if (used == limit) break;
            ++used;
        }
        putchar(*cursor < 0x20U || *cursor == 0x7FU ? '?' : (int)*cursor);
    }
    if (length > columns) {
        fputs("...", stdout);
        used += 3;
    }
    while (used++ < columns) putchar(' ');
}

static void row_text(const char *code, const char *text)
{
    fputs("| ", stdout);
    fputs(paint(code), stdout);
    put_padded(text, width);
    fputs(color ? "\033[0m" : "", stdout);
    fputs(" |\n", stdout);
}

void ui_row(const char *code, const char *format, ...)
{
    char text[600];
    va_list arguments;
    va_start(arguments, format);
    (void)vsnprintf(text, sizeof text, format, arguments);
    va_end(arguments);
    row_text(code, text);
}

void ui_split(const char *code, const char *left, const char *right)
{
    int right_length = (int)strlen(right);
    int left_width = width - right_length - (right_length > 0 ? 1 : 0);
    fputs("| ", stdout);
    fputs(paint(code), stdout);
    put_padded(left, left_width);
    fputs(color ? "\033[0m" : "", stdout);
    if (right_length > 0) {
        putchar(' ');
        fputs(paint(UI_DIM), stdout);
        fputs(right, stdout);
        fputs(color ? "\033[0m" : "", stdout);
    }
    fputs(" |\n", stdout);
}

void ui_wrap(const char *text, int max_lines)
{
    int line;
    for (line = 0; line < max_lines && *text != '\0'; ++line) {
        char buffer[600];
        size_t take = strlen(text);
        if (take > (size_t)width && line + 1 < max_lines) {
            take = (size_t)width;
            while (take > 0U && text[take] != ' ') --take;
            if (take == 0U) {
                take = (size_t)width;
                while (take > 1U && ((unsigned char)text[take] & 0xC0U) == 0x80U) {
                    --take;
                }
            }
        }
        if (take >= sizeof buffer) take = sizeof buffer - 1U;
        memcpy(buffer, text, take);
        buffer[take] = '\0';
        row_text(NULL, buffer);
        text += take;
        while (*text == ' ') ++text;
    }
}

void ui_begin(const char *title)
{
    measure();
    if (interactive) fputs("\033[H\033[2J\033[3J\033[?25l", stdout);
    else putchar('\n');
    ui_rule();
    ui_split(UI_RED, "CINEFLOW", title);
    ui_rule();
}

void ui_frame_start(void)
{
    measure();
    if (interactive) fputs("\033[H\033[?25l", stdout);
}

void ui_frame_end(void)
{
    if (interactive) fputs("\033[J", stdout);
    (void)fflush(stdout);
}

void ui_end(const char *keys)
{
    ui_rule();
    while (*keys != '\0') {       /* '\n' memisahkan baris bantuan */
        const char *end = strchr(keys, '\n');
        size_t length = end != NULL ? (size_t)(end - keys) : strlen(keys);
        char line[120];
        (void)snprintf(line, sizeof line, "%.*s", (int)length, keys);
        row_text(UI_DIM, line);
        keys += length + (end != NULL ? 1U : 0U);
    }
    ui_rule();
    if (flash[0] != '\0') {
        printf("%s%s %s%s\n", paint(flash_success ? UI_GREEN : UI_YELLOW),
               flash_success ? "[OK]" : "[!]", flash, color ? "\033[0m" : "");
        flash[0] = '\0';
    }
    fputs("> ", stdout);
    (void)fflush(stdout);
}

void ui_message(int success, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    (void)vsnprintf(flash, sizeof flash, format, arguments);
    va_end(arguments);
    flash_success = success;
}

/* Baca satu baris. Mengembalikan 0 pada EOF / Ctrl+C. */
static int read_line(char *buffer, size_t capacity, int *too_long)
{
    size_t length;
    *too_long = 0;
    if (fgets(buffer, (int)capacity, stdin) == NULL) {
        closed = 1;
        return 0;
    }
    length = strlen(buffer);
    if (length > 0U && buffer[length - 1U] == '\n') {
        buffer[--length] = '\0';
    } else if (!feof(stdin)) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) { }
        *too_long = 1;
    }
    if (length > 0U && buffer[length - 1U] == '\r') buffer[length - 1U] = '\0';
    return 1;
}

int ui_key(void)
{
    if (ui_closed()) return UI_EOF;
    if (!interactive) {           /* input dialihkan: satu perintah per baris */
        char line[64];
        int too_long;
        if (!read_line(line, sizeof line, &too_long)) return UI_EOF;
        if (too_long || (line[0] != '\0' && line[1] != '\0')) return '?';
        return line[0] == '\0' ? '\n' : tolower((unsigned char)line[0]);
    }
    for (;;) {
        int key = terminal_key();
        if (terminal_interrupted()) return UI_EOF;
        if (key == TERMINAL_CLOSED) {
            closed = 1;
            return UI_EOF;
        }
        if (key != TERMINAL_NO_KEY) return tolower(key & 0xFF);
        terminal_sleep_millis(30U);
    }
}

int ui_prompt(const char *label, char *buffer, size_t capacity)
{
    char line[512];
    int too_long = 0;
    int ok;
    size_t start = 0U;
    size_t length;
    size_t i;
    if (ui_closed()) return 0;
    if (interactive) {
        terminal_end();
        fputs("\033[?25h", stdout);
    }
    printf("\n%s: ", label);
    (void)fflush(stdout);
    ok = read_line(line, sizeof line, &too_long);
    if (interactive) (void)terminal_begin();
    if (!ok) return 0;
    for (i = 0U; line[i] != '\0'; ++i) {
        if ((unsigned char)line[i] < 0x20U || line[i] == 0x7F) line[i] = ' ';
    }
    while (line[start] == ' ') ++start;
    length = strlen(line + start);
    while (length > 0U && line[start + length - 1U] == ' ') --length;
    if (length == 0U) return 0;
    if (too_long || length >= capacity) {
        ui_message(0, "Terlalu panjang (maksimal %u byte).",
                   (unsigned)(capacity - 1U));
        return 0;
    }
    memcpy(buffer, line + start, length);
    buffer[length] = '\0';
    return 1;
}

int ui_confirm(const char *question)
{
    int key;
    printf("\n%s (y/n) ", question);
    (void)fflush(stdout);
    do {
        key = ui_key();
    } while (key != 'y' && key != 'n' && key != 27 && key != '0' &&
             key != UI_EOF);
    return key == 'y';
}
