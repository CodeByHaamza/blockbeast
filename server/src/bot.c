/* Un joueur automatique : il parle le même protocole que le client graphique.
 *
 *     blockbeast-bot <pseudo> [hôte] [port]
 *
 * BB_BOT_TOKEN contient son jeton. BB_BOT_NIVEAU vaut « expert » (il joue ses
 * cinq meilleures cartes) ou « debutant » (ses cinq plus faibles).
 * Il ouvre ses boosters, accepte tous les combats, et n'accepte un échange que
 * s'il y gagne. */
#include <cjson/cJSON.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "linebuf.h"
#include "log.h"
#include "net.h"
#include "rules.h"

typedef struct {
    int fd;
    const char *name;
    bool beginner;
    int deck[DECK_SIZE];
    int deck_count;
} Bot;

static void request(const Bot *bot, const char *action, cJSON *content) { net_request(bot->fd, 0, action, content); }

static int by_value_desc(const void *a, const void *b)
{
    return net_card_value(*(cJSON *const *)b) - net_card_value(*(cJSON *const *)a);
}

static int by_value_asc(const void *a, const void *b) { return by_value_desc(b, a); }

static void choose_deck(Bot *bot, const cJSON *cards)
{
    int count = cJSON_GetArraySize(cards), i = 0;
    const cJSON **sorted = calloc((size_t)count + 1, sizeof *sorted), *card;
    if (!sorted) return;
    cJSON_ArrayForEach(card, cards) sorted[i++] = card;
    qsort(sorted, (size_t)count, sizeof *sorted, bot->beginner ? by_value_asc : by_value_desc);
    bot->deck_count = count < DECK_SIZE ? count : DECK_SIZE;
    for (i = 0; i < bot->deck_count; i++) bot->deck[i] = net_int(sorted[i], "id");
    free(sorted);

    cJSON *content = cJSON_CreateObject();
    cJSON_AddItemToObject(content, "cartes", cJSON_CreateIntArray(bot->deck, bot->deck_count));
    request(bot, "DECK", content);
}

static void answer_battle(Bot *bot, const cJSON *proposal)
{
    cJSON *content = cJSON_CreateObject();
    cJSON_AddNumberToObject(content, "demande", net_int(proposal, "demande"));
    bool ready = bot->deck_count >= TEAM_SIZE;
    if (ready) cJSON_AddItemToObject(content, "cartes", cJSON_CreateIntArray(bot->deck, TEAM_SIZE));
    request(bot, ready ? "ACCEPTER" : "REFUSER", content);
}

static void answer_trade(Bot *bot, const cJSON *proposal)
{
    const cJSON *cards = cJSON_GetObjectItem(proposal, "cartes");
    bool good = net_card_value(cJSON_GetObjectItem(cards, "offerte")) >= net_card_value(cJSON_GetObjectItem(cards, "demandee"));
    cJSON *content = cJSON_CreateObject();
    cJSON_AddNumberToObject(content, "demande", net_int(proposal, "demande"));
    request(bot, good ? "ACCEPTER" : "REFUSER", content);
}

/* Faux si le serveur a refusé la connexion du bot. */
static bool react(Bot *bot, const char *line)
{
    cJSON *message = cJSON_Parse(line);
    const char *action = cJSON_GetStringValue(cJSON_GetObjectItem(message, "action"));
    const cJSON *content = cJSON_GetObjectItem(message, "contenu");
    const cJSON *code = cJSON_GetObjectItem(message, "code");
    bool ok = !code || code->valueint == 200, welcome = true;
    if (!action) action = "";

    if (strcmp(action, "CONNEXION") == 0 && !ok) {
        log_error("%s : %s", bot->name, cJSON_GetStringValue(cJSON_GetObjectItem(content, "message")));
        welcome = false;
    } else if (strcmp(action, "CONNEXION") == 0 || strcmp(action, "PROFIL") == 0) {
        /* Le deck d'abord : un combat peut être proposé à tout instant. */
        request(bot, "COLLECTION", NULL);
        if (net_int(content, "boosters") > 0) request(bot, "BOOSTER", NULL);
    } else if (strcmp(action, "BOOSTER") == 0 || strcmp(action, "COMBAT_RESULTAT") == 0
               || strcmp(action, "ECHANGE_CONCLU") == 0) {
        request(bot, "PROFIL", NULL);
    } else if (strcmp(action, "COLLECTION") == 0 && ok) {
        choose_deck(bot, cJSON_GetObjectItem(content, "cartes"));
    } else if (strcmp(action, "COMBAT_PROPOSE") == 0) {
        answer_battle(bot, content);
    } else if (strcmp(action, "ECHANGE_PROPOSE") == 0) {
        answer_trade(bot, content);
    }
    cJSON_Delete(message);
    return welcome;
}

/* Joue jusqu'à la fin de la connexion. Faux s'il est inutile de réessayer. */
static bool play(Bot *bot, const char *token)
{
    cJSON *credentials = cJSON_CreateObject();
    cJSON_AddStringToObject(credentials, "pseudo", bot->name);
    cJSON_AddStringToObject(credentials, "jetonBot", token);
    request(bot, "CONNEXION", credentials);

    LineBuffer buffer = linebuf_new(ANSWER_MAX_BYTES);
    bool welcome = true;
    while (welcome) {
        char *line;
        LineStatus status = linebuf_next(&buffer, &line);
        if (status == LINE_READY) welcome = react(bot, line);
        else if (status == LINE_TOO_LONG || linebuf_fill(&buffer, bot->fd) <= 0) break;
    }
    linebuf_free(&buffer);
    return welcome;
}

int main(int argc, char **argv)
{
    const char *token = getenv("BB_BOT_TOKEN"), *level = getenv("BB_BOT_NIVEAU");
    if (argc < 2 || !token || !*token) {
        fprintf(stderr, "usage : BB_BOT_TOKEN=... %s <pseudo> [hôte] [port]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *host = argc > 2 ? argv[2] : "127.0.0.1", *port = argc > 3 ? argv[3] : "8080";
    signal(SIGPIPE, SIG_IGN);

    Bot bot = {.name = argv[1], .beginner = level && strcmp(level, "debutant") == 0};
    for (;; sleep(2)) {
        bot.fd = net_connect(host, port);
        if (bot.fd < 0) continue;
        log_info("%s joue sur %s:%s", bot.name, host, port);
        bool retry = play(&bot, token);
        close(bot.fd);
        if (!retry) return EXIT_FAILURE;
    }
}
