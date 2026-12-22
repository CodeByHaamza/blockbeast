#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <openssl/crypto.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "config.h"
#include "console.h"
#include "linebuf.h"
#include "log.h"
#include "protocol.h"

#define DB_ATTEMPTS 30
#define SEND_TIMEOUT_S 2
#define SHUTDOWN_TIMEOUT_S 5

typedef struct {
    Server *server;
    Session *session;
} Worker;

static void *serve_client(void *context)
{
    Worker worker = *(Worker *)context;
    free(context);
    LineBuffer buffer = linebuf_new(REQUEST_MAX_BYTES);
    bool open = true;

    while (open) {
        char *line;
        LineStatus status = linebuf_next(&buffer, &line);
        if (status == LINE_READY) open = !*line || protocol_handle(worker.server, worker.session, line);
        else open = status == LINE_NEED_MORE && linebuf_fill(&buffer, worker.session->fd) > 0;
    }
    linebuf_free(&buffer);
    protocol_disconnected(worker.session);
    /* session_close autorise l'arrêt du programme : OpenSSL doit avoir rangé
     * avant les données de ce thread, sinon les deux ménages se croisent. */
    OPENSSL_thread_stop();
    session_close(worker.session);
    return NULL;
}

static int listen_on(int port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0), yes = 1;
    struct sockaddr_in address = {
        .sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = htonl(INADDR_ANY)};
    if (fd >= 0 && setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) == 0
        && bind(fd, (struct sockaddr *)&address, sizeof address) == 0 && listen(fd, SOMAXCONN) == 0) return fd;
    log_error("écoute impossible sur le port %d : %s", port, strerror(errno));
    if (fd >= 0) close(fd);
    return -1;
}

static void accept_client(Server *server, int listener)
{
    int fd = accept(listener, NULL, NULL), yes = 1;
    if (fd < 0) return;
    struct timeval timeout = {.tv_sec = SEND_TIMEOUT_S};
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
    setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &yes, sizeof yes);

    Session *session = session_open(fd, server->config->max_clients);
    if (!session) {
        log_warn("serveur plein, connexion refusée");
        close(fd);
        return;
    }
    pthread_t thread;
    Worker *worker = malloc(sizeof *worker);
    if (worker) *worker = (Worker){server, session};
    if (worker && pthread_create(&thread, NULL, serve_client, worker) == 0) {
        pthread_detach(thread);
        return;
    }
    log_error("thread impossible à créer");
    free(worker);
    session_close(session);
}

/* SIGINT et SIGTERM sont lus comme un fichier : aucun code dans un
 * gestionnaire de signal, donc aucun verrou pris au mauvais moment. */
static int open_signal_fd(void)
{
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &signals, NULL);
    return signalfd(-1, &signals, 0);
}

static void run(Server *server, int listener, int signals)
{
    struct pollfd events[] = {{.fd = listener, .events = POLLIN}, {.fd = signals, .events = POLLIN}};
    while (!events[1].revents) {
        if (poll(events, 2, 1000) > 0 && events[0].revents) accept_client(server, listener);
        protocol_tick(server);
    }
}

int main(void)
{
    Config config;
    char err[128];
    if (!config_load(&config, err, sizeof err)) {
        log_error("%s", err);
        return EXIT_FAILURE;
    }
    if (config.verbose) log_set_level(LOG_DEBUG);

    int signals = open_signal_fd();
    Db db;
    if (signals < 0 || !db_open(&db, DB_ATTEMPTS)) return EXIT_FAILURE;
    Game game = {.db = &db, .random = random_system(), .recharge_s = config.recharge_s};
    int listener = game_start(&game) ? listen_on(config.port) : -1;
    if (listener < 0) {
        db_close(&db);
        return EXIT_FAILURE;
    }

    Server server = {.game = &game, .config = &config};
    log_info("BlockBeast écoute sur le port %d", config.port);
    console_start(&game);
    run(&server, listener, signals);

    log_info("arrêt demandé");
    close(listener);
    session_shutdown_all(SHUTDOWN_TIMEOUT_S);
    db_close(&db);
    log_info("serveur arrêté");
    return EXIT_SUCCESS;
}
