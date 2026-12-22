#include "blockchain.h"
#include "check.h"

/* Empreinte recalculée hors du projet, avec Python (hashlib) : elle garantit
 * que le format haché reste celui de la documentation. */
static void hash_follows_the_documented_format(void)
{
    Block block = {.id = 7, .timestamp = 1700000000, .nonce = 42, .actor_id = 3, .payload = "{\"action\":\"test\"}"};
    char hash[HASH_HEX + 1];
    memset(block.prev_hash, 'a', HASH_HEX);
    block_hash(&block, hash);
    CHECK_TEXT(hash, "258ef2cf81823eb4874a6ddfa1b08319696517043ab89b2a41d6119715c3f81a");
}

static void mined_blocks_form_a_valid_chain(void)
{
    Block genesis = block_mine_next(NULL, 0, "{}", 1);
    Block second = block_mine_next(&genesis, 1, "{\"a\":1}", 2);
    Block third = block_mine_next(&second, 2, "{\"a\":2}", 3);
    CHECK(strncmp(third.hash, "000", CHAIN_DIFFICULTY) == 0);
    CHECK(block_check(NULL, &genesis) == BLOCK_VALID);
    CHECK(block_check(&genesis, &second) == BLOCK_VALID);
    CHECK(block_check(&second, &third) == BLOCK_VALID);
}

/* Le défaut d'origine : chaque connexion se raccrochait à la genèse. */
static void a_fork_is_rejected(void)
{
    Block genesis = block_mine_next(NULL, 0, "{}", 1);
    Block second = block_mine_next(&genesis, 1, "{}", 2);
    Block fork = block_mine_next(&genesis, 1, "{}", 3);
    fork.id = 2;
    CHECK(block_check(&second, &fork) == BLOCK_BAD_LINK);
}

static void any_change_is_detected(void)
{
    Block genesis = block_mine_next(NULL, 0, "{}", 1);
    Block good = block_mine_next(&genesis, 1, "{\"gagnant\":1}", 2);

    Block forged = good;
    forged.payload = "{\"gagnant\":2}";
    CHECK(block_check(&genesis, &forged) == BLOCK_BAD_HASH);

    /* Recalculer le hash ne suffit pas : il faut refaire le travail. */
    forged.nonce = 0;
    do {
        forged.nonce++;
        block_hash(&forged, forged.hash);
    } while (strncmp(forged.hash, "000", CHAIN_DIFFICULTY) == 0);
    CHECK(block_check(&genesis, &forged) == BLOCK_BAD_WORK);

    Block other_actor = good, other_time = good, gap = good;
    other_actor.actor_id = 9;
    other_time.timestamp++;
    gap.id = 5;
    CHECK(block_check(&genesis, &other_actor) == BLOCK_BAD_HASH);
    CHECK(block_check(&genesis, &other_time) == BLOCK_BAD_HASH);
    CHECK(block_check(&genesis, &gap) == BLOCK_BAD_ID);
}

int main(void)
{
    hash_follows_the_documented_format();
    mined_blocks_form_a_valid_chain();
    a_fork_is_rejected();
    any_change_is_detected();
    return report("blockchain");
}
