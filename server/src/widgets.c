#include "widgets.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "net.h"

#define LIST_ROW 4

static const struct {
    const char *key, *label;
    uint32_t color;
} RARITIES[] = {
    {"commun", "Commun", 0x9aa3b5},       {"peu_commun", "Peu commun", 0x4fc07a}, {"rare", "Rare", 0x3d9df2},
    {"epique", "Épique", 0xa865f0},       {"legendaire", "Légendaire", 0xffa62b}, {"mythique", "Mythique", 0xff4f7b},
    {"forgee", "Forgée", 0xd8c3a5},
};

static const char *const FAMILIES[][2] = {
    {"crocs", "Crocs"}, {"cornes", "Cornes"}, {"ecailles", "Écailles"}, {"ailes", "Ailes"}};

static size_t rarity_index(const char *rarity)
{
    size_t last = sizeof RARITIES / sizeof *RARITIES - 1;
    for (size_t i = 0; i < last; i++)
        if (strcmp(RARITIES[i].key, rarity) == 0) return i;
    return last;
}

uint32_t rarity_color(const char *rarity) { return RARITIES[rarity_index(rarity)].color; }
const char *rarity_label(const char *rarity) { return RARITIES[rarity_index(rarity)].label; }

const char *family_label(const char *family)
{
    for (size_t i = 0; i < sizeof FAMILIES / sizeof *FAMILIES; i++)
        if (strcmp(FAMILIES[i][0], family) == 0) return FAMILIES[i][1];
    return "?";
}

const char *card_artwork(const cJSON *card)
{
    static char name[32];
    const char *model = net_text(card, "modele");
    if (*model) return model;
    snprintf(name, sizeof name, "forge-%s", net_text(card, "famille"));
    return name;
}

void widget_header(const Link *link, const char *title)
{
    term_clear();
    term_background(COLOR_PANEL);
    term_color(COLOR_GOLD);
    term_bold(true);
    term_cell("  BlockBeast", 16);
    term_color(COLOR_TEXT);
    term_cell(title, term_columns() - 16 - 20);
    term_bold(false);
    term_color(COLOR_MUTED);
    term_cell(link->me, 20);
    term_reset();
}

void widget_help(const Link *link, const char *help)
{
    int width = term_columns();
    term_at(term_rows() - 1, 1);
    if (link->request_count) {
        char text[128];
        snprintf(text, sizeof text, "  %s attend ta réponse : appuie sur Tab", net_text(link->requests[0], "de"));
        term_background(COLOR_GOLD);
        term_color(0x2a1a00);
        term_cell(text, width);
    } else {
        term_color(COLOR_GOOD);
        term_print("  ");
        term_cell(link->news, width - 2);
    }
    term_reset();
    term_at(term_rows(), 1);
    term_color(COLOR_MUTED);
    term_print("  ");
    term_cell(help, width - 3);
    term_reset();
}

static int mark_position(const List *list, int index)
{
    for (int i = 0; list->max_marks && i < *list->mark_count; i++)
        if (list->marks[i] == index) return i;
    return -1;
}

static void toggle_mark(const List *list, int index)
{
    int position = mark_position(list, index);
    if (position >= 0) {
        --*list->mark_count;
        memmove(list->marks + position, list->marks + position + 1, (size_t)(*list->mark_count - position) * sizeof(int));
    } else if (*list->mark_count < list->max_marks) {
        list->marks[(*list->mark_count)++] = index;
    }
}

static void draw_list(const Link *link, const List *list, int selected, int top, int rows)
{
    widget_header(link, list->title);
    for (int i = top; i < list->count && i < top + rows; i++) {
        int position = mark_position(list, i);
        term_at(LIST_ROW + i - top, 2);
        term_color(COLOR_GOLD);
        term_print("%s", i == selected ? "▶ " : "  ");
        if (i == selected) term_background(COLOR_PANEL);
        if (list->max_marks) {
            term_color(COLOR_GOLD);
            if (position >= 0) term_print(" %d ", position + 1);
            else term_print(" · ");
        }
        term_color(COLOR_TEXT);
        list->draw_item(list->data, i, list->width);
        term_reset();
    }
    if (list->count > rows) {
        term_at(LIST_ROW - 1, 4);
        term_color(COLOR_MUTED);
        term_print("%d / %d", selected + 1, list->count);
        term_reset();
    }
    int column = list->width + (list->max_marks ? 10 : 7);
    if (list->draw_detail && list->count) list->draw_detail(list->data, selected, LIST_ROW, column);
    widget_help(link, list->help);
    term_flush();
}

int widget_choose(Link *link, const List *list)
{
    int selected = list->first < list->count ? list->first : 0, top = 0;
    while (!link->closed) {
        int rows = term_rows() - LIST_ROW - 2;
        if (rows < 1) rows = 1;
        if (selected < top) top = selected;
        if (selected >= top + rows) top = selected - rows + 1;
        draw_list(link, list, selected, top, rows);

        switch (term_key(-1, link->fd)) {
        case KEY_NETWORK:
            link_poll(link);
            if (link->battle) return CHOICE_BACK; /* le combat passe avant tout */
            break;
        case KEY_UP: selected = selected > 0 ? selected - 1 : list->count - 1; break;
        case KEY_DOWN: selected = selected < list->count - 1 ? selected + 1 : 0; break;
        case KEY_PAGE_UP: selected = selected > rows ? selected - rows : 0; break;
        case KEY_PAGE_DOWN: selected = selected + rows < list->count ? selected + rows : list->count - 1; break;
        case KEY_HOME: selected = 0; break;
        case KEY_END: selected = list->count - 1; break;
        case ' ':
            if (list->max_marks) toggle_mark(list, selected);
            break;
        case KEY_RIGHT:
        case KEY_ENTER:
            if (list->count && (!list->max_marks || *list->mark_count >= list->min_marks)) return selected;
            break;
        case '\t':
            if (link->request_count) return CHOICE_REQUESTS;
            break;
        case KEY_CLOSED: link->closed = true; break;
        case KEY_LEFT:
        case KEY_ESCAPE: return CHOICE_BACK;
        default: break;
        }
        if (selected < 0) selected = 0;
    }
    return CHOICE_BACK;
}

void widget_edit(char *text, size_t size, int key)
{
    size_t length = strlen(text);
    if (key == KEY_BACKSPACE && length > 0) {
        /* Un caractère accentué fait plusieurs octets. */
        do length--;
        while (length > 0 && (text[length] & 0xc0) == 0x80);
        text[length] = '\0';
    } else if (key >= ' ' && key < 256 && key != KEY_BACKSPACE && length + 1 < size) {
        text[length] = (char)key;
        text[length + 1] = '\0';
    }
}

bool widget_input(Link *link, int row, const char *label, char *out, size_t size, bool hidden,
                  void (*redraw)(const Link *link))
{
    for (;;) {
        if (redraw) redraw(link);
        term_at(row, 4);
        term_color(COLOR_MUTED);
        term_cell(label, 18);
        term_background(COLOR_PANEL);
        term_color(COLOR_TEXT);
        char shown[256] = "";
        size_t length = strlen(out);
        if (hidden) memset(shown, '*', length < sizeof shown - 1 ? length : sizeof shown - 1);
        term_cell(hidden ? shown : out, term_columns() - 26);
        term_reset();
        term_flush();

        int key = term_key(-1, link->fd);
        if (key == KEY_NETWORK) link_poll(link);
        if (key == KEY_CLOSED) link->closed = true;
        if (link->closed || key == KEY_ESCAPE) return false;
        if (key == KEY_ENTER) return true;
        widget_edit(out, size, key);
    }
}

void widget_message(Link *link, const char *title, const char *text, uint32_t color)
{
    widget_header(link, title);
    term_at(5, 4);
    term_color(color);
    term_cell(text, term_columns() - 6);
    widget_help(link, "Une touche pour continuer");
    term_flush();
    for (int key = KEY_NONE; !link->closed && (key == KEY_NONE || key == KEY_NETWORK);) {
        key = term_key(-1, link->fd);
        if (key == KEY_NETWORK) link_poll(link);
        if (key == KEY_CLOSED) link->closed = true;
    }
}

bool widget_pause(int milliseconds)
{
    term_flush();
    return term_key(milliseconds, -1) != KEY_NONE;
}

void widget_card(int row, int column, int width, const cJSON *card, int visible)
{
    int height = term_portrait(row, column, width, card_artwork(card), visible);
    if (visible < 100) return;
    uint32_t color = rarity_color(net_text(card, "rarete"));
    term_at(row + height, column);
    term_background(color);
    term_color(0x17112b);
    term_bold(true);
    term_print(" ");
    term_cell(net_text(card, "nom"), width - 1);
    term_reset();
    term_at(row + height + 1, column);
    term_color(color);
    term_cell(rarity_label(net_text(card, "rarete")), 12);
    term_color(COLOR_MUTED);
    term_cell(family_label(net_text(card, "famille")), width - 12);
    char stats[96];
    snprintf(stats, sizeof stats, "ATQ %d  DEF %d", net_int(card, "atk"), net_int(card, "def"));
    term_at(row + height + 2, column);
    term_color(COLOR_TEXT);
    term_cell(stats, width);
    snprintf(stats, sizeof stats, "PV %d  VIT %d", net_int(card, "pv"), net_int(card, "vitesse"));
    term_at(row + height + 3, column);
    term_cell(stats, width);
    term_reset();
}
