/* Les demandes en attente d'une réponse : combats et échanges proposés. */
#ifndef BB_REQUESTS_H
#define BB_REQUESTS_H

#include <stdbool.h>
#include <time.h>

#include "rules.h"

#define REQUESTS_MAX 256
#define REQUESTS_PER_PLAYER 3

typedef enum { REQUEST_BATTLE, REQUEST_TRADE } RequestKind;

typedef struct {
    int id; /* 0 : emplacement libre */
    RequestKind kind;
    int from_id, to_id;
    char from_name[USERNAME_MAX + 1], to_name[USERNAME_MAX + 1];
    int cards[TEAM_SIZE]; /* combat : l'équipe ; échange : offerte, demandée */
    time_t created_at;
} Request;

/* Rend l'identifiant attribué, ou 0 si le joueur a déjà trop de demandes. */
int requests_add(const Request *request);

/* Retire la demande et la rend. Seul son destinataire (ou, avec
 * `as_sender`, son auteur) peut la prendre, et une seule fois. */
bool requests_take(int id, int player_id, bool as_sender, Request *out);

typedef void (*RequestVisitor)(const Request *request, void *context);

/* Retire les demandes trop vieilles, ou celles d'un joueur parti. */
void requests_expire(time_t now, int timeout_s, RequestVisitor visit, void *context);
void requests_drop_player(int player_id, RequestVisitor visit, void *context);

#endif
