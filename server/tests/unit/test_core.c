/* Mots de passe, découpage des lignes, configuration, demandes. */
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#include "auth.h"
#include "check.h"
#include "config.h"
#include "linebuf.h"
#include "requests.h"

static void passwords_are_salted_and_verified(void)
{
    char first[PASSWORD_HASH_SIZE], second[PASSWORD_HASH_SIZE];
    CHECK(password_hash("correct horse", first) && password_hash("correct horse", second));
    CHECK(strcmp(first, second) != 0);
    CHECK(strstr(first, "correct") == NULL);
    CHECK(password_verify("correct horse", first));
    CHECK(!password_verify("Correct horse", first));
    CHECK(!password_verify("", "bot"));
    CHECK(!password_verify("x", "pbkdf2-sha256$1$zz$zz"));
    CHECK(secret_equals("jeton", "jeton") && !secret_equals("jeton", "jeto") && !secret_equals("jeton", "jetom"));
}

/* Le serveur d'origine perdait la deuxième commande d'un même paquet. */
static void lines_survive_any_packet_split(void)
{
    int pair[2];
    char *line;
    LineBuffer buffer = linebuf_new(REQUEST_MAX_BYTES);
    CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);

    CHECK(write(pair[0], "un\r\ndeux\ntro", 12) == 12);
    CHECK(linebuf_fill(&buffer, pair[1]) == 12);
    CHECK(linebuf_next(&buffer, &line) == LINE_READY);
    CHECK_TEXT(line, "un");
    CHECK(linebuf_next(&buffer, &line) == LINE_READY);
    CHECK_TEXT(line, "deux");
    CHECK(linebuf_next(&buffer, &line) == LINE_NEED_MORE);
    CHECK(write(pair[0], "is\n", 3) == 3);
    CHECK(linebuf_fill(&buffer, pair[1]) == 3);
    CHECK(linebuf_next(&buffer, &line) == LINE_READY);
    CHECK_TEXT(line, "trois");

    static char flood[REQUEST_MAX_BYTES];
    memset(flood, 'x', sizeof flood);
    CHECK(write(pair[0], flood, sizeof flood) == (ssize_t)sizeof flood);
    CHECK(linebuf_next(&buffer, &line) == LINE_NEED_MORE);
    while (buffer.length < buffer.limit) CHECK(linebuf_fill(&buffer, pair[1]) > 0);
    CHECK(linebuf_next(&buffer, &line) == LINE_TOO_LONG);
    linebuf_free(&buffer);
    close(pair[0]);
    close(pair[1]);
}

static void configuration_is_validated(void)
{
    Config config;
    char err[128];
    unsetenv("BB_PORT");
    CHECK(config_load(&config, err, sizeof err) && config.port == 8080);
    setenv("BB_PORT", "9000", 1);
    CHECK(config_load(&config, err, sizeof err) && config.port == 9000);
    setenv("BB_PORT", "80a", 1);
    CHECK(!config_load(&config, err, sizeof err));
    CHECK(strstr(err, "BB_PORT") != NULL);
    unsetenv("BB_PORT");
}

static void count_dropped(const Request *request, void *context)
{
    (void)request;
    ++*(int *)context;
}

/* Dans l'original, n'importe qui pouvait accepter la demande d'un autre. */
static void only_the_target_can_take_a_request(void)
{
    Request request = {.kind = REQUEST_TRADE, .from_id = 1, .to_id = 2, .created_at = 100}, taken;
    int id = requests_add(&request), dropped = 0;
    CHECK(id > 0);
    CHECK(!requests_take(id, 1, false, &taken));
    CHECK(!requests_take(id, 3, false, &taken));
    CHECK(!requests_take(0, 2, false, &taken));
    CHECK(requests_take(id, 2, false, &taken) && taken.from_id == 1);
    CHECK(!requests_take(id, 2, false, &taken)); /* une seule fois */

    for (int i = 0; i < REQUESTS_PER_PLAYER; i++) CHECK(requests_add(&request) > 0);
    CHECK(requests_add(&request) == 0);
    requests_expire(150, 60, count_dropped, &dropped);
    CHECK(dropped == 0);
    requests_expire(160, 60, count_dropped, &dropped);
    CHECK(dropped == REQUESTS_PER_PLAYER);
    id = requests_add(&request);
    CHECK(requests_take(id, 1, true, &taken)); /* l'auteur peut annuler */
    requests_add(&request);
    requests_drop_player(2, count_dropped, &dropped);
    CHECK(dropped == REQUESTS_PER_PLAYER + 1);
}

int main(void)
{
    passwords_are_salted_and_verified();
    lines_survive_any_packet_split();
    configuration_is_validated();
    only_the_target_can_take_a_request();
    return report("socle");
}
