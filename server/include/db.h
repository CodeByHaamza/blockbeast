/* Accès PostgreSQL. Toute requête passe par des paramètres liés : aucune
 * valeur n'est jamais collée dans le texte SQL. */
#ifndef BB_DB_H
#define BB_DB_H

#include <libpq-fe.h>
#include <pthread.h>
#include <stdbool.h>

typedef struct {
    PGconn *conn;
    pthread_mutex_t lock; /* tenu de db_begin() à db_end() */
    bool failed;          /* une requête de la transaction a échoué */
} Db;

/* Attend que la base réponde, `attempts` secondes au plus. */
bool db_open(Db *db, int attempts);
void db_close(Db *db);

/* Une action de jeu = une transaction : tout est écrit, ou rien. */
bool db_begin(Db *db);
/* Valide, ou annule si `commit` est faux ou si une requête a échoué.
 * Rend vrai si tout s'est passé comme demandé. */
bool db_end(Db *db, bool commit);

/* `types` décrit les paramètres : 'i' int, 'l' int64_t, 's' texte (NULL
 * accepté), 'b' bool. Rend NULL en cas d'échec, sinon un résultat à libérer
 * avec PQclear(). */
PGresult *db_query(Db *db, const char *sql, const char *types, ...);
/* Pour les écritures : nombre de lignes touchées, -1 en cas d'échec. */
int db_exec(Db *db, const char *sql, const char *types, ...);

int db_int(const PGresult *result, int row, const char *column);
bool db_bool(const PGresult *result, int row, const char *column);
const char *db_text(const PGresult *result, int row, const char *column);

#endif
