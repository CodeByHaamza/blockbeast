/* Le jeu en terminal, côté réseau : une demande attend sa réponse, et les
 * notifications reçues entre-temps sont rangées ici. */
#ifndef BB_LINK_H
#define BB_LINK_H

#include <cjson/cJSON.h>
#include <stdbool.h>

#include "linebuf.h"

#define LINK_MESSAGES 100
#define LINK_REQUESTS 16
#define LINK_ERROR 512

typedef struct {
    int fd;
    int last_id;
    bool closed;
    LineBuffer buffer;
    char me[64];
    char error[LINK_ERROR];              /* pourquoi la dernière demande a échoué */
    char news[LINK_ERROR];               /* la dernière nouvelle à afficher */
    cJSON *messages[LINK_MESSAGES];      /* discussion, du plus ancien au plus récent */
    int message_count;
    cJSON *requests[LINK_REQUESTS];      /* demandes reçues, à accepter ou refuser */
    int request_count;
    cJSON *battle;                       /* combat terminé, pas encore montré */
} Link;

bool link_open(Link *link, const char *host, const char *port);
void link_close(Link *link);

/* Envoie une demande et attend. Rend le contenu, à libérer, ou NULL : `error`
 * dit alors pourquoi. `content` est consommé. */
cJSON *link_call(Link *link, const char *action, cJSON *content);

/* Lit ce qui est arrivé, sans attendre. */
void link_poll(Link *link);

/* Retire et rend la demande d'indice `index`. */
cJSON *link_take_request(Link *link, int index);
cJSON *link_take_battle(Link *link);

#endif
