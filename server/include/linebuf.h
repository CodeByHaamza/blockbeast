/* Découpe un flux TCP en lignes. Un recv() peut livrer une demi-ligne ou
 * plusieurs lignes d'un coup : c'est ici, et nulle part ailleurs, qu'on le gère. */
#ifndef BB_LINEBUF_H
#define BB_LINEBUF_H

#include <stddef.h>
#include <sys/types.h>

/* Une demande est courte ; une réponse peut contenir toute une collection. */
#define REQUEST_MAX_BYTES 8192
#define ANSWER_MAX_BYTES (16 * 1024 * 1024)

typedef struct {
    char *data;
    size_t capacity;
    size_t limit;    /* longueur maximale d'une ligne */
    size_t length;   /* octets présents */
    size_t consumed; /* octets de la ligne déjà rendue */
} LineBuffer;

typedef enum { LINE_READY, LINE_NEED_MORE, LINE_TOO_LONG } LineStatus;

LineBuffer linebuf_new(size_t limit);
void linebuf_free(LineBuffer *buffer);

/* Rend la prochaine ligne complète, sans son saut de ligne. Le pointeur
 * reste valable jusqu'à l'appel suivant. */
LineStatus linebuf_next(LineBuffer *buffer, char **line);

/* Lit le descripteur. Même retour que recv() : 0 à la fermeture, < 0 en erreur. */
ssize_t linebuf_fill(LineBuffer *buffer, int fd);

#endif
