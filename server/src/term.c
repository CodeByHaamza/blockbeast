#include "term.h"

#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "portraits.h"

#define ESCAPE_DELAY_MS 30 /* au-delà, Échap seule et non le début d'une flèche */

static struct termios original;
static bool active;
static char *frame;
static size_t frame_length, frame_capacity;

static void append(const char *text, size_t length)
{
    if (frame_length + length > frame_capacity) {
        frame_capacity = (frame_length + length) * 2;
        frame = realloc(frame, frame_capacity);
        if (!frame) abort();
    }
    memcpy(frame + frame_length, text, length);
    frame_length += length;
}

void term_print(const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    int length = vsnprintf(text, sizeof text, format, args);
    va_end(args);
    if (length > 0) append(text, length < (int)sizeof text ? (size_t)length : sizeof text - 1);
}

void term_flush(void)
{
    for (size_t sent = 0; sent < frame_length;) {
        ssize_t n = write(STDOUT_FILENO, frame + sent, frame_length - sent);
        if (n <= 0) break;
        sent += (size_t)n;
    }
    frame_length = 0;
}

bool term_start(void)
{
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO) || tcgetattr(STDIN_FILENO, &original) != 0) return false;
    struct termios raw = original;
    raw.c_iflag &= ~(tcflag_t)(ICRNL | IXON);
    raw.c_lflag &= ~(tcflag_t)(ECHO | ICANON | ISIG | IEXTEN);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) return false;
    active = true;
    atexit(term_stop);
    term_print("\x1b[?1049h\x1b[?25l"); /* écran secondaire, curseur caché */
    term_flush();
    return true;
}

void term_stop(void)
{
    if (!active) return;
    active = false;
    term_print("\x1b[0m\x1b[?25h\x1b[?1049l");
    term_flush();
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &original);
    free(frame);
    frame = NULL;
    frame_capacity = 0;
}

static struct winsize window(void)
{
    struct winsize size = {.ws_row = 24, .ws_col = 80};
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &size);
    if (!size.ws_row || !size.ws_col) size = (struct winsize){.ws_row = 24, .ws_col = 80};
    return size;
}

int term_rows(void) { return window().ws_row; }
int term_columns(void) { return window().ws_col; }

static bool readable(int fd, int timeout_ms)
{
    struct pollfd event = {.fd = fd, .events = POLLIN};
    return poll(&event, 1, timeout_ms) > 0;
}

static int read_byte(void)
{
    unsigned char byte;
    return read(STDIN_FILENO, &byte, 1) == 1 ? byte : KEY_CLOSED;
}

/* La suite d'une touche spéciale : ESC [ A, ESC O A ou ESC [ 5 ~. */
static int read_sequence(void)
{
    if (!readable(STDIN_FILENO, ESCAPE_DELAY_MS)) return KEY_ESCAPE;
    int kind = read_byte();
    if (kind != '[' && kind != 'O') return KEY_ESCAPE;
    int number = 0, byte = read_byte();
    for (; (byte >= '0' && byte <= '9') || byte == ';'; byte = read_byte())
        if (byte != ';') number = number * 10 + byte - '0';
    switch (byte) {
    case 'A': return KEY_UP;
    case 'B': return KEY_DOWN;
    case 'C': return KEY_RIGHT;
    case 'D': return KEY_LEFT;
    case 'H': return KEY_HOME;
    case 'F': return KEY_END;
    case '~': return number == 5 ? KEY_PAGE_UP : number == 6 ? KEY_PAGE_DOWN : KEY_NONE;
    default: return KEY_NONE;
    }
}

int term_key(int timeout_ms, int fd)
{
    struct pollfd events[] = {{.fd = STDIN_FILENO, .events = POLLIN}, {.fd = fd, .events = POLLIN}};
    if (poll(events, 2, timeout_ms) <= 0) return KEY_NONE;
    if (!events[0].revents) return KEY_NETWORK;
    int byte = read_byte();
    if (byte == 3 || byte == 4) return KEY_CLOSED; /* Ctrl-C, Ctrl-D */
    if (byte == '\n') return KEY_ENTER;
    if (byte == 8) return KEY_BACKSPACE;
    return byte == KEY_ESCAPE ? read_sequence() : byte;
}

void term_clear(void) { term_print("\x1b[0m\x1b[H\x1b[2J"); }
void term_at(int row, int column) { term_print("\x1b[%d;%dH", row, column); }
void term_color(uint32_t c) { term_print("\x1b[38;2;%u;%u;%um", c >> 16, c >> 8 & 255, c & 255); }
void term_background(uint32_t c) { term_print("\x1b[48;2;%u;%u;%um", c >> 16, c >> 8 & 255, c & 255); }
void term_bold(bool on) { term_print("\x1b[%dm", on ? 1 : 22); }
void term_reset(void) { term_print("\x1b[0m"); }

void term_cell(const char *text, int width)
{
    int used = 0;
    const char *c = text;
    while (*c && used < width) {
        const char *start = c++;
        while ((*c & 0xc0) == 0x80) c++; /* octets de suite d'un caractère UTF-8 */
        /* Un texte venu d'un autre joueur ne doit pas piloter le terminal. */
        if ((unsigned char)*start < 0x20 || *start == 0x7f) append("?", 1);
        else append(start, (size_t)(c - start));
        used++;
    }
    for (; used < width; used++) append(" ", 1);
}

void term_bar(int value, int max, int width, uint32_t color)
{
    int full = max > 0 ? (value * width + max - 1) / max : 0;
    term_color(color);
    for (int i = 0; i < width; i++) {
        if (i == full) term_color(COLOR_PANEL);
        term_print("█");
    }
    term_reset();
}

static const Portrait *find_portrait(const char *id)
{
    for (int i = 0; i < PORTRAIT_COUNT; i++)
        if (strcmp(PORTRAITS[i].id, id) == 0) return &PORTRAITS[i];
    return &PORTRAITS[0];
}

static uint32_t pixel(const Portrait *portrait, int x, int y)
{
    char digit = portrait->pixels[y * PORTRAIT_WIDTH + x];
    return portrait->colors[digit <= '9' ? digit - '0' : digit - 'a' + 10];
}

int term_portrait(int row, int column, int width, const char *artwork, int visible)
{
    const Portrait *portrait = find_portrait(artwork);
    int pixel_rows = width * PORTRAIT_HEIGHT / PORTRAIT_WIDTH / 2 * 2;
    int shown = width * visible / 100, start = (width - shown) / 2;
    for (int y = 0; y < pixel_rows; y += 2) {
        term_at(row + y / 2, column);
        term_print("%*s", start, "");
        for (int x = 0; x < shown; x++) {
            /* Toute l'image tient dans la largeur montrée : la carte semble pivoter. */
            int px = x * PORTRAIT_WIDTH / shown;
            term_color(pixel(portrait, px, y * PORTRAIT_HEIGHT / pixel_rows));
            term_background(pixel(portrait, px, (y + 1) * PORTRAIT_HEIGHT / pixel_rows));
            term_print("▀");
        }
        term_reset();
        term_print("%*s", width - start - shown, "");
    }
    return pixel_rows / 2;
}
