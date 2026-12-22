#include "db.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "log.h"

#define PARAMS_MAX 12

bool db_open(Db *db, int attempts)
{
    pthread_mutex_init(&db->lock, NULL);
    db->failed = false;
    for (int i = 0;; i++) {
        /* Chaîne vide : libpq lit PGHOST, PGUSER, PGPASSWORD et PGDATABASE. */
        db->conn = PQconnectdb("");
        if (PQstatus(db->conn) == CONNECTION_OK) return true;
        if (i + 1 >= attempts) break;
        log_warn("base injoignable, nouvel essai dans une seconde");
        PQfinish(db->conn);
        sleep(1);
    }
    log_error("connexion à la base impossible : %s", PQerrorMessage(db->conn));
    db_close(db);
    return false;
}

void db_close(Db *db)
{
    PQfinish(db->conn);
    db->conn = NULL;
    pthread_mutex_destroy(&db->lock);
}

static PGresult *run(Db *db, const char *sql, const char *types, va_list args)
{
    char numbers[PARAMS_MAX][24];
    const char *values[PARAMS_MAX];
    int count = (int)strlen(types);
    if (count > PARAMS_MAX) abort();

    for (int i = 0; i < count; i++) {
        values[i] = numbers[i];
        switch (types[i]) {
        case 'i': snprintf(numbers[i], sizeof numbers[i], "%d", va_arg(args, int)); break;
        case 'l': snprintf(numbers[i], sizeof numbers[i], "%" PRId64, va_arg(args, int64_t)); break;
        case 'b': snprintf(numbers[i], sizeof numbers[i], "%s", va_arg(args, int) ? "t" : "f"); break;
        case 's': values[i] = va_arg(args, const char *); break;
        default: abort();
        }
    }

    PGresult *result = PQexecParams(db->conn, sql, count, NULL, values, NULL, NULL, 0);
    ExecStatusType status = PQresultStatus(result);
    if (status == PGRES_COMMAND_OK || status == PGRES_TUPLES_OK) return result;

    log_error("SQL : %s", PQerrorMessage(db->conn));
    PQclear(result);
    db->failed = true;
    return NULL;
}

PGresult *db_query(Db *db, const char *sql, const char *types, ...)
{
    va_list args;
    va_start(args, types);
    PGresult *result = run(db, sql, types, args);
    va_end(args);
    return result;
}

int db_exec(Db *db, const char *sql, const char *types, ...)
{
    va_list args;
    va_start(args, types);
    PGresult *result = run(db, sql, types, args);
    va_end(args);
    if (!result) return -1;
    int rows = atoi(PQcmdTuples(result));
    PQclear(result);
    return rows;
}

bool db_begin(Db *db)
{
    pthread_mutex_lock(&db->lock);
    if (PQstatus(db->conn) != CONNECTION_OK) {
        log_warn("connexion à la base perdue, reconnexion");
        PQreset(db->conn);
    }
    db->failed = false;
    if (db_exec(db, "BEGIN", "") >= 0) return true;
    pthread_mutex_unlock(&db->lock);
    return false;
}

bool db_end(Db *db, bool commit)
{
    bool clean = !db->failed;
    bool done = db_exec(db, commit && clean ? "COMMIT" : "ROLLBACK", "") >= 0;
    pthread_mutex_unlock(&db->lock);
    return clean && done;
}

const char *db_text(const PGresult *result, int row, const char *column)
{
    int index = PQfnumber(result, column);
    if (index < 0) abort(); /* faute de frappe dans le code, pas une erreur d'exécution */
    return PQgetvalue(result, row, index);
}

int db_int(const PGresult *result, int row, const char *column) { return atoi(db_text(result, row, column)); }

bool db_bool(const PGresult *result, int row, const char *column) { return *db_text(result, row, column) == 't'; }
