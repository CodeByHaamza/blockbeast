#include "auth.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <stdio.h>
#include <string.h>

#define ITERATIONS 210000
#define SALT_BYTES 16
#define KEY_BYTES 32

static bool derive(const char *password, const unsigned char *salt, int iterations, unsigned char *key)
{
    return PKCS5_PBKDF2_HMAC(password, (int)strlen(password), salt, SALT_BYTES,
                             iterations, EVP_sha256(), KEY_BYTES, key) == 1;
}

static void to_hex(const unsigned char *bytes, size_t count, char *out)
{
    for (size_t i = 0; i < count; i++) sprintf(out + 2 * i, "%02x", bytes[i]);
}

static bool from_hex(const char *hex, size_t count, unsigned char *out)
{
    for (size_t i = 0; i < count; i++) {
        unsigned value;
        if (sscanf(hex + 2 * i, "%2x", &value) != 1) return false;
        out[i] = (unsigned char)value;
    }
    return true;
}

bool password_hash(const char *password, char out[PASSWORD_HASH_SIZE])
{
    unsigned char salt[SALT_BYTES], key[KEY_BYTES];
    char salt_hex[2 * SALT_BYTES + 1], key_hex[2 * KEY_BYTES + 1];
    if (RAND_bytes(salt, SALT_BYTES) != 1 || !derive(password, salt, ITERATIONS, key)) return false;
    to_hex(salt, SALT_BYTES, salt_hex);
    to_hex(key, KEY_BYTES, key_hex);
    snprintf(out, PASSWORD_HASH_SIZE, "pbkdf2-sha256$%d$%s$%s", ITERATIONS, salt_hex, key_hex);
    return true;
}

bool password_verify(const char *password, const char *stored)
{
    int iterations;
    char salt_hex[2 * SALT_BYTES + 1], key_hex[2 * KEY_BYTES + 1];
    unsigned char salt[SALT_BYTES], expected[KEY_BYTES], actual[KEY_BYTES];
    if (sscanf(stored, "pbkdf2-sha256$%d$%32[0-9a-f]$%64[0-9a-f]", &iterations, salt_hex, key_hex) != 3) return false;
    if (strlen(salt_hex) != 2 * SALT_BYTES || strlen(key_hex) != 2 * KEY_BYTES || iterations < 1) return false;
    return from_hex(salt_hex, SALT_BYTES, salt) && from_hex(key_hex, KEY_BYTES, expected)
        && derive(password, salt, iterations, actual)
        && CRYPTO_memcmp(actual, expected, KEY_BYTES) == 0;
}

bool secret_equals(const char *a, const char *b)
{
    size_t length = strlen(a);
    return length == strlen(b) && CRYPTO_memcmp(a, b, length) == 0;
}
