#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "auth.h"
#include "blockchain.h"
#include "log.h"

/* --------------------------------------------------------------- résultats */

Outcome outcome_error(int code, const char *message)
{
    cJSON *content = cJSON_CreateObject();
    cJSON_AddStringToObject(content, "message", message);
    return (Outcome){code, content};
}

static Outcome success(cJSON *content) { return (Outcome){CODE_OK, content}; }

static Outcome internal_error(void) { return outcome_error(CODE_INTERNAL, "Le serveur n'a pas pu traiter la demande."); }

/* Termine la transaction. Si la validation échoue, le succès préparé n'en est
 * plus un : il est remplacé par une erreur. */
static Outcome finish(Game *game, Outcome outcome)
{
    if (db_end(game->db, outcome.code == CODE_OK)) return outcome;
    cJSON_Delete(outcome.content);
    return internal_error();
}

/* ------------------------------------------------------------------ chaîne */

static void read_block(const PGresult *rows, int row, Block *block)
{
    block->id = db_int(rows, row, "block_id");
    block->timestamp = strtoll(db_text(rows, row, "ts"), NULL, 10);
    block->nonce = strtoll(db_text(rows, row, "nonce"), NULL, 10);
    block->actor_id = db_int(rows, row, "actor_player_id");
    block->payload = db_text(rows, row, "payload");
    snprintf(block->prev_hash, sizeof block->prev_hash, "%s", db_text(rows, row, "prev_hash"));
    snprintf(block->hash, sizeof block->hash, "%s", db_text(rows, row, "hash"));
}

/* Mine et enregistre le bloc d'une action, dans la transaction en cours.
 * `payload` est consommé. Rend le numéro du bloc, ou -1. */
static int write_block(Game *game, int actor_id, cJSON *payload)
{
    char *text = cJSON_PrintUnformatted(payload);
    cJSON_Delete(payload);

    PGresult *rows = db_query(game->db, "SELECT * FROM blocks ORDER BY block_id DESC LIMIT 1", "");
    Block previous;
    bool genesis = rows && PQntuples(rows) == 0;
    if (rows && !genesis) read_block(rows, 0, &previous);

    int id = -1;
    if (rows) {
        Block mined = block_mine_next(genesis ? NULL : &previous, actor_id, text, (int64_t)time(NULL));
        if (db_exec(game->db,
                "INSERT INTO blocks (block_id, ts, prev_hash, nonce, hash, actor_player_id, payload)"
                " VALUES ($1, $2, $3, $4, $5, NULLIF($6::int, 0), $7)", "ilslsis",
                mined.id, mined.timestamp, mined.prev_hash, mined.nonce, mined.hash, actor_id, text) == 1)
            id = mined.id;
    }
    PQclear(rows);
    cJSON_free(text);
    return id;
}

static cJSON *new_payload(const char *action)
{
    cJSON *payload = cJSON_CreateObject();
    cJSON_AddStringToObject(payload, "action", action);
    return payload;
}

/* Valide une action enregistrée dans le bloc `block_id`. */
static Outcome commit_block(Game *game, cJSON *content, int block_id)
{
    cJSON_AddNumberToObject(content, "bloc", block_id);
    return finish(game, success(content));
}

/* Parcourt toute la chaîne telle qu'elle est en base. */
static BlockFault scan_chain(Game *game, int *count, int *faulty_id)
{
    PGresult *rows = db_query(game->db, "SELECT * FROM blocks ORDER BY block_id", "");
    BlockFault fault = BLOCK_VALID;
    Block previous = {0}, current;
    *count = rows ? PQntuples(rows) : 0;
    *faulty_id = -1;
    for (int i = 0; i < *count && fault == BLOCK_VALID; i++) {
        read_block(rows, i, &current);
        fault = block_check(i ? &previous : NULL, &current);
        if (fault != BLOCK_VALID) *faulty_id = current.id;
        previous = current;
    }
    PQclear(rows);
    return fault;
}

bool game_start(Game *game)
{
    if (!db_begin(game->db)) return false;
    PGresult *rows = db_query(game->db, "SELECT 1 FROM blocks LIMIT 1", "");
    bool ok = rows && (PQntuples(rows) == 1 || write_block(game, 0, new_payload("genese")) == 0);
    PQclear(rows);

    int count = 0, faulty = -1;
    BlockFault fault = ok ? scan_chain(game, &count, &faulty) : BLOCK_VALID;
    if (!db_end(game->db, ok)) return false;
    if (fault == BLOCK_VALID) log_info("chaîne contrôlée : %d blocs, intacte", count);
    else log_error("chaîne altérée au bloc %d : %s", faulty, block_fault_text(fault));
    return true;
}

Outcome game_verify_chain(Game *game)
{
    if (!db_begin(game->db)) return internal_error();
    int count, faulty;
    BlockFault fault = scan_chain(game, &count, &faulty);
    cJSON *content = cJSON_CreateObject();
    cJSON_AddBoolToObject(content, "valide", fault == BLOCK_VALID);
    cJSON_AddNumberToObject(content, "blocs", count);
    cJSON_AddStringToObject(content, "message", block_fault_text(fault));
    if (faulty >= 0) cJSON_AddNumberToObject(content, "blocFautif", faulty);
    return finish(game, success(content));
}

Outcome game_blocks(Game *game, int before, int limit)
{
    if (!db_begin(game->db)) return internal_error();
    PGresult *rows = db_query(game->db,
        "SELECT b.*, COALESCE(p.username, 'Système') AS actor FROM blocks b"
        " LEFT JOIN players p ON p.player_id = b.actor_player_id"
        " WHERE $1::int < 0 OR b.block_id < $1::int ORDER BY b.block_id DESC LIMIT $2::int", "ii", before, limit);
    cJSON *content = cJSON_CreateObject();
    cJSON *list = cJSON_AddArrayToObject(content, "blocs");
    for (int i = 0; rows && i < PQntuples(rows); i++) {
        Block block;
        read_block(rows, i, &block);
        cJSON *item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "id", block.id);
        cJSON_AddNumberToObject(item, "horodatage", (double)block.timestamp);
        cJSON_AddStringToObject(item, "precedent", block.prev_hash);
        cJSON_AddNumberToObject(item, "nonce", (double)block.nonce);
        cJSON_AddStringToObject(item, "hash", block.hash);
        cJSON_AddNumberToObject(item, "idAuteur", block.actor_id);
        cJSON_AddStringToObject(item, "auteur", db_text(rows, i, "actor"));
        cJSON_AddStringToObject(item, "contenu", block.payload);
        cJSON_AddItemToArray(list, item);
    }
    PQclear(rows);
    return finish(game, success(content));
}

/* ------------------------------------------------------------------ cartes */

static cJSON *stats_json(const PGresult *rows, int row)
{
    cJSON *card = cJSON_CreateObject();
    cJSON_AddStringToObject(card, "modele", db_text(rows, row, "base_card_id"));
    cJSON_AddStringToObject(card, "nom", db_text(rows, row, "name"));
    cJSON_AddNumberToObject(card, "atk", db_int(rows, row, "atk"));
    cJSON_AddNumberToObject(card, "def", db_int(rows, row, "def"));
    cJSON_AddNumberToObject(card, "pv", db_int(rows, row, "hp_max"));
    cJSON_AddNumberToObject(card, "vitesse", db_int(rows, row, "speed"));
    cJSON_AddStringToObject(card, "rarete", db_text(rows, row, "rarity"));
    cJSON_AddStringToObject(card, "famille", db_text(rows, row, "family"));
    cJSON_AddStringToObject(card, "description", db_text(rows, row, "description"));
    return card;
}

static cJSON *card_json(const PGresult *rows, int row)
{
    cJSON *card = stats_json(rows, row);
    cJSON_AddNumberToObject(card, "id", db_int(rows, row, "card_id"));
    cJSON_AddBoolToObject(card, "dansDeck", db_bool(rows, row, "in_deck"));
    return card;
}

/* La carte `card_id` si elle appartient bien à `player_id`, sinon NULL. */
static cJSON *owned_card(Game *game, int player_id, int card_id)
{
    PGresult *rows = db_query(game->db,
        "SELECT * FROM card_details WHERE card_id = $1 AND owner_player_id = $2", "ii", card_id, player_id);
    cJSON *card = rows && PQntuples(rows) == 1 ? card_json(rows, 0) : NULL;
    PQclear(rows);
    return card;
}

static int insert_card(Game *game, int owner_id, const char *base_card_id)
{
    PGresult *rows = db_query(game->db,
        "INSERT INTO cards (owner_player_id, base_card_id) VALUES ($1, $2) RETURNING card_id", "is",
        owner_id, base_card_id);
    int id = rows ? db_int(rows, 0, "card_id") : -1;
    PQclear(rows);
    return id;
}

static void draw_card(Game *game, int player_id, Rarity rarity, cJSON *into)
{
    PGresult *pool = db_query(game->db,
        "SELECT base_card_id FROM base_cards WHERE rarity = $1::rarity ORDER BY base_card_id", "s", rarity_name(rarity));
    if (pool && PQntuples(pool) > 0) {
        int pick = (int)game->random->below(game->random, (uint32_t)PQntuples(pool));
        int id = insert_card(game, player_id, db_text(pool, pick, "base_card_id"));
        cJSON *card = owned_card(game, player_id, id);
        if (card) cJSON_AddItemToArray(into, card);
    } else {
        game->db->failed = true; /* catalogue vide : rien ne doit être débité */
    }
    PQclear(pool);
}

/* Un bloc pour toutes les cartes créées par une même action. Rend son numéro, ou -1. */
static int record_creation(Game *game, int player_id, const char *action, const cJSON *cards)
{
    cJSON *payload = new_payload(action);
    cJSON_AddNumberToObject(payload, "joueur", player_id);
    cJSON *list = cJSON_AddArrayToObject(payload, "cartes");
    const cJSON *card;
    cJSON_ArrayForEach(card, cards) {
        cJSON *entry = cJSON_CreateObject();
        cJSON_AddNumberToObject(entry, "id", cJSON_GetObjectItem(card, "id")->valueint);
        cJSON_AddStringToObject(entry, "nom", cJSON_GetObjectItem(card, "nom")->valuestring);
        cJSON_AddItemToArray(list, entry);
    }
    int block_id = write_block(game, player_id, payload);
    if (block_id < 0) return -1;
    cJSON_ArrayForEach(card, cards) {
        if (db_exec(game->db, "INSERT INTO action_create_card (card_id, block_id, owner_player_id) VALUES ($1, $2, $3)",
                    "iii", cJSON_GetObjectItem(card, "id")->valueint, block_id, player_id) != 1) return -1;
    }
    return block_id;
}

Outcome game_catalogue(Game *game)
{
    if (!db_begin(game->db)) return internal_error();
    PGresult *rows = db_query(game->db, "SELECT * FROM base_cards ORDER BY base_card_id", "");
    cJSON *content = cJSON_CreateObject();
    cJSON *list = cJSON_AddArrayToObject(content, "cartes");
    for (int i = 0; rows && i < PQntuples(rows); i++) cJSON_AddItemToArray(list, stats_json(rows, i));
    PQclear(rows);
    return finish(game, success(content));
}

Outcome game_collection(Game *game, const char *username)
{
    if (!db_begin(game->db)) return internal_error();
    PGresult *player = db_query(game->db, "SELECT player_id, username FROM players WHERE lower(username) = lower($1)", "s", username);
    Outcome outcome = outcome_error(CODE_NOT_FOUND, "Joueur inconnu.");
    if (player && PQntuples(player) == 1) {
        PGresult *rows = db_query(game->db,
            "SELECT * FROM card_details WHERE owner_player_id = $1 ORDER BY in_deck DESC, rarity DESC, name, card_id",
            "i", db_int(player, 0, "player_id"));
        cJSON *content = cJSON_CreateObject();
        cJSON_AddStringToObject(content, "joueur", db_text(player, 0, "username"));
        cJSON *list = cJSON_AddArrayToObject(content, "cartes");
        for (int i = 0; rows && i < PQntuples(rows); i++) cJSON_AddItemToArray(list, card_json(rows, i));
        PQclear(rows);
        cJSON_Delete(outcome.content);
        outcome = success(content);
    }
    PQclear(player);
    return finish(game, outcome);
}

Outcome game_set_deck(Game *game, int player_id, const int *card_ids, int count)
{
    if (!db_begin(game->db)) return internal_error();
    db_exec(game->db, "UPDATE cards SET in_deck = false WHERE owner_player_id = $1 AND in_deck", "i", player_id);
    for (int i = 0; i < count; i++) {
        /* Une carte étrangère, inconnue ou citée deux fois ne touche aucune ligne. */
        if (db_exec(game->db, "UPDATE cards SET in_deck = true WHERE card_id = $1 AND owner_player_id = $2 AND NOT in_deck",
                    "ii", card_ids[i], player_id) == 0)
            return finish(game, outcome_error(CODE_CONFLICT, "Une carte du deck ne t'appartient pas ou est en double."));
    }
    cJSON *content = cJSON_CreateObject();
    cJSON_AddItemToObject(content, "deck", cJSON_CreateIntArray(card_ids, count));
    return finish(game, success(content));
}

/* ----------------------------------------------------------------- joueurs */

/* Crédite les boosters gagnés avec le temps, sans dépasser la réserve. */
static void recharge_boosters(Game *game, int player_id)
{
    db_exec(game->db,
        "UPDATE players SET"
        " boosters = GREATEST(boosters, LEAST($3::int, boosters + due.n)),"
        " recharged_at = recharged_at + make_interval(secs => due.n * $2::int)"
        " FROM (SELECT floor(extract(epoch FROM now() - recharged_at) / $2::int)::int AS n"
        "       FROM players WHERE player_id = $1) due"
        " WHERE player_id = $1 AND due.n > 0", "iii", player_id, game->recharge_s, BOOSTER_CAP);
}

static cJSON *profile_json(Game *game, int player_id)
{
    recharge_boosters(game, player_id);
    PGresult *rows = db_query(game->db,
        "SELECT p.*, (SELECT count(*) FROM cards c WHERE c.owner_player_id = p.player_id) AS cards,"
        " (SELECT count(DISTINCT base_card_id) FROM cards c WHERE c.owner_player_id = p.player_id) AS distinct_cards,"
        " GREATEST(0, ceil(extract(epoch FROM recharged_at - now()) + $2::int))::int AS next_booster"
        " FROM players p WHERE player_id = $1", "ii", player_id, game->recharge_s);
    cJSON *profile = cJSON_CreateObject();
    if (rows && PQntuples(rows) == 1) {
        cJSON_AddNumberToObject(profile, "id", player_id);
        cJSON_AddStringToObject(profile, "pseudo", db_text(rows, 0, "username"));
        cJSON_AddBoolToObject(profile, "bot", db_bool(rows, 0, "is_bot"));
        cJSON_AddNumberToObject(profile, "victoires", db_int(rows, 0, "wins"));
        cJSON_AddNumberToObject(profile, "defaites", db_int(rows, 0, "losses"));
        cJSON_AddNumberToObject(profile, "boosters", db_int(rows, 0, "boosters"));
        cJSON_AddNumberToObject(profile, "prochainBooster", db_int(rows, 0, "next_booster"));
        cJSON_AddNumberToObject(profile, "cartes", db_int(rows, 0, "cards"));
        cJSON_AddNumberToObject(profile, "modeles", db_int(rows, 0, "distinct_cards"));
    }
    PQclear(rows);
    return profile;
}

Outcome game_profile(Game *game, int player_id)
{
    if (!db_begin(game->db)) return internal_error();
    return finish(game, success(profile_json(game, player_id)));
}

/* Crée le compte et son premier deck, dans la transaction en cours. */
static Outcome create_account(Game *game, const char *username, const char *hash, bool bot)
{
    PGresult *rows = db_query(game->db,
        "INSERT INTO players (username, password_hash, is_bot, boosters) VALUES ($1, $2, $3, $4)"
        " ON CONFLICT DO NOTHING RETURNING player_id", "ssbi", username, hash, bot, STARTER_BOOSTERS);
    int player_id = rows && PQntuples(rows) == 1 ? db_int(rows, 0, "player_id") : 0;
    PQclear(rows);
    if (!player_id) return finish(game, outcome_error(CODE_CONFLICT, "Ce pseudo est déjà pris."));

    cJSON *cards = cJSON_CreateArray();
    for (int i = 0; i < DECK_SIZE; i++) draw_card(game, player_id, i < 3 ? RARITY_COMMUN : RARITY_PEU_COMMUN, cards);
    db_exec(game->db, "UPDATE cards SET in_deck = true WHERE owner_player_id = $1", "i", player_id);
    int block_id = game->db->failed ? -1 : record_creation(game, player_id, "inscription", cards);
    cJSON_Delete(cards);
    if (block_id < 0) return finish(game, internal_error());
    return commit_block(game, profile_json(game, player_id), block_id);
}

Outcome game_register(Game *game, const char *username, const char *password)
{
    char hash[PASSWORD_HASH_SIZE];
    /* Calcul volontairement lent : il se fait avant de prendre la base. */
    if (!password_hash(password, hash) || !db_begin(game->db)) return internal_error();
    return create_account(game, username, hash, false);
}

Outcome game_login(Game *game, const char *username, const char *password)
{
    /* Empreinte d'un mot de passe jeté : un pseudo inconnu coûte le même temps
     * qu'un mauvais mot de passe, et ne se distingue donc pas. */
    static const char decoy[] = "pbkdf2-sha256$210000$00000000000000000000000000000000$"
                                "0000000000000000000000000000000000000000000000000000000000000000";
    char stored[PASSWORD_HASH_SIZE];
    snprintf(stored, sizeof stored, "%s", decoy);
    int player_id = 0;

    if (!db_begin(game->db)) return internal_error();
    PGresult *rows = db_query(game->db,
        "SELECT player_id, password_hash FROM players WHERE lower(username) = lower($1) AND NOT is_bot", "s", username);
    if (rows && PQntuples(rows) == 1) {
        player_id = db_int(rows, 0, "player_id");
        snprintf(stored, sizeof stored, "%s", db_text(rows, 0, "password_hash"));
    }
    PQclear(rows);
    db_end(game->db, false);

    if (!password_verify(password, stored) || !player_id)
        return outcome_error(CODE_UNAUTHORIZED, "Pseudo ou mot de passe incorrect.");
    return game_profile(game, player_id);
}

Outcome game_login_bot(Game *game, const char *username)
{
    if (!db_begin(game->db)) return internal_error();
    PGresult *rows = db_query(game->db, "SELECT player_id FROM players WHERE username = $1 AND is_bot", "s", username);
    int player_id = rows && PQntuples(rows) == 1 ? db_int(rows, 0, "player_id") : 0;
    PQclear(rows);
    if (player_id) return finish(game, success(profile_json(game, player_id)));
    return create_account(game, username, "bot", true); /* aucun mot de passe n'y correspond */
}

/* -------------------------------------------------------- booster et forge */

static bool spend_booster(Game *game, int player_id)
{
    recharge_boosters(game, player_id);
    return db_exec(game->db, "UPDATE players SET boosters = boosters - 1 WHERE player_id = $1 AND boosters > 0",
                   "i", player_id) == 1;
}

static Outcome no_booster(Game *game)
{
    return finish(game, outcome_error(CODE_CONFLICT, "Aucun booster disponible : gagne un combat ou attends la recharge."));
}

Outcome game_open_booster(Game *game, int player_id)
{
    if (!db_begin(game->db)) return internal_error();
    if (!spend_booster(game, player_id)) return no_booster(game);

    cJSON *content = cJSON_CreateObject();
    cJSON *cards = cJSON_AddArrayToObject(content, "cartes");
    for (int i = 0; i < BOOSTER_SIZE; i++)
        draw_card(game, player_id, rarity_draw(game->random, i == BOOSTER_SIZE - 1), cards);
    int block_id = game->db->failed ? -1 : record_creation(game, player_id, "booster", cards);
    if (block_id < 0) {
        cJSON_Delete(content);
        return finish(game, internal_error());
    }
    return commit_block(game, content, block_id);
}

Outcome game_recycle(Game *game, int player_id, const int cards[RECYCLE_SIZE])
{
    if (!db_begin(game->db)) return internal_error();
    for (int i = 0; i < RECYCLE_SIZE; i++) {
        /* Une carte du deck, d'un autre joueur ou citée deux fois ne touche aucune ligne. */
        if (db_exec(game->db, "UPDATE cards SET owner_player_id = NULL"
                              " WHERE card_id = $1 AND owner_player_id = $2 AND NOT in_deck", "ii", cards[i], player_id) == 0)
            return finish(game, outcome_error(CODE_CONFLICT, "Choisis cinq cartes différentes, à toi et hors de ton deck."));
    }
    cJSON *payload = new_payload("recyclage");
    cJSON_AddNumberToObject(payload, "joueur", player_id);
    cJSON_AddItemToObject(payload, "cartes", cJSON_CreateIntArray(cards, RECYCLE_SIZE));
    int block_id = write_block(game, player_id, payload);
    if (block_id < 0 || db_exec(game->db, "UPDATE players SET boosters = boosters + 1 WHERE player_id = $1", "i", player_id) != 1)
        return finish(game, internal_error());
    return commit_block(game, profile_json(game, player_id), block_id);
}

Outcome game_forge(Game *game, int player_id, const ForgeOrder *order)
{
    const char *problem = forge_error(order);
    if (problem) return outcome_error(CODE_INVALID, problem);
    if (!db_begin(game->db)) return internal_error();
    if (!spend_booster(game, player_id)) return no_booster(game);

    int card_id = insert_card(game, player_id, NULL);
    db_exec(game->db,
        "INSERT INTO forged_cards (card_id, creator_player_id, name, atk, def, hp_max, speed, family)"
        " VALUES ($1, $2, $3, $4, $5, $6, $7, $8::family)", "iisiiiis",
        card_id, player_id, order->name, order->atk, order->def, order->hp, order->speed, order->family);
    cJSON *content = cJSON_CreateObject();
    cJSON *cards = cJSON_AddArrayToObject(content, "cartes");
    cJSON *card = owned_card(game, player_id, card_id);
    if (card) cJSON_AddItemToArray(cards, card);
    int block_id = card ? record_creation(game, player_id, "forge", cards) : -1;
    if (block_id < 0) {
        cJSON_Delete(content);
        return finish(game, internal_error());
    }
    return commit_block(game, content, block_id);
}

/* ----------------------------------------------------------------- combats */

/* Charge une équipe et la décrit en JSON. NULL si une carte n'est pas dans le
 * deck du joueur ou figure deux fois. */
static cJSON *load_team(Game *game, int player_id, const int cards[TEAM_SIZE], Fighter team[TEAM_SIZE])
{
    cJSON *list = cJSON_CreateArray();
    for (int i = 0; i < TEAM_SIZE; i++) {
        bool duplicate = false;
        for (int j = 0; j < i; j++) duplicate |= cards[j] == cards[i];
        cJSON *card = duplicate ? NULL : owned_card(game, player_id, cards[i]);
        if (!card || !cJSON_IsTrue(cJSON_GetObjectItem(card, "dansDeck"))) {
            cJSON_Delete(card);
            cJSON_Delete(list);
            return NULL;
        }
        team[i] = (Fighter){
            .id = cards[i],
            .atk = cJSON_GetObjectItem(card, "atk")->valueint,
            .def = cJSON_GetObjectItem(card, "def")->valueint,
            .hp = cJSON_GetObjectItem(card, "pv")->valueint,
            .speed = cJSON_GetObjectItem(card, "vitesse")->valueint,
        };
        family_parse(cJSON_GetObjectItem(card, "famille")->valuestring, &team[i].family);
        cJSON_AddItemToArray(list, card);
    }
    return list;
}

static Outcome bad_team(void)
{
    return outcome_error(CODE_CONFLICT, "Une équipe, c'est trois cartes différentes de ton deck.");
}

Outcome game_check_team(Game *game, int player_id, const int cards[TEAM_SIZE])
{
    Fighter team[TEAM_SIZE];
    if (!db_begin(game->db)) return internal_error();
    cJSON *list = load_team(game, player_id, cards, team);
    if (!list) return finish(game, bad_team());
    cJSON_Delete(list);
    return finish(game, success(cJSON_CreateObject()));
}

static void add_username(Game *game, cJSON *object, const char *key, int player_id)
{
    PGresult *rows = db_query(game->db, "SELECT username FROM players WHERE player_id = $1", "i", player_id);
    cJSON_AddStringToObject(object, key, rows && PQntuples(rows) == 1 ? db_text(rows, 0, "username") : "?");
    PQclear(rows);
}

static cJSON *strikes_json(const Battle *battle)
{
    cJSON *list = cJSON_CreateArray();
    for (int i = 0; i < battle->strike_count; i++) {
        const Strike *strike = &battle->strikes[i];
        cJSON *item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "camp", strike->attacker_side);
        cJSON_AddNumberToObject(item, "attaquant", strike->attacker_id);
        cJSON_AddNumberToObject(item, "cible", strike->target_id);
        cJSON_AddNumberToObject(item, "degats", strike->damage);
        cJSON_AddNumberToObject(item, "pvRestants", strike->target_hp);
        cJSON_AddNumberToObject(item, "avantage", strike->advantage);
        cJSON_AddBoolToObject(item, "critique", strike->critical);
        cJSON_AddItemToArray(list, item);
    }
    return list;
}

Outcome game_battle(Game *game, int attacker_id, const int attacker_cards[TEAM_SIZE],
                    int defender_id, const int defender_cards[TEAM_SIZE])
{
    Fighter teams[2][TEAM_SIZE];
    if (!db_begin(game->db)) return internal_error();
    cJSON *attackers = load_team(game, attacker_id, attacker_cards, teams[0]);
    cJSON *defenders = attackers ? load_team(game, defender_id, defender_cards, teams[1]) : NULL;
    if (!defenders) {
        cJSON_Delete(attackers);
        return finish(game, bad_team());
    }

    Battle battle;
    battle_run(teams[0], teams[1], game->random, &battle);
    int winner_id = battle.winner_side == 0 ? attacker_id : defender_id;
    int loser_id = battle.winner_side == 0 ? defender_id : attacker_id;

    cJSON *content = cJSON_CreateObject();
    add_username(game, content, "attaquant", attacker_id);
    add_username(game, content, "defenseur", defender_id);
    add_username(game, content, "gagnant", winner_id);
    cJSON_AddNumberToObject(content, "campGagnant", battle.winner_side);
    cJSON_AddNumberToObject(content, "manches", battle.rounds);
    cJSON *both = cJSON_AddArrayToObject(content, "equipes");
    cJSON_AddItemToArray(both, attackers);
    cJSON_AddItemToArray(both, defenders);
    cJSON_AddItemToObject(content, "coups", strikes_json(&battle));

    cJSON *payload = new_payload("combat");
    cJSON_AddNumberToObject(payload, "attaquant", attacker_id);
    cJSON_AddNumberToObject(payload, "defenseur", defender_id);
    cJSON_AddItemToObject(payload, "cartesAttaquant", cJSON_CreateIntArray(attacker_cards, TEAM_SIZE));
    cJSON_AddItemToObject(payload, "cartesDefenseur", cJSON_CreateIntArray(defender_cards, TEAM_SIZE));
    cJSON_AddNumberToObject(payload, "gagnant", winner_id);
    cJSON_AddNumberToObject(payload, "manches", battle.rounds);

    char *log = cJSON_PrintUnformatted(content);
    int block_id = write_block(game, attacker_id, payload);
    bool ok = block_id >= 0
        && db_exec(game->db,
               "INSERT INTO action_combat (block_id, attacker_player_id, defender_player_id, winner_player_id, rounds, battle_log)"
               " VALUES ($1, $2, $3, $4, $5, $6)", "iiiiis",
               block_id, attacker_id, defender_id, winner_id, battle.rounds, log) == 1
        && db_exec(game->db, "UPDATE players SET wins = wins + 1, boosters = boosters + 1 WHERE player_id = $1", "i", winner_id) == 1
        && db_exec(game->db, "UPDATE players SET losses = losses + 1 WHERE player_id = $1", "i", loser_id) == 1;
    cJSON_free(log);
    if (!ok) {
        cJSON_Delete(content);
        return finish(game, internal_error());
    }
    return commit_block(game, content, block_id);
}

/* ---------------------------------------------------------------- échanges */

/* {"offerte": carte, "demandee": carte}, ou NULL si l'une a changé de mains. */
static cJSON *load_trade(Game *game, int from_id, int to_id, int card_from, int card_to)
{
    cJSON *offered = owned_card(game, from_id, card_from);
    cJSON *wanted = owned_card(game, to_id, card_to);
    if (!offered || !wanted) {
        cJSON_Delete(offered);
        cJSON_Delete(wanted);
        return NULL;
    }
    cJSON *trade = cJSON_CreateObject();
    cJSON_AddItemToObject(trade, "offerte", offered);
    cJSON_AddItemToObject(trade, "demandee", wanted);
    return trade;
}

static Outcome bad_trade(void)
{
    return outcome_error(CODE_CONFLICT, "Une des deux cartes n'appartient pas au bon joueur.");
}

Outcome game_check_trade(Game *game, int from_id, int to_id, int card_from, int card_to)
{
    if (!db_begin(game->db)) return internal_error();
    cJSON *trade = load_trade(game, from_id, to_id, card_from, card_to);
    return finish(game, trade ? success(trade) : bad_trade());
}

Outcome game_trade(Game *game, int from_id, int to_id, int card_from, int card_to)
{
    static const char give[] = "UPDATE cards SET owner_player_id = $1, in_deck = false WHERE card_id = $2 AND owner_player_id = $3";
    if (!db_begin(game->db)) return internal_error();
    cJSON *trade = load_trade(game, from_id, to_id, card_from, card_to);
    if (!trade) return finish(game, bad_trade());

    cJSON *payload = new_payload("echange");
    cJSON_AddNumberToObject(payload, "de", from_id);
    cJSON_AddNumberToObject(payload, "vers", to_id);
    cJSON_AddNumberToObject(payload, "carteOfferte", card_from);
    cJSON_AddNumberToObject(payload, "carteDemandee", card_to);

    int block_id = write_block(game, from_id, payload);
    bool ok = block_id >= 0
        && db_exec(game->db, give, "iii", to_id, card_from, from_id) == 1
        && db_exec(game->db, give, "iii", from_id, card_to, to_id) == 1
        && db_exec(game->db,
               "INSERT INTO action_exchange (block_id, from_player_id, to_player_id, card_from_id, card_to_id)"
               " VALUES ($1, $2, $3, $4, $5)", "iiiii", block_id, from_id, to_id, card_from, card_to) == 1;
    if (!ok) {
        cJSON_Delete(trade);
        return finish(game, internal_error());
    }
    add_username(game, trade, "de", from_id);
    add_username(game, trade, "vers", to_id);
    return commit_block(game, trade, block_id);
}

/* ------------------------------------------------- classement, historique */

Outcome game_leaderboard(Game *game)
{
    if (!db_begin(game->db)) return internal_error();
    PGresult *rows = db_query(game->db,
        "SELECT username, is_bot, wins, losses FROM players WHERE wins + losses > 0"
        " ORDER BY wins DESC, losses, username LIMIT 20", "");
    cJSON *content = cJSON_CreateObject();
    cJSON *list = cJSON_AddArrayToObject(content, "joueurs");
    for (int i = 0; rows && i < PQntuples(rows); i++) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "pseudo", db_text(rows, i, "username"));
        cJSON_AddBoolToObject(item, "bot", db_bool(rows, i, "is_bot"));
        cJSON_AddNumberToObject(item, "victoires", db_int(rows, i, "wins"));
        cJSON_AddNumberToObject(item, "defaites", db_int(rows, i, "losses"));
        cJSON_AddItemToArray(list, item);
    }
    PQclear(rows);
    return finish(game, success(content));
}

Outcome game_history(Game *game, int player_id)
{
    if (!db_begin(game->db)) return internal_error();
    PGresult *rows = db_query(game->db,
        "SELECT b.block_id, b.ts, o.username AS opponent, c.winner_player_id = $1 AS won, c.rounds"
        " FROM action_combat c JOIN blocks b USING (block_id)"
        " JOIN players o ON o.player_id = c.attacker_player_id + c.defender_player_id - $1::int"
        " WHERE $1 IN (c.attacker_player_id, c.defender_player_id)"
        " ORDER BY b.block_id DESC LIMIT 20", "i", player_id);
    cJSON *content = cJSON_CreateObject();
    cJSON *list = cJSON_AddArrayToObject(content, "combats");
    for (int i = 0; rows && i < PQntuples(rows); i++) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "bloc", db_int(rows, i, "block_id"));
        cJSON_AddNumberToObject(item, "horodatage", (double)strtoll(db_text(rows, i, "ts"), NULL, 10));
        cJSON_AddStringToObject(item, "adversaire", db_text(rows, i, "opponent"));
        cJSON_AddBoolToObject(item, "victoire", db_bool(rows, i, "won"));
        cJSON_AddNumberToObject(item, "manches", db_int(rows, i, "rounds"));
        cJSON_AddItemToArray(list, item);
    }
    PQclear(rows);
    return finish(game, success(content));
}
