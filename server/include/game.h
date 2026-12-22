/* Les actions du jeu. Chacune est une transaction qui écrit l'état ET son
 * bloc : la chaîne et la base ne peuvent plus diverger. */
#ifndef BB_GAME_H
#define BB_GAME_H

#include <cjson/cJSON.h>
#include <stdbool.h>

#include "db.h"
#include "rules.h"

typedef struct {
    Db *db;
    Random *random;
    int recharge_s;
} Game;

enum { CODE_OK = 200, CODE_INVALID = 400, CODE_UNAUTHORIZED = 401, CODE_NOT_FOUND = 404,
       CODE_CONFLICT = 409, CODE_INTERNAL = 500 };

/* `content` contient les données si code == 200, sinon {"message": ...}. */
typedef struct {
    int code;
    cJSON *content;
} Outcome;

Outcome outcome_error(int code, const char *message);

/* Crée le bloc genèse au premier lancement, puis contrôle toute la chaîne. */
bool game_start(Game *game);

Outcome game_register(Game *game, const char *username, const char *password);
Outcome game_login(Game *game, const char *username, const char *password);
/* Le jeton a déjà été contrôlé ; le compte du bot est créé au besoin. */
Outcome game_login_bot(Game *game, const char *username);

Outcome game_profile(Game *game, int player_id);
Outcome game_catalogue(Game *game);
Outcome game_collection(Game *game, const char *username);
Outcome game_set_deck(Game *game, int player_id, const int *card_ids, int count);
Outcome game_open_booster(Game *game, int player_id);
/* Rend RECYCLE_SIZE cartes hors du deck contre un booster. */
Outcome game_recycle(Game *game, int player_id, const int cards[RECYCLE_SIZE]);
Outcome game_forge(Game *game, int player_id, const ForgeOrder *order);

/* Contrôle avant d'envoyer une demande : les cartes sont-elles jouables ? */
Outcome game_check_team(Game *game, int player_id, const int cards[TEAM_SIZE]);
Outcome game_check_trade(Game *game, int from_id, int to_id, int card_from, int card_to);

Outcome game_battle(Game *game, int attacker_id, const int attacker_cards[TEAM_SIZE],
                    int defender_id, const int defender_cards[TEAM_SIZE]);
Outcome game_trade(Game *game, int from_id, int to_id, int card_from, int card_to);

Outcome game_leaderboard(Game *game);
Outcome game_history(Game *game, int player_id);
/* Les `limit` blocs qui précèdent `before` (ou les derniers si before < 0). */
Outcome game_blocks(Game *game, int before, int limit);
Outcome game_verify_chain(Game *game);

#endif
