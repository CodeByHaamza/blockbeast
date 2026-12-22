/* La chaîne de blocs, sans base ni réseau : hacher, miner, contrôler. */
#ifndef BB_BLOCKCHAIN_H
#define BB_BLOCKCHAIN_H

#include <stdint.h>

#define HASH_HEX 64
#define CHAIN_DIFFICULTY 3 /* zéros en tête du hash : environ 4 000 essais par bloc */

typedef struct {
    int id;
    int64_t timestamp;
    char prev_hash[HASH_HEX + 1];
    int64_t nonce;
    char hash[HASH_HEX + 1];
    int actor_id;        /* joueur à l'origine de l'action, 0 pour le système */
    const char *payload; /* JSON de l'action, appartient à l'appelant */
} Block;

typedef enum {
    BLOCK_VALID,
    BLOCK_BAD_ID,   /* trou ou doublon dans la numérotation */
    BLOCK_BAD_LINK, /* ne pointe pas vers le bloc précédent */
    BLOCK_BAD_HASH, /* contenu modifié après le minage */
    BLOCK_BAD_WORK  /* preuve de travail absente */
} BlockFault;

/* SHA-256 de "id|timestamp|prev_hash|actor_id|payload|nonce". */
void block_hash(const Block *block, char out[HASH_HEX + 1]);

/* Construit et mine le bloc qui suit `previous` (NULL pour le bloc genèse). */
Block block_mine_next(const Block *previous, int actor_id, const char *payload, int64_t timestamp);

BlockFault block_check(const Block *previous, const Block *block);
const char *block_fault_text(BlockFault fault);

#endif
