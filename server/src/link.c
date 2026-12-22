#include "link.h"

#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "net.h"

#define ANSWER_TIMEOUT_MS 15000

bool link_open(Link *link, const char *host, const char *port)
{
    memset(link, 0, sizeof *link);
    link->buffer = linebuf_new(ANSWER_MAX_BYTES);
    link->fd = net_connect(host, port);
    return link->fd >= 0;
}

void link_close(Link *link)
{
    for (int i = 0; i < link->message_count; i++) cJSON_Delete(link->messages[i]);
    for (int i = 0; i < link->request_count; i++) cJSON_Delete(link->requests[i]);
    cJSON_Delete(link->battle);
    linebuf_free(&link->buffer);
    close(link->fd);
}

/* Ajoute à la fin d'une liste bornée, en oubliant le plus ancien si besoin. */
static void push(cJSON **list, int *count, int max, cJSON *item)
{
    if (*count == max) {
        cJSON_Delete(list[0]);
        memmove(list, list + 1, (size_t)(max - 1) * sizeof *list);
        --*count;
    }
    list[(*count)++] = item;
}

cJSON *link_take_request(Link *link, int index)
{
    cJSON *request = link->requests[index];
    link->request_count--;
    memmove(link->requests + index, link->requests + index + 1, (size_t)(link->request_count - index) * sizeof *link->requests);
    return request;
}

cJSON *link_take_battle(Link *link)
{
    cJSON *battle = link->battle;
    link->battle = NULL;
    return battle;
}

static void forget_request(Link *link, int id)
{
    for (int i = 0; i < link->request_count; i++)
        if (net_int(link->requests[i], "demande") == id) {
            cJSON_Delete(link_take_request(link, i));
            return;
        }
}

static const char *other_player(const Link *link, const cJSON *content)
{
    const char *from = net_text(content, "de");
    return strcasecmp(from, link->me) == 0 ? net_text(content, "vers") : from;
}

static void notified(Link *link, const char *action, const cJSON *content)
{
    if (strcmp(action, "MESSAGE") == 0) {
        push(link->messages, &link->message_count, LINK_MESSAGES, cJSON_Duplicate(content, true));
        snprintf(link->news, sizeof link->news, "%s : %s", net_text(content, "de"), net_text(content, "texte"));
    } else if (strcmp(action, "COMBAT_PROPOSE") == 0 || strcmp(action, "ECHANGE_PROPOSE") == 0) {
        push(link->requests, &link->request_count, LINK_REQUESTS, cJSON_Duplicate(content, true));
    } else if (strcmp(action, "COMBAT_RESULTAT") == 0) {
        cJSON_Delete(link->battle);
        link->battle = cJSON_Duplicate(content, true);
    } else if (strcmp(action, "ECHANGE_CONCLU") == 0) {
        snprintf(link->news, sizeof link->news, "Échange conclu avec %s !", other_player(link, content));
    } else if (strncmp(action, "DEMANDE_", 8) == 0) {
        forget_request(link, net_int(content, "demande"));
        snprintf(link->news, sizeof link->news, "La demande entre toi et %s n'aboutit pas.", other_player(link, content));
    } else if (strcmp(action, "TIRAGE_RARE") == 0 && strcasecmp(net_text(content, "pseudo"), link->me) != 0) {
        snprintf(link->news, sizeof link->news, "%s a tiré %s !", net_text(content, "pseudo"), net_text(content, "carte"));
    }
}

/* Traite les lignes complètes. Rend la réponse à la demande `id` si elle est là. */
static cJSON *drain(Link *link, int id)
{
    char *line;
    LineStatus status;
    while ((status = linebuf_next(&link->buffer, &line)) == LINE_READY) {
        cJSON *message = cJSON_Parse(line);
        if (strcmp(net_text(message, "type"), "NOTIFICATION") == 0)
            notified(link, net_text(message, "action"), cJSON_GetObjectItem(message, "contenu"));
        else if (message && id && net_int(message, "id") == id) return message;
        cJSON_Delete(message);
    }
    if (status == LINE_TOO_LONG) link->closed = true;
    return NULL;
}

/* Faux si rien n'est arrivé avant la fin du délai, ou si la connexion est perdue. */
static bool fill(Link *link, int timeout_ms)
{
    struct pollfd event = {.fd = link->fd, .events = POLLIN};
    if (link->closed || poll(&event, 1, timeout_ms) <= 0) return false;
    if (linebuf_fill(&link->buffer, link->fd) <= 0) link->closed = true;
    return !link->closed;
}

void link_poll(Link *link)
{
    while (fill(link, 0)) drain(link, 0);
}

cJSON *link_call(Link *link, const char *action, cJSON *content)
{
    int id = ++link->last_id;
    net_request(link->fd, id, action, content);
    cJSON *answer = drain(link, id);
    while (!answer && fill(link, ANSWER_TIMEOUT_MS)) answer = drain(link, id);
    if (!answer) {
        snprintf(link->error, sizeof link->error, "Le serveur ne répond plus.");
        return NULL;
    }
    cJSON *result = cJSON_DetachItemFromObject(answer, "contenu");
    if (net_int(answer, "code") != 200) {
        snprintf(link->error, sizeof link->error, "%s", net_text(result, "message"));
        cJSON_Delete(result);
        result = NULL;
    }
    cJSON_Delete(answer);
    return result;
}
