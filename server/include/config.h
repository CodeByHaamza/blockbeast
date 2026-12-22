/* Réglages lus dans l'environnement. La connexion PostgreSQL utilise les
 * variables standard de libpq (PGHOST, PGUSER, PGPASSWORD, PGDATABASE...). */
#ifndef BB_CONFIG_H
#define BB_CONFIG_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int port;               /* BB_PORT */
    int max_clients;        /* BB_MAX_CLIENTS */
    int request_timeout_s;  /* BB_REQUEST_TIMEOUT : durée de vie d'une demande */
    int recharge_s;         /* BB_BOOSTER_RECHARGE : attente entre deux boosters offerts */
    const char *bot_token;  /* BB_BOT_TOKEN : vide = aucun bot accepté */
    bool verbose;           /* BB_VERBOSE */
} Config;

bool config_load(Config *config, char *err, size_t err_size);

#endif
