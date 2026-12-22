#include "net.h"

#include <netdb.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int net_connect(const char *host, const char *port)
{
    struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM}, *found = NULL;
    int fd = -1;
    if (getaddrinfo(host, port, &hints, &found) != 0) return -1;
    for (struct addrinfo *a = found; a && fd < 0; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd >= 0 && connect(fd, a->ai_addr, a->ai_addrlen) != 0) {
            close(fd);
            fd = -1;
        }
    }
    freeaddrinfo(found);
    return fd;
}

void net_request(int fd, int id, const char *action, cJSON *content)
{
    cJSON *message = cJSON_CreateObject();
    cJSON_AddStringToObject(message, "type", "REQUETE");
    if (id) cJSON_AddNumberToObject(message, "id", id);
    cJSON_AddStringToObject(message, "action", action);
    cJSON_AddItemToObject(message, "contenu", content ? content : cJSON_CreateObject());
    char *json = cJSON_PrintUnformatted(message);
    cJSON_Delete(message);
    size_t length = strlen(json);
    json[length] = '\n'; /* la fin de chaîne devient la fin de ligne */
    /* Un échec se verra à la lecture suivante, qui rendra la fin de connexion. */
    for (size_t sent = 0; sent <= length;) {
        ssize_t n = send(fd, json + sent, length + 1 - sent, MSG_NOSIGNAL);
        if (n <= 0) break;
        sent += (size_t)n;
    }
    cJSON_free(json);
}

int net_int(const cJSON *object, const char *key)
{
    const cJSON *item = cJSON_GetObjectItem(object, key);
    return cJSON_IsNumber(item) ? item->valueint : 0;
}

const char *net_text(const cJSON *object, const char *key)
{
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItem(object, key));
    return text ? text : "";
}

int net_card_value(const cJSON *card)
{
    return net_int(card, "atk") + net_int(card, "def") + net_int(card, "pv") / 2 + net_int(card, "vitesse") / 4;
}
