#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

static LogLevel threshold = LOG_INFO;

void log_set_level(LogLevel level) { threshold = level; }

void log_write(LogLevel level, const char *fmt, ...)
{
    static const char *const names[] = {"DEBUG", "INFO", "WARN", "ERROR"};
    if (level < threshold) return;

    char text[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof text, fmt, args);
    va_end(args);

    char stamp[32];
    struct tm utc;
    time_t now = time(NULL);
    strftime(stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%SZ", gmtime_r(&now, &utc));
    /* Un seul appel : deux threads ne mélangent pas leurs lignes. */
    fprintf(stderr, "%s %-5s %s\n", stamp, names[level], text);
}
