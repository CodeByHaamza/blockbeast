/* Les joueurs connectés. Une session est vivante tant qu'elle est dans le
 * registre ; elle n'est libérée que par le thread qui la sert. */
#ifndef BB_SESSION_H
#define BB_SESSION_H

#include <cjson/cJSON.h>
#include <pthread.h>
#include <stdbool.h>

#include "rules.h"

typedef struct Session {
    int fd;
    int player_id; /* 0 tant que le joueur n'est pas identifié */
    char username[USERNAME_MAX + 1];
    bool bot;
    int failed_logins;
    pthread_mutex_t write_lock; /* une ligne JSON part toujours entière */
    struct Session *next;
} Session;

/* NULL si le serveur est plein. */
Session *session_open(int fd, int max_clients);
void session_close(Session *session);

/* Associe le joueur à la session. Faux s'il est déjà connecté ailleurs. */
bool session_identify(Session *session, int player_id, const char *username, bool bot);

/* `message` est consommé par les trois envois. */
void session_send(Session *session, cJSON *message);
bool session_send_to(int player_id, cJSON *message);
void session_broadcast(cJSON *message);

/* Identifiant du joueur connecté qui porte ce pseudo, 0 sinon. */
int session_find(const char *username);
cJSON *session_list(void);

bool session_kick(const char *username);
/* Coupe toutes les connexions et attend que leurs threads aient fini. */
void session_shutdown_all(int timeout_s);

#endif
