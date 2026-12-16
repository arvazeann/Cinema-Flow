#define _POSIX_C_SOURCE 200809L

#include "terminal_platform.h"

#include <errno.h>
#include <signal.h>
#include <time.h>

static volatile sig_atomic_t interrupted;

static void on_interrupt(int signal_number)
{
    (void)signal_number;
    interrupted = 1;
}

int terminal_interrupted(void) { return interrupted != 0; }

#ifdef _WIN32
#include <conio.h>
#include <direct.h>
#include <io.h>
#include <stdio.h>
#include <windows.h>

static DWORD old_input_mode;
static int modes_saved;

void terminal_init(void)
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(output, &mode)) {
        (void)SetConsoleMode(output, mode | ENABLE_PROCESSED_OUTPUT |
                                         ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        (void)SetConsoleOutputCP(CP_UTF8);
        (void)SetConsoleCP(CP_UTF8);
    }
    (void)signal(SIGINT, on_interrupt);
}

int terminal_interactive(void)
{
    return _isatty(_fileno(stdin)) && _isatty(_fileno(stdout));
}

int terminal_begin(void)
{
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (modes_saved) return 1;
    if (!GetConsoleMode(input, &old_input_mode) ||
        !SetConsoleMode(input, old_input_mode &
                        ~(DWORD)(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT))) {
        return 0;
    }
    modes_saved = 1;
    return 1;
}

void terminal_end(void)
{
    if (modes_saved) {
        (void)SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), old_input_mode);
        modes_saved = 0;
    }
}

int terminal_key(void)
{
    int key;
    if (!_kbhit()) return TERMINAL_NO_KEY;
    key = _getch();
    if (key == 0 || key == 224) {        /* tombol khusus: dua byte */
        key = _getch();
        return key == 77 ? 'n' : key == 75 ? 'p' : TERMINAL_NO_KEY;
    }
    return key;
}

void terminal_flush_input(void)
{
    while (_kbhit()) (void)_getch();
}

void terminal_size(int *columns, int *rows)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    *columns = 80;
    *rows = 24;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
        *columns = info.srWindow.Right - info.srWindow.Left + 1;
        *rows = info.srWindow.Bottom - info.srWindow.Top + 1;
    }
}

void terminal_make_directory(const char *path) { (void)_mkdir(path); }

double terminal_monotonic_seconds(void)
{
    LARGE_INTEGER now;
    LARGE_INTEGER frequency;
    if (!QueryPerformanceFrequency(&frequency) ||
        !QueryPerformanceCounter(&now)) {
        return 0.0;
    }
    return (double)now.QuadPart / (double)frequency.QuadPart;
}

void terminal_sleep_millis(unsigned int milliseconds) { Sleep(milliseconds); }

#else
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

static struct termios old_terminal;
static int terminal_saved;

void terminal_init(void)
{
    struct sigaction action = {0};
    action.sa_handler = on_interrupt;
    (void)sigemptyset(&action.sa_mask);
    (void)sigaction(SIGINT, &action, NULL);
    (void)sigaction(SIGTERM, &action, NULL);
    (void)sigaction(SIGHUP, &action, NULL);
}

int terminal_interactive(void)
{
    return isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
}

int terminal_begin(void)
{
    struct termios mode;
    if (terminal_saved) return 1;
    if (tcgetattr(STDIN_FILENO, &old_terminal) != 0) return 0;
    mode = old_terminal;
    mode.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    mode.c_cc[VMIN] = 0;
    mode.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &mode) != 0) return 0;
    terminal_saved = 1;
    return 1;
}

void terminal_end(void)
{
    if (terminal_saved) {
        (void)tcsetattr(STDIN_FILENO, TCSANOW, &old_terminal);
        terminal_saved = 0;
    }
}

static int input_ready(long microseconds)
{
    struct timeval timeout;
    fd_set read_set;
    timeout.tv_sec = 0;
    timeout.tv_usec = microseconds;
    FD_ZERO(&read_set);
    FD_SET(STDIN_FILENO, &read_set);
    return select(STDIN_FILENO + 1, &read_set, NULL, NULL, &timeout) > 0;
}

int terminal_key(void)
{
    unsigned char key;
    int last = 0;
    if (!input_ready(0)) return TERMINAL_NO_KEY;
    if (read(STDIN_FILENO, &key, 1U) != 1) return TERMINAL_CLOSED;
    if (key != 27U) return (int)key;
    /* Tombol panah mengirim ESC [ x: jangan dianggap Esc. */
    while (input_ready(30000) && read(STDIN_FILENO, &key, 1U) == 1) {
        last = key;
        if (key >= 'A' && key <= '~' && key != '[' && key != 'O') break;
    }
    if (last == 0) return 27;
    return last == 'C' ? 'n' : last == 'D' ? 'p' : TERMINAL_NO_KEY;
}

void terminal_flush_input(void) { (void)tcflush(STDIN_FILENO, TCIFLUSH); }

void terminal_size(int *columns, int *rows)
{
    struct winsize size;
    *columns = 80;
    *rows = 24;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col > 0 &&
        size.ws_row > 0) {
        *columns = size.ws_col;
        *rows = size.ws_row;
    }
}

void terminal_make_directory(const char *path) { (void)mkdir(path, 0700); }

double terminal_monotonic_seconds(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0.0;
    }
    return (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
}

void terminal_sleep_millis(unsigned int milliseconds)
{
    struct timespec duration;
    duration.tv_sec = (time_t)(milliseconds / 1000U);
    duration.tv_nsec = (long)(milliseconds % 1000U) * 1000000L;
    while (nanosleep(&duration, &duration) != 0 && errno == EINTR) { }
}
#endif
