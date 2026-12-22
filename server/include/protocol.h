/* Le protocole : une ligne JSON par message, décrit dans docs/PROTOCOLE.md. */
#ifndef BB_PROTOCOL_H
#define BB_PROTOCOL_H

#include <stdbool.h>

#include "config.h"
#include "game.h"
#include "session.h"

typedef struct {
    Game *game;
    const Config *config;
} Server;

/* Traite une ligne et répond. Faux si la connexion doit être coupée. */
bool protocol_handle(Server *server, Session *session, const char *line);

/* Prévient les autres joueurs et annule les demandes en cours. */
void protocol_disconnected(Session *session);

/* À appeler régulièrement : fait expirer les demandes sans réponse. */
void protocol_tick(Server *server);

#endif
