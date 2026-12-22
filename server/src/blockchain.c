#include "blockchain.h"

#include <inttypes.h>
#include <openssl/evp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NO_PREVIOUS "0000000000000000000000000000000000000000000000000000000000000000"

static void require(bool ok)
{
    if (ok) return;
    fputs("OpenSSL : SHA-256 indisponible\n", stderr);
    abort();
}

/* Tout ce qui précède le nonce ne change pas pendant le minage : on ne le
 * hache qu'une fois, puis on repart de cette copie à chaque essai. */
static EVP_MD_CTX *hash_prefix(const Block *block)
{
    char head[160];
    int length = snprintf(head, sizeof head, "%d|%" PRId64 "|%s|%d|",
                          block->id, block->timestamp, block->prev_hash, block->actor_id);
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    require(ctx && EVP_DigestInit_ex(ctx, EVP_sha256(), NULL)
            && EVP_DigestUpdate(ctx, head, (size_t)length)
            && EVP_DigestUpdate(ctx, block->payload, strlen(block->payload)));
    return ctx;
}

static void hash_finish(const EVP_MD_CTX *prefix, EVP_MD_CTX *scratch, int64_t nonce, char out[HASH_HEX + 1])
{
    char tail[32];
    unsigned char digest[EVP_MAX_MD_SIZE];
    int length = snprintf(tail, sizeof tail, "|%" PRId64, nonce);
    require(EVP_MD_CTX_copy_ex(scratch, prefix)
            && EVP_DigestUpdate(scratch, tail, (size_t)length)
            && EVP_DigestFinal_ex(scratch, digest, NULL));

    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < HASH_HEX / 2; i++) {
        out[2 * i] = hex[digest[i] >> 4];
        out[2 * i + 1] = hex[digest[i] & 15];
    }
    out[HASH_HEX] = '\0';
}

static bool has_proof_of_work(const char *hash)
{
    return strspn(hash, "0") >= CHAIN_DIFFICULTY;
}

void block_hash(const Block *block, char out[HASH_HEX + 1])
{
    EVP_MD_CTX *prefix = hash_prefix(block);
    EVP_MD_CTX *scratch = EVP_MD_CTX_new();
    require(scratch != NULL);
    hash_finish(prefix, scratch, block->nonce, out);
    EVP_MD_CTX_free(scratch);
    EVP_MD_CTX_free(prefix);
}

Block block_mine_next(const Block *previous, int actor_id, const char *payload, int64_t timestamp)
{
    Block block = {
        .id = previous ? previous->id + 1 : 0,
        .timestamp = timestamp,
        .nonce = -1,
        .actor_id = actor_id,
        .payload = payload,
    };
    memcpy(block.prev_hash, previous ? previous->hash : NO_PREVIOUS, sizeof block.prev_hash);

    EVP_MD_CTX *prefix = hash_prefix(&block);
    EVP_MD_CTX *scratch = EVP_MD_CTX_new();
    require(scratch != NULL);
    do {
        block.nonce++;
        hash_finish(prefix, scratch, block.nonce, block.hash);
    } while (!has_proof_of_work(block.hash));
    EVP_MD_CTX_free(scratch);
    EVP_MD_CTX_free(prefix);
    return block;
}

BlockFault block_check(const Block *previous, const Block *block)
{
    char expected[HASH_HEX + 1];
    if (block->id != (previous ? previous->id + 1 : 0)) return BLOCK_BAD_ID;
    if (strcmp(block->prev_hash, previous ? previous->hash : NO_PREVIOUS) != 0) return BLOCK_BAD_LINK;
    block_hash(block, expected);
    if (strcmp(block->hash, expected) != 0) return BLOCK_BAD_HASH;
    if (!has_proof_of_work(block->hash)) return BLOCK_BAD_WORK;
    return BLOCK_VALID;
}

const char *block_fault_text(BlockFault fault)
{
    switch (fault) {
    case BLOCK_VALID:    return "chaîne intacte";
    case BLOCK_BAD_ID:   return "numérotation interrompue";
    case BLOCK_BAD_LINK: return "lien rompu avec le bloc précédent";
    case BLOCK_BAD_HASH: return "contenu modifié après le minage";
    case BLOCK_BAD_WORK: return "preuve de travail absente";
    }
    return "défaut inconnu";
}
