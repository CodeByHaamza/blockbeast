#include "protocol.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "auth.h"
#include "log.h"
#include "requests.h"

#define CHAT_MAX 280
#define LOGIN_ATTEMPTS 5
#define BLOCKS_PAGE 50

typedef struct {
    Server *server;
    Session *session;
    const cJSON *content;
} Call;

/* ------------------------------------------------- lecture des paramètres */

static const char *arg_text(const Call *call, const char *key)
{
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(call->content, key));
    return text ? text : "";
}

static bool json_int(const cJSON *item, int *out)
{
    if (!cJSON_IsNumber(item) || item->valuedouble != floor(item->valuedouble) || fabs(item->valuedouble) > 1e9) return false;
    *out = item->valueint;
    return true;
}

static int arg_int(const Call *call, const char *key, int fallback)
{
    int value;
    return json_int(cJSON_GetObjectItemCaseSensitive(call->content, key), &value) ? value : fallback;
}

/* Nombre d'entiers lus, ou -1 si ce n'est pas une liste de `max` entiers au plus. */
static int arg_ints(const Call *call, const char *key, int *out, int max)
{
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(call->content, key);
    int count = cJSON_GetArraySize(list);
    if (!cJSON_IsArray(list) || count > max) return -1;
    for (int i = 0; i < count; i++)
        if (!json_int(cJSON_GetArrayItem(list, i), &out[i])) return -1;
    return count;
}

/* ----------------------------------------------------------- notifications */

/* `content` est consommé. */
static cJSON *notification(const char *action, cJSON *content)
{
    cJSON *message = cJSON_CreateObject();
    cJSON_AddStringToObject(message, "type", "NOTIFICATION");
    cJSON_AddStringToObject(message, "action", action);
    cJSON_AddItemToObject(message, "contenu", content);
    return message;
}

static cJSON *one_field(const char *key, const char *value)
{
    cJSON *content = cJSON_CreateObject();
    cJSON_AddStringToObject(content, key, value);
    return content;
}

static void notify_presence(const Session *session, const char *action)
{
    cJSON *content = one_field("pseudo", session->username);
    cJSON_AddBoolToObject(content, "bot", session->bot);
    session_broadcast(notification(action, content));
}

/* Un nouveau bloc intéresse tout le monde : l'explorateur se met à jour seul. */
static void notify_block(const Outcome *outcome)
{
    const cJSON *block = cJSON_GetObjectItem(outcome->content, "bloc");
    if (outcome->code != CODE_OK || !block) return;
    cJSON *content = cJSON_CreateObject();
    cJSON_AddNumberToObject(content, "bloc", block->valueint);
    session_broadcast(notification("BLOC_MINE", content));
}

/* Les beaux tirages font parler : épique et au-dessus. */
static void notify_rare_cards(const Session *session, const Outcome *outcome)
{
    const cJSON *card;
    cJSON_ArrayForEach(card, cJSON_GetObjectItem(outcome->content, "cartes")) {
        const char *rarity = cJSON_GetObjectItem(card, "rarete")->valuestring;
        bool rare = false;
        for (int r = RARITY_EPIQUE; r < RARITY_COUNT; r++) rare |= strcmp(rarity, rarity_name((Rarity)r)) == 0;
        if (!rare) continue;
        cJSON *content = one_field("pseudo", session->username);
        cJSON_AddStringToObject(content, "carte", cJSON_GetObjectItem(card, "nom")->valuestring);
        cJSON_AddStringToObject(content, "rarete", rarity);
        session_broadcast(notification("TIRAGE_RARE", content));
    }
}

static cJSON *request_json(const Request *request)
{
    cJSON *content = cJSON_CreateObject();
    cJSON_AddNumberToObject(content, "demande", request->id);
    cJSON_AddStringToObject(content, "genre", request->kind == REQUEST_BATTLE ? "COMBAT" : "ECHANGE");
    cJSON_AddStringToObject(content, "de", request->from_name);
    cJSON_AddStringToObject(content, "vers", request->to_name);
    return content;
}

/* Prévient les deux joueurs qu'une demande n'aboutira pas. */
static void notify_dropped(const Request *request, void *action)
{
    session_send_to(request->from_id, notification(action, request_json(request)));
    session_send_to(request->to_id, notification(action, request_json(request)));
}

/* ----------------------------------------------------------------- comptes */

static Outcome enter(Call *call, Outcome outcome)
{
    Session *session = call->session;
    if (outcome.code != CODE_OK) return outcome;
    bool identified = session_identify(session,
        cJSON_GetObjectItem(outcome.content, "id")->valueint,
        cJSON_GetObjectItem(outcome.content, "pseudo")->valuestring,
        cJSON_IsTrue(cJSON_GetObjectItem(outcome.content, "bot")));
    if (!identified) {
        cJSON_Delete(outcome.content);
        return outcome_error(CODE_CONFLICT, "Ce joueur est déjà connecté.");
    }
    log_info("%s est connecté", session->username);
    notify_presence(session, "JOUEUR_CONNECTE");
    return outcome;
}

static Outcome handle_register(Call *call)
{
    const char *username = arg_text(call, "pseudo"), *password = arg_text(call, "motDePasse");
    if (call->session->player_id) return outcome_error(CODE_CONFLICT, "Tu es déjà connecté.");
    const char *problem = username_error(username);
    if (problem) return outcome_error(CODE_INVALID, problem);
    if (strncasecmp(username, "bot", 3) == 0)
        return outcome_error(CODE_INVALID, "Les pseudos en « Bot… » sont réservés aux bots.");
    size_t length = strlen(password);
    if (length < PASSWORD_MIN || length > PASSWORD_MAX)
        return outcome_error(CODE_INVALID, "Le mot de passe doit faire de 8 à 128 caractères.");
    return enter(call, game_register(call->server->game, username, password));
}

static Outcome handle_login(Call *call)
{
    const char *username = arg_text(call, "pseudo"), *token = arg_text(call, "jetonBot");
    if (call->session->player_id) return outcome_error(CODE_CONFLICT, "Tu es déjà connecté.");

    Outcome outcome;
    if (*token) {
        const char *expected = call->server->config->bot_token;
        outcome = *expected && secret_equals(token, expected) && !username_error(username)
            ? game_login_bot(call->server->game, username)
            : outcome_error(CODE_UNAUTHORIZED, "Jeton de bot refusé.");
    } else {
        outcome = game_login(call->server->game, username, arg_text(call, "motDePasse"));
    }
    if (outcome.code == CODE_UNAUTHORIZED) call->session->failed_logins++;
    return enter(call, outcome);
}

static Outcome handle_profile(Call *call) { return game_profile(call->server->game, call->session->player_id); }

static Outcome handle_players(Call *call)
{
    (void)call;
    cJSON *content = cJSON_CreateObject();
    cJSON_AddItemToObject(content, "joueurs", session_list());
    return (Outcome){CODE_OK, content};
}

/* ------------------------------------------------------------------ cartes */

static Outcome handle_catalogue(Call *call) { return game_catalogue(call->server->game); }

static Outcome handle_collection(Call *call)
{
    const char *username = arg_text(call, "joueur");
    return game_collection(call->server->game, *username ? username : call->session->username);
}

static Outcome handle_deck(Call *call)
{
    int cards[DECK_SIZE];
    int count = arg_ints(call, "cartes", cards, DECK_SIZE);
    if (count < 0) return outcome_error(CODE_INVALID, "Un deck contient cinq cartes au plus.");
    return game_set_deck(call->server->game, call->session->player_id, cards, count);
}

static Outcome handle_booster(Call *call)
{
    Outcome outcome = game_open_booster(call->server->game, call->session->player_id);
    notify_block(&outcome);
    notify_rare_cards(call->session, &outcome);
    return outcome;
}

static Outcome handle_recycle(Call *call)
{
    int cards[RECYCLE_SIZE];
    if (arg_ints(call, "cartes", cards, RECYCLE_SIZE) != RECYCLE_SIZE)
        return outcome_error(CODE_INVALID, "Il faut rendre cinq cartes.");
    Outcome outcome = game_recycle(call->server->game, call->session->player_id, cards);
    notify_block(&outcome);
    return outcome;
}

static Outcome handle_forge(Call *call)
{
    ForgeOrder order = {
        .name = arg_text(call, "nom"),
        .atk = arg_int(call, "atk", 0),
        .def = arg_int(call, "def", 0),
        .hp = arg_int(call, "pv", 0),
        .speed = arg_int(call, "vitesse", 0),
        .family = arg_text(call, "famille"),
    };
    Outcome outcome = game_forge(call->server->game, call->session->player_id, &order);
    notify_block(&outcome);
    return outcome;
}

/* ---------------------------------------------------------------- demandes */

/* Crée la demande et la transmet. `extra` complète la notification. */
static Outcome propose(Call *call, Request *request, const char *target, const char *action, cJSON *extra)
{
    request->from_id = call->session->player_id;
    request->created_at = time(NULL);
    snprintf(request->from_name, sizeof request->from_name, "%s", call->session->username);
    snprintf(request->to_name, sizeof request->to_name, "%s", target);
    request->id = requests_add(request);
    if (!request->id) {
        cJSON_Delete(extra);
        return outcome_error(CODE_CONFLICT, "Tu as déjà trois demandes en attente.");
    }
    cJSON *content = request_json(request);
    if (extra) cJSON_AddItemToObject(content, "cartes", extra);
    session_send_to(request->to_id, notification(action, content));
    return (Outcome){CODE_OK, request_json(request)};
}

/* Le joueur visé, ou 0 avec l'erreur à renvoyer. */
static int find_target(const Call *call, const char *username, Outcome *error)
{
    int player_id = session_find(username);
    if (!player_id) *error = outcome_error(CODE_NOT_FOUND, "Ce joueur n'est pas connecté.");
    if (player_id != call->session->player_id) return player_id;
    *error = outcome_error(CODE_INVALID, "Tu ne peux pas te viser toi-même.");
    return 0;
}

static Outcome handle_battle(Call *call)
{
    Outcome error;
    const char *target = arg_text(call, "adversaire");
    Request request = {.kind = REQUEST_BATTLE, .to_id = find_target(call, target, &error)};
    if (!request.to_id) return error;
    if (arg_ints(call, "cartes", request.cards, TEAM_SIZE) != TEAM_SIZE)
        return outcome_error(CODE_INVALID, "Choisis trois cartes de ton deck.");
    Outcome check = game_check_team(call->server->game, call->session->player_id, request.cards);
    if (check.code != CODE_OK) return check;
    cJSON_Delete(check.content);
    return propose(call, &request, target, "COMBAT_PROPOSE", NULL);
}

static Outcome handle_trade(Call *call)
{
    Outcome error;
    const char *target = arg_text(call, "receveur");
    Request request = {.kind = REQUEST_TRADE, .to_id = find_target(call, target, &error)};
    if (!request.to_id) return error;
    request.cards[0] = arg_int(call, "carteOfferte", 0);
    request.cards[1] = arg_int(call, "carteDemandee", 0);
    Outcome check = game_check_trade(call->server->game, call->session->player_id, request.to_id,
                                     request.cards[0], request.cards[1]);
    if (check.code != CODE_OK) return check;
    return propose(call, &request, target, "ECHANGE_PROPOSE", check.content);
}

/* Envoie le même résultat aux deux joueurs, et le numéro du bloc à tous. */
static void notify_both(const Request *request, const char *action, const Outcome *outcome)
{
    session_send_to(request->from_id, notification(action, cJSON_Duplicate(outcome->content, true)));
    session_send_to(request->to_id, notification(action, cJSON_Duplicate(outcome->content, true)));
    notify_block(outcome);
}

static Outcome handle_accept(Call *call)
{
    Game *game = call->server->game;
    int player_id = call->session->player_id;
    int team[TEAM_SIZE];
    Request request;
    if (!requests_take(arg_int(call, "demande", 0), player_id, false, &request))
        return outcome_error(CODE_NOT_FOUND, "Cette demande n'existe plus.");

    Outcome outcome;
    if (request.kind == REQUEST_TRADE)
        outcome = game_trade(game, request.from_id, player_id, request.cards[0], request.cards[1]);
    else if (arg_ints(call, "cartes", team, TEAM_SIZE) == TEAM_SIZE)
        outcome = game_battle(game, request.from_id, request.cards, player_id, team);
    else
        outcome = outcome_error(CODE_INVALID, "Choisis trois cartes de ton deck.");

    if (outcome.code != CODE_OK) {
        notify_dropped(&request, "DEMANDE_ANNULEE");
        return outcome;
    }
    notify_both(&request, request.kind == REQUEST_TRADE ? "ECHANGE_CONCLU" : "COMBAT_RESULTAT", &outcome);
    cJSON_Delete(outcome.content);
    return (Outcome){CODE_OK, request_json(&request)};
}

static Outcome drop_request(Call *call, bool as_sender, const char *action)
{
    Request request;
    if (!requests_take(arg_int(call, "demande", 0), call->session->player_id, as_sender, &request))
        return outcome_error(CODE_NOT_FOUND, "Cette demande n'existe plus.");
    notify_dropped(&request, (void *)action);
    return (Outcome){CODE_OK, request_json(&request)};
}

static Outcome handle_refuse(Call *call) { return drop_request(call, false, "DEMANDE_REFUSEE"); }
static Outcome handle_cancel(Call *call) { return drop_request(call, true, "DEMANDE_ANNULEE"); }

/* ------------------------------------------------------ chat, tableaux, chaîne */

static Outcome handle_message(Call *call)
{
    const char *text = arg_text(call, "texte"), *target = arg_text(call, "destinataire");
    int length = text_length(text);
    if (length < 1 || length > CHAT_MAX) return outcome_error(CODE_INVALID, "Un message fait de 1 à 280 caractères.");

    cJSON *content = one_field("de", call->session->username);
    cJSON_AddStringToObject(content, "texte", text);
    cJSON_AddBoolToObject(content, "prive", *target != '\0');
    if (!*target) {
        session_broadcast(notification("MESSAGE", content));
        return (Outcome){CODE_OK, cJSON_CreateObject()};
    }
    Outcome error;
    int player_id = find_target(call, target, &error);
    if (!player_id) {
        cJSON_Delete(content);
        return error;
    }
    session_send_to(player_id, notification("MESSAGE", content));
    return (Outcome){CODE_OK, cJSON_CreateObject()};
}

static Outcome handle_leaderboard(Call *call) { return game_leaderboard(call->server->game); }
static Outcome handle_history(Call *call) { return game_history(call->server->game, call->session->player_id); }
static Outcome handle_verify(Call *call) { return game_verify_chain(call->server->game); }

static Outcome handle_blocks(Call *call)
{
    int limit = arg_int(call, "limite", 20);
    if (limit < 1 || limit > BLOCKS_PAGE) return outcome_error(CODE_INVALID, "La limite va de 1 à 50 blocs.");
    return game_blocks(call->server->game, arg_int(call, "avant", -1), limit);
}

/* ---------------------------------------------------------------- aiguillage */

static const struct {
    const char *action;
    Outcome (*handle)(Call *call);
    bool open; /* accessible sans être connecté */
} ACTIONS[] = {
    {"INSCRIPTION", handle_register, true},
    {"CONNEXION", handle_login, true},
    {"PROFIL", handle_profile, false},
    {"JOUEURS", handle_players, false},
    {"CATALOGUE", handle_catalogue, false},
    {"COLLECTION", handle_collection, false},
    {"DECK", handle_deck, false},
    {"BOOSTER", handle_booster, false},
    {"RECYCLER", handle_recycle, false},
    {"CREER_CARTE", handle_forge, false},
    {"COMBAT", handle_battle, false},
    {"ECHANGE", handle_trade, false},
    {"ACCEPTER", handle_accept, false},
    {"REFUSER", handle_refuse, false},
    {"ANNULER", handle_cancel, false},
    {"MESSAGE", handle_message, false},
    {"CLASSEMENT", handle_leaderboard, false},
    {"HISTORIQUE", handle_history, false},
    {"BLOCS", handle_blocks, false},
    {"VERIFIER", handle_verify, false},
};

static Outcome dispatch(Call *call, const char *action)
{
    for (size_t i = 0; i < sizeof ACTIONS / sizeof *ACTIONS; i++) {
        if (strcmp(ACTIONS[i].action, action) != 0) continue;
        if (!ACTIONS[i].open && !call->session->player_id)
            return outcome_error(CODE_UNAUTHORIZED, "Connecte-toi d'abord.");
        return ACTIONS[i].handle(call);
    }
    return outcome_error(CODE_INVALID, "Action inconnue.");
}

bool protocol_handle(Server *server, Session *session, const char *line)
{
    cJSON *message = cJSON_Parse(line);
    const char *action = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(message, "action"));
    Call call = {server, session, cJSON_GetObjectItemCaseSensitive(message, "contenu")};
    Outcome outcome = action ? dispatch(&call, action)
                             : outcome_error(CODE_INVALID, "Message JSON attendu, avec un champ \"action\".");

    cJSON *reply = cJSON_CreateObject();
    cJSON_AddStringToObject(reply, "type", "REPONSE");
    int id;
    if (json_int(cJSON_GetObjectItemCaseSensitive(message, "id"), &id)) cJSON_AddNumberToObject(reply, "id", id);
    cJSON_AddStringToObject(reply, "action", action ? action : "");
    cJSON_AddNumberToObject(reply, "code", outcome.code);
    cJSON_AddItemToObject(reply, "contenu", outcome.content);
    session_send(session, reply);
    cJSON_Delete(message);
    return session->failed_logins < LOGIN_ATTEMPTS;
}

void protocol_disconnected(Session *session)
{
    if (!session->player_id) return;
    log_info("%s est parti", session->username);
    requests_drop_player(session->player_id, notify_dropped, "DEMANDE_ANNULEE");
    notify_presence(session, "JOUEUR_DECONNECTE");
}

void protocol_tick(Server *server)
{
    requests_expire(time(NULL), server->config->request_timeout_s, notify_dropped, "DEMANDE_EXPIREE");
}
