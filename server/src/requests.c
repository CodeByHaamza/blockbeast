#include "requests.h"

#include <pthread.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Request requests[REQUESTS_MAX];
static int next_id = 1;

int requests_add(const Request *request)
{
    Request *slot = NULL;
    int id = 0, pending = 0;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < REQUESTS_MAX; i++) {
        if (!requests[i].id) slot = &requests[i];
        else if (requests[i].from_id == request->from_id) pending++;
    }
    if (slot && pending < REQUESTS_PER_PLAYER) {
        *slot = *request;
        slot->id = id = next_id++;
    }
    pthread_mutex_unlock(&lock);
    return id;
}

bool requests_take(int id, int player_id, bool as_sender, Request *out)
{
    bool found = false;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < REQUESTS_MAX && !found; i++) {
        Request *request = &requests[i];
        if (id <= 0 || request->id != id || (as_sender ? request->from_id : request->to_id) != player_id) continue;
        *out = *request;
        request->id = 0;
        found = true;
    }
    pthread_mutex_unlock(&lock);
    return found;
}

/* Les demandes sont copiées puis visitées hors du verrou : le visiteur écrit
 * sur le réseau et ne doit bloquer personne. */
static void remove_matching(time_t before, int player_id, RequestVisitor visit, void *context)
{
    Request removed[REQUESTS_MAX];
    int count = 0;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < REQUESTS_MAX; i++) {
        Request *request = &requests[i];
        if (!request->id) continue;
        bool match = player_id ? request->from_id == player_id || request->to_id == player_id
                               : request->created_at <= before;
        if (!match) continue;
        removed[count++] = *request;
        request->id = 0;
    }
    pthread_mutex_unlock(&lock);
    for (int i = 0; i < count; i++) visit(&removed[i], context);
}

void requests_expire(time_t now, int timeout_s, RequestVisitor visit, void *context)
{
    remove_matching(now - timeout_s, 0, visit, context);
}

void requests_drop_player(int player_id, RequestVisitor visit, void *context)
{
    remove_matching(0, player_id, visit, context);
}
