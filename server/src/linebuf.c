#include "linebuf.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

#define INITIAL_CAPACITY 2048

LineBuffer linebuf_new(size_t limit) { return (LineBuffer){.limit = limit}; }

void linebuf_free(LineBuffer *buffer)
{
    free(buffer->data);
    *buffer = linebuf_new(buffer->limit);
}

LineStatus linebuf_next(LineBuffer *buffer, char **line)
{
    if (buffer->consumed) {
        buffer->length -= buffer->consumed;
        memmove(buffer->data, buffer->data + buffer->consumed, buffer->length);
        buffer->consumed = 0;
    }
    char *end = buffer->length ? memchr(buffer->data, '\n', buffer->length) : NULL;
    if (!end) return buffer->length >= buffer->limit ? LINE_TOO_LONG : LINE_NEED_MORE;

    buffer->consumed = (size_t)(end - buffer->data) + 1;
    if (end > buffer->data && end[-1] == '\r') end--;
    *end = '\0';
    *line = buffer->data;
    return LINE_READY;
}

ssize_t linebuf_fill(LineBuffer *buffer, int fd)
{
    if (buffer->length == buffer->capacity) {
        size_t wanted = buffer->capacity ? buffer->capacity * 2 : INITIAL_CAPACITY;
        if (wanted > buffer->limit) wanted = buffer->limit;
        char *grown = wanted > buffer->capacity ? realloc(buffer->data, wanted) : NULL;
        if (!grown) return -1;
        buffer->data = grown;
        buffer->capacity = wanted;
    }
    ssize_t received;
    do {
        received = recv(fd, buffer->data + buffer->length, buffer->capacity - buffer->length, 0);
    } while (received < 0 && errno == EINTR);
    if (received > 0) buffer->length += (size_t)received;
    return received;
}
