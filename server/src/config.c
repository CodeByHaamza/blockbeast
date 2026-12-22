#include "config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

static bool read_int(const char *name, int fallback, int min, int max, int *out, char *err, size_t err_size)
{
    const char *text = getenv(name);
    if (!text || !*text) {
        *out = fallback;
        return true;
    }
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno || *end || value < min || value > max) {
        snprintf(err, err_size, "%s doit être un entier entre %d et %d", name, min, max);
        return false;
    }
    *out = (int)value;
    return true;
}

bool config_load(Config *config, char *err, size_t err_size)
{
    const char *token = getenv("BB_BOT_TOKEN");
    const char *verbose = getenv("BB_VERBOSE");
    config->bot_token = token ? token : "";
    config->verbose = verbose && *verbose == '1';
    return read_int("BB_PORT", 8080, 1, 65535, &config->port, err, err_size)
        && read_int("BB_MAX_CLIENTS", 64, 1, 4096, &config->max_clients, err, err_size)
        && read_int("BB_REQUEST_TIMEOUT", 60, 1, 3600, &config->request_timeout_s, err, err_size)
        && read_int("BB_BOOSTER_RECHARGE", 3600, 1, 604800, &config->recharge_s, err, err_size);
}
