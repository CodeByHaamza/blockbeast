/* Les dessins des cartes, réduits pour le terminal. */
#ifndef BB_PORTRAITS_H
#define BB_PORTRAITS_H

#include <stdint.h>

#define PORTRAIT_WIDTH 40
#define PORTRAIT_HEIGHT 30

typedef struct {
    const char *id;       /* C001... ou forge-crocs... */
    uint32_t colors[16];  /* 0xRRVVBB */
    const char *pixels;   /* un chiffre hexadécimal par pixel, ligne par ligne */
} Portrait;

extern const Portrait PORTRAITS[];
extern const int PORTRAIT_COUNT;

#endif
