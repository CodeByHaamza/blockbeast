/* Les briques des écrans : en-tête, liste parcourue aux flèches, saisie. */
#ifndef BB_WIDGETS_H
#define BB_WIDGETS_H

#include "link.h"
#include "term.h"

typedef struct {
    const char *title;
    const char *help;      /* touches propres à cet écran */
    int count;
    int width;             /* colonnes de la liste */
    int first;             /* ligne sélectionnée à l'ouverture */
    int max_marks;         /* 0 : une ligne à choisir ; sinon, nombre à cocher */
    int min_marks;
    int *marks;            /* indices cochés, dans l'ordre */
    int *mark_count;
    /* Écrit la ligne `index` sur `width` colonnes. */
    void (*draw_item)(const void *data, int index, int width);
    /* Dessine à droite le détail de la ligne ; peut être NULL. */
    void (*draw_detail)(const void *data, int index, int row, int column);
    const void *data;
} List;

#define CHOICE_BACK (-1)
#define CHOICE_REQUESTS (-2) /* le joueur veut répondre à une demande (Tab) */

/* Fait choisir une ligne aux flèches ; Entrée valide, Espace coche, Échap revient. */
int widget_choose(Link *link, const List *list);

void widget_header(const Link *link, const char *title);
void widget_help(const Link *link, const char *help);

/* Applique une touche à un texte en cours de saisie. */
void widget_edit(char *text, size_t size, int key);

/* Une ligne de saisie. Faux si le joueur appuie sur Échap. `redraw`, facultatif, redessine
 * le reste de l'écran quand le serveur parle. */
bool widget_input(Link *link, int row, const char *label, char *out, size_t size, bool hidden,
                  void (*redraw)(const Link *link));

/* Affiche un message et attend une touche. */
void widget_message(Link *link, const char *title, const char *text, uint32_t color);

/* Pause d'animation. Vrai si le joueur a appuyé sur une touche pour passer. */
bool widget_pause(int milliseconds);

uint32_t rarity_color(const char *rarity);
const char *rarity_label(const char *rarity);
const char *family_label(const char *family);
const char *card_artwork(const cJSON *card);

/* Une carte : portrait sur `width` colonnes, puis nom, rareté et chiffres. */
void widget_card(int row, int column, int width, const cJSON *card, int visible);

#endif
