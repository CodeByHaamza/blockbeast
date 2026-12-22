/* Le terminal : couleurs, touches fléchées, dessin sans scintillement. */
#ifndef BB_TERM_H
#define BB_TERM_H

#include <stdbool.h>
#include <stdint.h>

enum {
    KEY_NONE = 0,     /* rien pendant le délai */
    KEY_ENTER = '\r',
    KEY_ESCAPE = 27,
    KEY_BACKSPACE = 127,
    KEY_UP = 0x1000, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_HOME, KEY_END,
    KEY_NETWORK,      /* le serveur a parlé */
    KEY_CLOSED,       /* plus de terminal */
};

#define COLOR_TEXT 0xf5f0ff
#define COLOR_MUTED 0xada3cf
#define COLOR_GOLD 0xffc93c
#define COLOR_GOOD 0x4fd18b
#define COLOR_BAD 0xff5d6c
#define COLOR_PANEL 0x30265a

/* Passe en plein écran. Le terminal est rendu intact quoi qu'il arrive. */
bool term_start(void);
void term_stop(void);
int term_rows(void);
int term_columns(void);

/* Attend une touche au plus `timeout_ms` (-1 : sans limite), ou une donnée sur
 * `fd` (-1 : aucun). Un caractère UTF-8 est rendu octet par octet. */
int term_key(int timeout_ms, int fd);

/* Tout est préparé en mémoire, puis envoyé d'un coup par term_flush(). */
void term_clear(void);
void term_flush(void);
void term_at(int row, int column); /* à partir de 1 */
void term_color(uint32_t color);
void term_background(uint32_t color);
void term_bold(bool on);
void term_reset(void);
__attribute__((format(printf, 1, 2))) void term_print(const char *format, ...);
/* Écrit `text` sur exactement `width` colonnes, coupé ou complété. */
void term_cell(const char *text, int width);
/* Une jauge de `width` colonnes. */
void term_bar(int value, int max, int width, uint32_t color);

/* Le portrait d'une carte sur `width` colonnes ; rend le nombre de lignes. `visible`, de 0 à
 * 100, n'en montre que la part centrale : c'est ce qui fait tourner la carte sur elle-même. */
int term_portrait(int row, int column, int width, const char *artwork, int visible);

#endif
