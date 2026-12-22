#ifndef BB_AUTH_H
#define BB_AUTH_H

#include <stdbool.h>

#define PASSWORD_HASH_SIZE 160
#define PASSWORD_MIN 8
#define PASSWORD_MAX 128

/* Format : pbkdf2-sha256$itérations$sel$empreinte (hexadécimal). */
bool password_hash(const char *password, char out[PASSWORD_HASH_SIZE]);
bool password_verify(const char *password, const char *stored);

/* Comparaison à temps constant, pour les jetons. */
bool secret_equals(const char *a, const char *b);

#endif
