#include "screens.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "blockchain.h"
#include "net.h"
#include "portraits.h"
#include "rules.h"
#include "widgets.h"

#define CARD_LIST_WIDTH 46
#define MIN_ROWS 24
#define MIN_COLUMNS 80
#define HELP_CHOOSE "↑ ↓ choisir   Entrée valider   Échap revenir"
#define HELP_MARK "↑ ↓ parcourir   Espace cocher   Entrée valider   Échap revenir"

static void fail(Link *link) { widget_message(link, "Impossible", link->error, COLOR_BAD); }

static cJSON *with_int(const char *key, int value)
{
    cJSON *content = cJSON_CreateObject();
    cJSON_AddNumberToObject(content, key, value);
    return content;
}

static cJSON *with_text(const char *key, const char *value)
{
    cJSON *content = cJSON_CreateObject();
    cJSON_AddStringToObject(content, key, value);
    return content;
}

/* ------------------------------------------------------------------ cartes */

static void draw_card_item(const void *cards, int index, int width)
{
    const cJSON *card = cJSON_GetArrayItem(cards, index);
    char stats[32];
    snprintf(stats, sizeof stats, "%3d %3d %3d %3d", net_int(card, "atk"), net_int(card, "def"), net_int(card, "pv"), net_int(card, "vitesse"));
    term_color(rarity_color(net_text(card, "rarete")));
    term_print("● ");
    term_color(COLOR_TEXT);
    term_cell(net_text(card, "nom"), width - 21);
    term_color(COLOR_MUTED);
    term_cell(stats, 17);
    term_color(COLOR_GOLD);
    term_cell(cJSON_IsTrue(cJSON_GetObjectItem(card, "dansDeck")) ? "★" : "", 2);
}

/* La plus grande carte qui tienne dans `columns` colonnes et dans la hauteur de l'écran. */
static int card_width(int columns)
{
    int by_height = (term_rows() - 10) * 2 * PORTRAIT_WIDTH / PORTRAIT_HEIGHT;
    int width = columns < by_height ? columns : by_height;
    return width < PORTRAIT_WIDTH ? width : PORTRAIT_WIDTH;
}

static void draw_card_detail(const void *cards, int index, int row, int column)
{
    int width = card_width(term_columns() - column);
    if (width >= 16) widget_card(row, column, width, cJSON_GetArrayItem(cards, index), 100);
}

static cJSON *load_cards(Link *link, const char *username)
{
    cJSON *content = link_call(link, "COLLECTION", with_text("joueur", username));
    if (!content) fail(link);
    return content;
}

static cJSON *cards_of(const cJSON *content) { return cJSON_GetObjectItem(content, "cartes"); }

/* Garde les cartes du deck (`in_deck` vrai) ou les autres. */
static void keep_cards(cJSON *cards, bool in_deck)
{
    for (int i = cJSON_GetArraySize(cards) - 1; i >= 0; i--)
        if (cJSON_IsTrue(cJSON_GetObjectItem(cJSON_GetArrayItem(cards, i), "dansDeck")) != in_deck) cJSON_DeleteItemFromArray(cards, i);
}

static cJSON *marked_ids(const cJSON *cards, const int *marks, int count)
{
    cJSON *ids = cJSON_CreateArray();
    for (int i = 0; i < count; i++)
        cJSON_AddItemToArray(ids, cJSON_CreateNumber(net_int(cJSON_GetArrayItem(cards, marks[i]), "id")));
    return ids;
}

/* Fait cocher de `min` à `max` cartes. Rend leurs numéros, ou NULL. */
static cJSON *mark_cards(Link *link, const char *title, const cJSON *cards, int *marks, int *count, int min, int max)
{
    List list = {.title = title, .help = HELP_MARK, .count = cJSON_GetArraySize(cards), .width = CARD_LIST_WIDTH,
                 .max_marks = max, .min_marks = min, .marks = marks, .mark_count = count,
                 .draw_item = draw_card_item, .draw_detail = draw_card_detail, .data = cards};
    return widget_choose(link, &list) >= 0 ? marked_ids(cards, marks, *count) : NULL;
}

static void screen_collection(Link *link)
{
    cJSON *content = load_cards(link, "");
    if (!content) return;
    List list = {.title = "Ma collection       ATQ DEF PV VIT", .help = "↑ ↓ parcourir   Échap revenir", .count = cJSON_GetArraySize(cards_of(content)),
                 .width = CARD_LIST_WIDTH, .draw_item = draw_card_item, .draw_detail = draw_card_detail, .data = cards_of(content)};
    while (widget_choose(link, &list) >= 0) {}
    cJSON_Delete(content);
}

static void screen_deck(Link *link)
{
    cJSON *content = load_cards(link, "");
    if (!content) return;
    const cJSON *cards = cards_of(content);
    int marks[DECK_SIZE] = {0}, count = 0;
    for (int i = 0; i < cJSON_GetArraySize(cards) && count < DECK_SIZE; i++)
        if (cJSON_IsTrue(cJSON_GetObjectItem(cJSON_GetArrayItem(cards, i), "dansDeck"))) marks[count++] = i;
    cJSON *ids = mark_cards(link, "Mon deck : cinq cartes au plus", cards, marks, &count, 0, DECK_SIZE);
    if (ids) {
        cJSON *order = cJSON_CreateObject();
        cJSON_AddItemToObject(order, "cartes", ids);
        cJSON *answer = link_call(link, "DECK", order);
        if (answer) snprintf(link->news, sizeof link->news, "Deck enregistré.");
        else fail(link);
        cJSON_Delete(answer);
    }
    cJSON_Delete(content);
}

static void screen_recycle(Link *link)
{
    cJSON *content = load_cards(link, "");
    if (!content) return;
    int marks[RECYCLE_SIZE] = {0}, count = 0;
    keep_cards(cards_of(content), false);
    cJSON *ids = mark_cards(link, "Rendre cinq cartes contre un booster", cards_of(content), marks, &count, RECYCLE_SIZE, RECYCLE_SIZE);
    if (ids) {
        cJSON *order = cJSON_CreateObject();
        cJSON_AddItemToObject(order, "cartes", ids);
        cJSON *answer = link_call(link, "RECYCLER", order);
        if (answer) snprintf(link->news, sizeof link->news, "Cinq cartes rendues : un booster t'attend.");
        else fail(link);
        cJSON_Delete(answer);
    }
    cJSON_Delete(content);
}

/* ----------------------------------------------------------------- booster */

static void draw_pack(int shift, uint32_t light, int glow)
{
    static const char *const PACK[] = {
        "▟▙▟▙▟▙▟▙▟▙▟▙", "████████████", "            ", "     ▄▄     ", "   ▄████▄   ", "   ▀████▀   ",
        "     ▀▀     ", " BlockBeast ", "            ", "▜▛▜▛▜▛▜▛▜▛▜▛"};
    int row = term_rows() / 2 - 5, column = term_columns() / 2 - 6 + shift;
    for (int ring = glow; ring > 0; ring--) {
        term_color(light);
        for (int y = -ring; y < 10 + ring; y++) {
            term_at(row + y, term_columns() / 2 - 6 - 2 * ring);
            term_print("%s", (y + ring) % 2 ? "░" : "▒");
            term_at(row + y, term_columns() / 2 + 5 + 2 * ring);
            term_print("%s", (y + ring) % 2 ? "▒" : "░");
        }
    }
    for (int y = 0; y < 10; y++) {
        term_at(row + y, column);
        bool edge = y < 2 || y == 9;
        term_color(edge ? 0xffb347 : 0xffe9b0);
        if (!edge) term_background(0x9a2f8a - (uint32_t)y * 0x080400);
        term_print("%s", PACK[y]);
        term_reset();
    }
}

/* Le paquet tremble de plus en plus fort, éclairé par la meilleure carte. */
static bool shake_pack(const Link *link, uint32_t light)
{
    for (int i = 0; i < 24; i++) {
        int force = i / 8 + 1;
        widget_header(link, "Ouverture d'un booster");
        draw_pack(i % 2 ? force : -force, light, i / 8 + (i % 8 > 3));
        if (widget_pause(i % 8 == 7 ? 220 : 45)) return false;
    }
    for (int width = 4; width < term_columns(); width += 14) { /* l'éclair */
        term_clear();
        term_background(light);
        for (int y = 1; y <= term_rows(); y++) {
            term_at(y, (term_columns() - width) / 2 + 1);
            term_cell("", width);
        }
        term_reset();
        if (widget_pause(22)) return false;
    }
    return true;
}

static void flip_card(const Link *link, const cJSON *cards, int index)
{
    static const int ANGLES[] = {5, 25, 50, 75, 100};
    const cJSON *card = cJSON_GetArrayItem(cards, index);
    int width = card_width(term_columns()), column = (term_columns() - width) / 2 + 1;
    char title[64];
    snprintf(title, sizeof title, "Carte %d sur %d", index + 1, cJSON_GetArraySize(cards));
    for (size_t i = 0; i < sizeof ANGLES / sizeof *ANGLES; i++) {
        widget_header(link, title);
        widget_card(4, column, width, card, ANGLES[i]);
        widget_pause(60);
    }
    /* Une pluie d'étincelles, d'autant plus dense que la carte est rare. */
    int sparks = net_card_value(card) / 6;
    term_color(rarity_color(net_text(card, "rarete")));
    for (int i = 0; i < sparks; i++) {
        int x = rand() % (term_columns() - 2) + 1, y = rand() % (term_rows() - 5) + 3;
        if (x >= column - 1 && x <= column + width) continue;
        term_at(y, x);
        term_print("%s", i % 3 ? "·" : "✦");
        if (i % 4 == 0) widget_pause(12);
    }
    term_reset();
    widget_help(link, "Une touche pour continuer");
    term_flush();
}

static int wait_key(void)
{
    int key = KEY_NONE;
    while (key == KEY_NONE) key = term_key(-1, -1);
    return key;
}

static void screen_booster(Link *link)
{
    cJSON *content = link_call(link, "BOOSTER", NULL);
    if (!content) {
        fail(link);
        return;
    }
    const cJSON *cards = cards_of(content), *card, *best = cJSON_GetArrayItem(cards, 0);
    cJSON_ArrayForEach(card, cards) {
        if (net_card_value(card) > net_card_value(best)) best = card;
    }
    shake_pack(link, rarity_color(net_text(best, "rarete")));
    for (int i = 0; i < cJSON_GetArraySize(cards) && !link->closed; i++) {
        flip_card(link, cards, i);
        if (wait_key() == KEY_CLOSED) link->closed = true;
    }
    cJSON_Delete(content);
}

/* ------------------------------------------------------------------- forge */

static void screen_forge(Link *link)
{
    static const char *const FAMILIES[] = {"crocs", "cornes", "ecailles", "ailes"};
    static const char *const LABELS[] = {"Nom", "Famille", "Attaque", "Défense", "Points de vie", "Vitesse"};
    static const char *const KEYS[] = {"", "", "atk", "def", "pv", "vitesse"};
    static const int MIN[] = {0, 0, FORGE_ATK_MIN, FORGE_DEF_MIN, FORGE_HP_MIN, FORGE_SPEED_MIN};
    static const int MAX[] = {0, 3, FORGE_ATK_MAX, FORGE_DEF_MAX, FORGE_HP_MAX, FORGE_SPEED_MAX};
    int values[] = {0, 0, 45, 30, 90, 60}, field = 0;
    char name[CARD_NAME_BYTES] = "";

    while (!link->closed) {
        ForgeOrder order = {.name = name, .family = FAMILIES[values[1]], .atk = values[2], .def = values[3], .hp = values[4], .speed = values[5]};
        cJSON *card = cJSON_CreateObject();
        cJSON_AddStringToObject(card, "nom", *name ? name : "Sans nom");
        cJSON_AddStringToObject(card, "famille", order.family);
        cJSON_AddStringToObject(card, "rarete", "forgee");
        for (int i = 2; i < 6; i++) cJSON_AddNumberToObject(card, KEYS[i], values[i]);

        widget_header(link, "Forger une créature");
        for (int i = 0; i < 6; i++) {
            term_at(4 + 2 * i, 2);
            term_color(COLOR_GOLD);
            term_print("%s", i == field ? "▶ " : "  ");
            term_color(COLOR_MUTED);
            term_cell(LABELS[i], 15);
            term_color(COLOR_TEXT);
            if (i == 0) {
                term_background(COLOR_PANEL);
                term_cell(name, 24);
            } else if (i == 1) term_print("◀ %s ▶", family_label(order.family));
            else {
                term_print("%3d ", values[i]);
                term_bar(values[i], MAX[i], 20, COLOR_GOLD);
            }
            term_reset();
        }
        int cost = forge_cost(&order);
        term_at(17, 4);
        term_color(cost > FORGE_BUDGET ? COLOR_BAD : COLOR_GOOD);
        term_print("Budget %d / %d%s", cost, FORGE_BUDGET, cost > FORGE_BUDGET ? " : trop puissante" : "");
        term_reset();
        widget_card(4, 46, card_width(term_columns() - 46), card, 100);
        cJSON_Delete(card);
        widget_help(link, "↑ ↓ champ   ← → régler   Entrée forger (1 booster)   Échap revenir");
        term_flush();

        int key = term_key(-1, link->fd);
        if (key == KEY_NETWORK) link_poll(link);
        else if (key == KEY_CLOSED) link->closed = true;
        else if (key == KEY_ESCAPE) return;
        else if (key == KEY_UP) field = (field + 5) % 6;
        else if (key == KEY_DOWN || key == '\t') field = (field + 1) % 6;
        else if (field && (key == KEY_LEFT || key == KEY_RIGHT)) {
            int step = field == 4 ? 5 : 1;
            values[field] += key == KEY_RIGHT ? step : -step;
            if (values[field] < MIN[field]) values[field] = MIN[field];
            if (values[field] > MAX[field]) values[field] = MAX[field];
        } else if (key == KEY_ENTER) {
            cJSON *content = with_text("nom", name);
            cJSON_AddStringToObject(content, "famille", order.family);
            for (int i = 2; i < 6; i++) cJSON_AddNumberToObject(content, KEYS[i], values[i]);
            cJSON *answer = link_call(link, "CREER_CARTE", content);
            if (answer) {
                flip_card(link, cards_of(answer), 0);
                cJSON_Delete(answer);
                if (wait_key() == KEY_CLOSED) link->closed = true;
                return;
            }
            fail(link);
        } else if (field == 0) widget_edit(name, sizeof name, key);
    }
}

/* ----------------------------------------------------------------- joueurs */

static void draw_player(const void *players, int index, int width)
{
    const cJSON *player = cJSON_GetArrayItem(players, index);
    term_color(COLOR_TEXT);
    term_cell(net_text(player, "pseudo"), width - 6);
    term_color(COLOR_MUTED);
    term_cell(cJSON_IsTrue(cJSON_GetObjectItem(player, "bot")) ? "bot" : "", 6);
}

/* Fait choisir un joueur connecté. Faux si aucun n'est choisi. */
static bool choose_player(Link *link, const char *title, char *out, size_t size)
{
    cJSON *content = link_call(link, "JOUEURS", NULL);
    cJSON *players = cJSON_GetObjectItem(content, "joueurs");
    for (int i = cJSON_GetArraySize(players) - 1; i >= 0; i--)
        if (strcmp(net_text(cJSON_GetArrayItem(players, i), "pseudo"), link->me) == 0) cJSON_DeleteItemFromArray(players, i);
    int choice = CHOICE_BACK;
    if (!content) fail(link);
    else if (cJSON_GetArraySize(players) == 0) widget_message(link, title, "Personne d'autre n'est connecté.", COLOR_MUTED);
    else {
        List list = {.title = title, .help = HELP_CHOOSE, .count = cJSON_GetArraySize(players), .width = 30, .draw_item = draw_player, .data = players};
        choice = widget_choose(link, &list);
        if (choice >= 0) snprintf(out, size, "%s", net_text(cJSON_GetArrayItem(players, choice), "pseudo"));
    }
    cJSON_Delete(content);
    return choice >= 0;
}

/* ------------------------------------------------------------------ combat */

/* Trois cartes du deck, ou NULL. */
static cJSON *choose_team(Link *link)
{
    cJSON *content = load_cards(link, "");
    if (!content) return NULL;
    keep_cards(cards_of(content), true);
    int marks[TEAM_SIZE] = {0, 1, 2}, count = cJSON_GetArraySize(cards_of(content));
    if (count > TEAM_SIZE) count = TEAM_SIZE;
    cJSON *team = mark_cards(link, "Ton équipe : trois cartes, dans l'ordre d'entrée", cards_of(content), marks, &count, TEAM_SIZE, TEAM_SIZE);
    cJSON_Delete(content);
    return team;
}

typedef struct {
    const char *name;
    const cJSON *team;
    const cJSON *active;
    int hp[TEAM_SIZE];
} Camp;

static int team_index(const Camp *camp, int card_id)
{
    for (int i = 0; i < TEAM_SIZE; i++)
        if (net_int(cJSON_GetArrayItem(camp->team, i), "id") == card_id) return i;
    return 0;
}

static void draw_camp(const Camp *camp, int column, int width, uint32_t color)
{
    int row = 3, active = team_index(camp, net_int(camp->active, "id"));
    term_at(row, column);
    term_color(color);
    term_bold(true);
    term_cell(camp->name, width - 2 * TEAM_SIZE);
    term_bold(false);
    for (int i = 0; i < TEAM_SIZE; i++) {
        term_color(camp->hp[i] ? rarity_color(net_text(cJSON_GetArrayItem(camp->team, i), "rarete")) : COLOR_PANEL);
        term_print("%s", i == active ? "◆ " : "● ");
    }
    widget_card(row + 1, column, width, camp->active, 100);
    int foot = row + 1 + width * PORTRAIT_HEIGHT / PORTRAIT_WIDTH / 2 + 4;
    term_at(foot, column);
    term_bar(camp->hp[active], net_int(camp->active, "pv"), width - 8, camp->hp[active] * 3 < net_int(camp->active, "pv") ? COLOR_BAD : COLOR_GOOD);
    term_print(" %3d PV", camp->hp[active]);
}

/* Ni l'un ni l'autre camp ne s'avance. */
#define NOBODY 2

static void draw_battle(const Link *link, const Camp camps[2], int my_side, int lunge, const char *comment, uint32_t color)
{
    int gap = 12, width = card_width((term_columns() - gap - 6) / 2), left = (term_columns() - 2 * width - gap) / 2 + 1;
    widget_header(link, "Combat");
    /* Celui qui frappe s'avance de quelques colonnes. */
    draw_camp(&camps[my_side], left + (lunge == my_side ? 4 : 0), width, COLOR_GOLD);
    draw_camp(&camps[1 - my_side], left + width + gap - (lunge == 1 - my_side ? 4 : 0), width, COLOR_TEXT);
    term_at(9, left + width + gap / 2 - 1);
    term_color(COLOR_GOLD);
    term_bold(true);
    term_print("VS");
    term_reset();
    term_at(term_rows() - 3, 4);
    term_color(color);
    term_cell(comment, term_columns() - 6);
    widget_help(link, "Une touche pour aller au résultat");
}

static void show_battle(Link *link, cJSON *battle)
{
    const cJSON *teams = cJSON_GetObjectItem(battle, "equipes"), *strike;
    int my_side = strcmp(net_text(battle, "attaquant"), link->me) == 0 ? 0 : 1;
    Camp camps[2] = {{.name = net_text(battle, "attaquant")}, {.name = net_text(battle, "defenseur")}};
    for (int side = 0; side < 2; side++) {
        camps[side].team = cJSON_GetArrayItem(teams, side);
        camps[side].active = cJSON_GetArrayItem(camps[side].team, 0);
        for (int i = 0; i < TEAM_SIZE; i++) camps[side].hp[i] = net_int(cJSON_GetArrayItem(camps[side].team, i), "pv");
    }
    draw_battle(link, camps, my_side, NOBODY, "Le combat commence !", COLOR_TEXT);
    bool skipped = widget_pause(900);

    cJSON_ArrayForEach(strike, cJSON_GetObjectItem(battle, "coups")) {
        int side = net_int(strike, "camp") ? 1 : 0;
        Camp *attacker = &camps[side], *target = &camps[1 - side];
        int struck = team_index(target, net_int(strike, "cible"));
        attacker->active = cJSON_GetArrayItem(attacker->team, team_index(attacker, net_int(strike, "attaquant")));
        target->active = cJSON_GetArrayItem(target->team, struck);
        target->hp[struck] = net_int(strike, "pvRestants");
        if (skipped) continue;

        bool critical = cJSON_IsTrue(cJSON_GetObjectItem(strike, "critique"));
        char comment[256];
        snprintf(comment, sizeof comment, "%s frappe %s : -%d%s%s", net_text(attacker->active, "nom"), net_text(target->active, "nom"),
                 net_int(strike, "degats"), critical ? "  COUP CRITIQUE" : "", target->hp[struck] ? "" : "  K.-O. !");
        uint32_t color = critical ? COLOR_GOLD : side == my_side ? COLOR_GOOD : COLOR_BAD;
        draw_battle(link, camps, my_side, side, comment, color);
        skipped = widget_pause(170);
        if (skipped) continue;
        draw_battle(link, camps, my_side, NOBODY, comment, color);
        skipped = widget_pause(target->hp[struck] ? 480 : 1000);
    }
    bool won = net_int(battle, "campGagnant") == my_side;
    char verdict[128];
    snprintf(verdict, sizeof verdict, won ? "Victoire ! Tu gagnes un booster. (bloc %d)" : "Défaite. Change d'équipe et retente ta chance. (bloc %d)", net_int(battle, "bloc"));
    draw_battle(link, camps, my_side, NOBODY, verdict, won ? COLOR_GOLD : COLOR_BAD);
    widget_help(link, "Une touche pour continuer");
    term_flush();
    if (wait_key() == KEY_CLOSED) link->closed = true;
    cJSON_Delete(battle);
}

/* Attend l'issue d'un combat que l'on vient de lancer ou d'accepter. */
static void await_battle(Link *link)
{
    link->news[0] = '\0';
    while (!link->battle && !link->closed && !link->news[0]) {
        widget_header(link, "Combat");
        term_at(5, 4);
        term_print("En attente de l'adversaire...");
        widget_help(link, "Échap : retourner au menu, le combat s'affichera s'il est accepté");
        term_flush();
        int key = term_key(-1, link->fd);
        if (key == KEY_NETWORK) link_poll(link);
        if (key == KEY_CLOSED) link->closed = true;
        if (key == KEY_ESCAPE) return;
    }
}

static void screen_battle(Link *link)
{
    char opponent[64];
    if (!choose_player(link, "Qui défier ?", opponent, sizeof opponent)) return;
    cJSON *team = choose_team(link);
    if (!team) return;
    cJSON *content = with_text("adversaire", opponent);
    cJSON_AddItemToObject(content, "cartes", team);
    cJSON *answer = link_call(link, "COMBAT", content);
    if (answer) await_battle(link);
    else fail(link);
    cJSON_Delete(answer);
}

/* ------------------------------------------------------------------ marché */

/* Fait choisir une carte. Rend son numéro, ou 0. */
static int choose_card(Link *link, const char *title, const char *owner)
{
    cJSON *content = load_cards(link, owner);
    if (!content) return 0;
    const cJSON *cards = cards_of(content);
    List list = {.title = title, .help = HELP_CHOOSE, .count = cJSON_GetArraySize(cards), .width = CARD_LIST_WIDTH,
                 .draw_item = draw_card_item, .draw_detail = draw_card_detail, .data = cards};
    int choice = widget_choose(link, &list);
    int id = choice >= 0 ? net_int(cJSON_GetArrayItem(cards, choice), "id") : 0;
    cJSON_Delete(content);
    return id;
}

static void screen_trade(Link *link)
{
    char partner[64];
    int offered, wanted;
    if (!choose_player(link, "Échanger avec qui ?", partner, sizeof partner)) return;
    if (!(wanted = choose_card(link, "Quelle carte veux-tu ?", partner))) return;
    if (!(offered = choose_card(link, "Que donnes-tu en échange ?", ""))) return;
    cJSON *content = with_text("receveur", partner);
    cJSON_AddNumberToObject(content, "carteOfferte", offered);
    cJSON_AddNumberToObject(content, "carteDemandee", wanted);
    cJSON *answer = link_call(link, "ECHANGE", content);
    if (answer) snprintf(link->news, sizeof link->news, "Proposition envoyée à %s.", partner);
    else fail(link);
    cJSON_Delete(answer);
}

/* ---------------------------------------------------------- demandes reçues */

static void draw_text(const void *lines, int index, int width) { term_cell(((const char *const *)lines)[index], width); }

static void screen_request(Link *link)
{
    if (!link->request_count) return;
    cJSON *request = link_take_request(link, 0);
    bool battle = strcmp(net_text(request, "genre"), "COMBAT") == 0;
    const cJSON *cards = cJSON_GetObjectItem(request, "cartes");
    char title[128], offer[160];
    snprintf(title, sizeof title, battle ? "%s te défie" : "%s propose un échange", net_text(request, "de"));
    snprintf(offer, sizeof offer, "Accepter : je reçois %s, je donne %s", net_text(cJSON_GetObjectItem(cards, "offerte"), "nom"),
             net_text(cJSON_GetObjectItem(cards, "demandee"), "nom"));
    const char *const choices[] = {battle ? "Accepter et choisir mon équipe" : offer, "Refuser"};
    List list = {.title = title, .help = HELP_CHOOSE, .count = 2, .width = 74, .draw_item = draw_text, .data = choices};

    bool accepted = widget_choose(link, &list) == 0;
    cJSON *content = with_int("demande", net_int(request, "demande"));
    if (accepted && battle) {
        cJSON *team = choose_team(link);
        if (team) cJSON_AddItemToObject(content, "cartes", team);
        else accepted = false;
    }
    cJSON *answer = link_call(link, accepted ? "ACCEPTER" : "REFUSER", content);
    if (!answer) fail(link);
    else if (accepted && battle) await_battle(link);
    cJSON_Delete(answer);
    cJSON_Delete(request);
}

/* -------------------------------------------------------------- classement */

static void draw_rank(const void *players, int index, int width)
{
    const cJSON *player = cJSON_GetArrayItem(players, index);
    char score[40];
    snprintf(score, sizeof score, "%d V  %d D", net_int(player, "victoires"), net_int(player, "defaites"));
    term_color(COLOR_GOLD);
    term_print("%2d ", index + 1);
    term_color(COLOR_TEXT);
    term_cell(net_text(player, "pseudo"), width - 17);
    term_color(COLOR_MUTED);
    term_cell(score, 14);
}

static void screen_ranking(Link *link)
{
    cJSON *content = link_call(link, "CLASSEMENT", NULL);
    const cJSON *players = cJSON_GetObjectItem(content, "joueurs");
    if (!content) fail(link);
    else if (cJSON_GetArraySize(players) == 0) widget_message(link, "Classement", "Aucun combat pour l'instant : la première place est libre.", COLOR_MUTED);
    else {
        List list = {.title = "Classement", .help = "Échap revenir", .count = cJSON_GetArraySize(players), .width = 40, .draw_item = draw_rank, .data = players};
        widget_choose(link, &list);
    }
    cJSON_Delete(content);
}

/* ------------------------------------------------------------------ chaîne */

/* L'empreinte est recalculée ici : le joueur n'a pas à croire le serveur. */
static bool is_intact(const cJSON *item)
{
    Block block = {.id = net_int(item, "id"), .actor_id = net_int(item, "idAuteur"), .payload = net_text(item, "contenu"),
                   .timestamp = (int64_t)cJSON_GetNumberValue(cJSON_GetObjectItem(item, "horodatage")),
                   .nonce = (int64_t)cJSON_GetNumberValue(cJSON_GetObjectItem(item, "nonce"))};
    char hash[HASH_HEX + 1];
    snprintf(block.prev_hash, sizeof block.prev_hash, "%s", net_text(item, "precedent"));
    block_hash(&block, hash);
    return strcmp(hash, net_text(item, "hash")) == 0;
}

static void draw_block(const void *blocks, int index, int width)
{
    const cJSON *item = cJSON_GetArrayItem(blocks, index);
    term_color(is_intact(item) ? COLOR_GOOD : COLOR_BAD);
    term_print("■ ");
    term_color(COLOR_TEXT);
    term_print("%-6d", net_int(item, "id"));
    term_color(COLOR_MUTED);
    term_cell(net_text(item, "auteur"), width - 8);
}

static void draw_block_detail(const void *blocks, int index, int row, int column)
{
    const cJSON *item = cJSON_GetArrayItem(blocks, index);
    const char *payload = net_text(item, "contenu"), *hash = net_text(item, "hash"), *previous = net_text(item, "precedent");
    int width = term_columns() - column - 1, line = 0;
    if (width < 34) return;
    term_at(row + line++, column);
    term_color(COLOR_MUTED);
    term_print("précédent");
    term_color(COLOR_TEXT);
    for (int i = 0; i < 2; i++) { term_at(row + line++, column); term_print("%.32s", previous + 32 * i); }
    term_at(row + line++, column);
    term_color(COLOR_MUTED);
    term_print("empreinte (nonce %d)", net_int(item, "nonce"));
    term_color(COLOR_GOLD);
    for (int i = 0; i < 2; i++) { term_at(row + line++, column); term_print("%.32s", hash + 32 * i); }
    term_at(row + line, column);
    term_color(is_intact(item) ? COLOR_GOOD : COLOR_BAD);
    term_print("%s", is_intact(item) ? "recalculée ici : identique" : "recalculée ici : DIFFÉRENTE");
    line += 2;
    term_color(COLOR_TEXT);
    /* Coupé par octets : un accent à cheval sur deux lignes passe à la suivante. */
    for (size_t at = 0, length = strlen(payload); at < length && row + line < term_rows() - 2; line++) {
        size_t cut = at + (size_t)width < length ? (size_t)width : length - at;
        while (cut > 1 && (payload[at + cut] & 0xc0) == 0x80) cut--;
        char part[512];
        snprintf(part, sizeof part, "%.*s", (int)cut, payload + at);
        term_at(row + line, column);
        term_cell(part, width);
        at += cut;
    }
    term_reset();
}

static void screen_chain(Link *link)
{
    cJSON *content = link_call(link, "BLOCS", with_int("limite", 50));
    if (!content) {
        fail(link);
        return;
    }
    const cJSON *blocks = cJSON_GetObjectItem(content, "blocs");
    List list = {.title = "La chaîne", .help = "↑ ↓ parcourir   Entrée contrôler toute la chaîne   Échap revenir",
                 .count = cJSON_GetArraySize(blocks), .width = 28, .draw_item = draw_block, .draw_detail = draw_block_detail, .data = blocks};
    while ((list.first = widget_choose(link, &list)) >= 0) {
        cJSON *verdict = link_call(link, "VERIFIER", NULL);
        if (!verdict) fail(link);
        else if (cJSON_IsTrue(cJSON_GetObjectItem(verdict, "valide")))
            snprintf(link->news, sizeof link->news, "%d blocs relus par le serveur : chaîne intacte.", net_int(verdict, "blocs"));
        else snprintf(link->news, sizeof link->news, "Bloc %d : %s", net_int(verdict, "blocFautif"), net_text(verdict, "message"));
        cJSON_Delete(verdict);
    }
    cJSON_Delete(content);
}

/* -------------------------------------------------------------- discussion */

static void draw_chat(const Link *link)
{
    int rows = term_rows() - 8, first = link->message_count > rows ? link->message_count - rows : 0;
    widget_header(link, "Discussion");
    for (int i = first; i < link->message_count; i++) {
        term_at(3 + i - first, 4);
        term_color(COLOR_GOLD);
        term_cell(net_text(link->messages[i], "de"), 17);
        term_color(COLOR_TEXT);
        term_cell(net_text(link->messages[i], "texte"), term_columns() - 23);
    }
    widget_help(link, "Entrée envoyer   Échap revenir");
}

static void screen_chat(Link *link)
{
    char text[600] = "";
    while (widget_input(link, term_rows() - 3, "Message", text, sizeof text, false, draw_chat)) {
        if (!*text) continue;
        cJSON *answer = link_call(link, "MESSAGE", with_text("texte", text));
        if (answer) *text = '\0';
        else fail(link);
        cJSON_Delete(answer);
    }
    link->news[0] = '\0';
}

/* ------------------------------------------------------------ menu, entrée */

static const struct {
    const char *title, *hint;
    void (*open)(Link *link);
} MENU[] = {
    {"Ouvrir un booster", "Trois cartes, dont une peu commune ou mieux.", screen_booster},
    {"Combattre", "Trois cartes contre trois. La victoire rapporte un booster.", screen_battle},
    {"Ma collection", "Toutes tes cartes, portraits compris.", screen_collection},
    {"Mon deck", "Les cinq cartes que tu emmènes au combat.", screen_deck},
    {"Forger une créature", "La tienne, avec son nom. Coûte un booster.", screen_forge},
    {"Échanger", "Une carte contre une carte.", screen_trade},
    {"Recycler", "Cinq cartes en trop contre un booster.", screen_recycle},
    {"Classement", "Qui gagne le plus.", screen_ranking},
    {"La chaîne", "Chaque action, gravée et vérifiable.", screen_chain},
    {"Discussion", "Parler à tout le monde.", screen_chat},
    {"Quitter", "À bientôt !", NULL},
};

static void draw_menu_item(const void *data, int index, int width)
{
    (void)data;
    term_cell(MENU[index].title, width);
}

static void draw_menu_detail(const void *profile, int index, int row, int column)
{
    int width = term_columns() - column - 1;
    if (width < 20) return;
    term_at(row, column);
    term_color(COLOR_TEXT);
    term_cell(MENU[index].hint, width);
    term_at(row + 2, column);
    term_color(COLOR_GOLD);
    term_print("%d", net_int(profile, "boosters"));
    term_color(COLOR_MUTED);
    term_print(" boosters   ");
    term_color(COLOR_GOLD);
    term_print("%d", net_int(profile, "victoires"));
    term_color(COLOR_MUTED);
    term_print(" victoires   ");
    term_color(COLOR_GOLD);
    term_print("%d", net_int(profile, "modeles"));
    term_color(COLOR_MUTED);
    term_print(" créatures sur 52");
    /* Un visage différent pour chaque ligne du menu. */
    static const char *const FACES[] = {"C052", "C029", "C028", "C016", "forge-crocs", "C045", "C010", "C050", "C041", "C005", "C039"};
    if (term_rows() - row - 6 >= 12) term_portrait(row + 4, column, card_width(width), FACES[index], 100);
}

void screen_home(Link *link)
{
    int first = 0;
    while (!link->closed) {
        if (link->battle) {
            show_battle(link, link_take_battle(link));
            continue;
        }
        cJSON *profile = link_call(link, "PROFIL", NULL);
        if (!profile) return;
        List list = {.title = "Menu", .help = "↑ ↓ choisir   Entrée ouvrir   Échap quitter", .count = sizeof MENU / sizeof *MENU, .width = 24,
                     .first = first, .draw_item = draw_menu_item, .draw_detail = draw_menu_detail, .data = profile};
        int choice = widget_choose(link, &list);
        cJSON_Delete(profile);
        if (choice == CHOICE_REQUESTS) screen_request(link);
        else if (choice >= 0) {
            if (!MENU[choice].open) return;
            first = choice;
            link->news[0] = '\0';
            MENU[choice].open(link);
        } else if (!link->battle) return;
    }
}

static bool identify(Link *link, bool registering)
{
    char username[64] = "", password[160] = "";
    widget_header(link, registering ? "Créer un compte" : "Se connecter");
    widget_help(link, "Entrée valider   Échap revenir");
    if (!widget_input(link, 5, "Pseudo", username, sizeof username, false, NULL)) return false;
    if (!widget_input(link, 7, "Mot de passe", password, sizeof password, true, NULL)) return false;
    cJSON *content = with_text("pseudo", username);
    cJSON_AddStringToObject(content, "motDePasse", password);
    cJSON *profile = link_call(link, registering ? "INSCRIPTION" : "CONNEXION", content);
    if (!profile) {
        fail(link);
        return false;
    }
    snprintf(link->me, sizeof link->me, "%s", net_text(profile, "pseudo"));
    cJSON_Delete(profile);
    return true;
}

static void draw_welcome(const void *data, int index, int row, int column)
{
    (void)data;
    static const char *const FACES[] = {"C050", "C051", "C013"};
    int width = term_columns() - column - 1;
    if (width >= 20) term_portrait(row, column, card_width(width), FACES[index], 100);
}

bool screen_login(Link *link)
{
    static const char *const CHOICES[] = {"Se connecter", "Créer un compte", "Quitter"};
    srand((unsigned)time(NULL));
    if (term_rows() < MIN_ROWS || term_columns() < MIN_COLUMNS)
        widget_message(link, "Terminal trop petit", "Agrandis la fenêtre à 80 colonnes sur 24 lignes pour tout voir.", COLOR_GOLD);
    List list = {.title = "Bienvenue", .help = HELP_CHOOSE, .count = 3, .width = 24, .draw_item = draw_text, .draw_detail = draw_welcome, .data = CHOICES};
    while (!link->closed) {
        list.first = widget_choose(link, &list);
        if (list.first < 0 || list.first == 2) return false;
        if (identify(link, list.first == 1)) return true;
    }
    return false;
}
