#include "session.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t registry_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t registry_changed = PTHREAD_COND_INITIALIZER;
static Session *registry;
static int session_count;

Session *session_open(int fd, int max_clients)
{
    Session *session = calloc(1, sizeof *session);
    if (!session) return NULL;
    session->fd = fd;
    pthread_mutex_init(&session->write_lock, NULL);

    pthread_mutex_lock(&registry_lock);
    bool full = session_count >= max_clients;
    if (!full) {
        session->next = registry;
        registry = session;
        session_count++;
    }
    pthread_mutex_unlock(&registry_lock);
    if (!full) return session;
    pthread_mutex_destroy(&session->write_lock);
    free(session);
    return NULL;
}

void session_close(Session *session)
{
    /* Hors du registre, plus aucun autre thread ne peut écrire à ce client. */
    pthread_mutex_lock(&registry_lock);
    Session **link = &registry;
    while (*link != session) link = &(*link)->next;
    *link = session->next;
    session_count--;
    close(session->fd);
    pthread_cond_broadcast(&registry_changed);
    pthread_mutex_unlock(&registry_lock);
    pthread_mutex_destroy(&session->write_lock);
    free(session);
}

/* À appeler avec registry_lock. */
static Session *find_by_name(const char *username)
{
    for (Session *s = registry; s; s = s->next)
        if (s->player_id && strcasecmp(s->username, username) == 0) return s;
    return NULL;
}

bool session_identify(Session *session, int player_id, const char *username, bool bot)
{
    pthread_mutex_lock(&registry_lock);
    bool free_name = find_by_name(username) == NULL;
    if (free_name) {
        session->player_id = player_id;
        session->bot = bot;
        snprintf(session->username, sizeof session->username, "%s", username);
    }
    pthread_mutex_unlock(&registry_lock);
    return free_name;
}

static char *to_line(cJSON *message)
{
    char *json = cJSON_PrintUnformatted(message);
    cJSON_Delete(message);
    size_t length = strlen(json);
    char *line = realloc(json, length + 2);
    if (!line) abort();
    memcpy(line + length, "\n", 2);
    return line;
}

static void write_line(Session *session, const char *line)
{
    size_t left = strlen(line);
    pthread_mutex_lock(&session->write_lock);
    while (left > 0) {
        ssize_t sent = send(session->fd, line, left, MSG_NOSIGNAL);
        if (sent <= 0) {
            /* Client parti, ou trop lent (SO_SNDTIMEO) : son thread fera le ménage. */
            shutdown(session->fd, SHUT_RDWR);
            break;
        }
        line += sent;
        left -= (size_t)sent;
    }
    pthread_mutex_unlock(&session->write_lock);
}

void session_send(Session *session, cJSON *message)
{
    char *line = to_line(message);
    write_line(session, line);
    free(line);
}

/* Envoie aux joueurs identifiés ; `player_id` à 0 les vise tous. */
static bool deliver(int player_id, cJSON *message)
{
    char *line = to_line(message);
    bool found = false;
    pthread_mutex_lock(&registry_lock);
    for (Session *s = registry; s; s = s->next) {
        if (!s->player_id || (player_id && s->player_id != player_id)) continue;
        write_line(s, line);
        found = true;
    }
    pthread_mutex_unlock(&registry_lock);
    free(line);
    return found;
}

bool session_send_to(int player_id, cJSON *message) { return deliver(player_id, message); }
void session_broadcast(cJSON *message) { deliver(0, message); }

int session_find(const char *username)
{
    pthread_mutex_lock(&registry_lock);
    Session *session = find_by_name(username);
    int player_id = session ? session->player_id : 0;
    pthread_mutex_unlock(&registry_lock);
    return player_id;
}

cJSON *session_list(void)
{
    cJSON *list = cJSON_CreateArray();
    pthread_mutex_lock(&registry_lock);
    for (Session *s = registry; s; s = s->next) {
        if (!s->player_id) continue;
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "pseudo", s->username);
        cJSON_AddBoolToObject(item, "bot", s->bot);
        cJSON_AddItemToArray(list, item);
    }
    pthread_mutex_unlock(&registry_lock);
    return list;
}

bool session_kick(const char *username)
{
    pthread_mutex_lock(&registry_lock);
    Session *session = find_by_name(username);
    if (session) shutdown(session->fd, SHUT_RDWR);
    pthread_mutex_unlock(&registry_lock);
    return session != NULL;
}

void session_shutdown_all(int timeout_s)
{
    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec += timeout_s;

    pthread_mutex_lock(&registry_lock);
    for (Session *s = registry; s; s = s->next) shutdown(s->fd, SHUT_RDWR);
    while (session_count > 0 && pthread_cond_timedwait(&registry_changed, &registry_lock, &deadline) == 0) {}
    pthread_mutex_unlock(&registry_lock);
}
