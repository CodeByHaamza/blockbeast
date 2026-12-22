#include "rules.h"

#include <ctype.h>
#include <openssl/rand.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define COUNT(array) (sizeof(array) / sizeof *(array))

static const char *const FAMILIES[FAMILY_COUNT] = {"crocs", "cornes", "ecailles", "ailes"};
static const char *const RARITIES[RARITY_COUNT] = {"commun", "peu_commun", "rare", "epique", "legendaire", "mythique"};
static const uint32_t RARITY_WEIGHTS[RARITY_COUNT] = {39, 30, 15, 10, 5, 1};

const char *rarity_name(Rarity rarity) { return RARITIES[rarity]; }

bool family_parse(const char *name, Family *out)
{
    for (int i = 0; i < FAMILY_COUNT; i++) {
        if (strcmp(name, FAMILIES[i]) == 0) {
            *out = (Family)i;
            return true;
        }
    }
    return false;
}

/* ------------------------------------------------------------------ hasard */

static uint32_t system_below(Random *self, uint32_t bound)
{
    (void)self;
    /* On rejette la queue de l'intervalle, sinon le modulo favorise les petits. */
    uint32_t value, limit = UINT32_MAX - UINT32_MAX % bound;
    do {
        if (RAND_bytes((unsigned char *)&value, sizeof value) != 1) abort();
    } while (value >= limit);
    return value % bound;
}

Random *random_system(void)
{
    static Random system = {system_below};
    return &system;
}

/* ------------------------------------------------------------------ combat */

int family_advantage(Family attacker, Family target)
{
    if ((attacker + 1) % FAMILY_COUNT == target) return 1;
    if ((target + 1) % FAMILY_COUNT == attacker) return -1;
    return 0;
}

static Strike strike_roll(const Fighter *attacker, const Fighter *target, int target_hp, Random *random)
{
    Strike strike = {.attacker_id = attacker->id, .target_id = target->id};
    strike.advantage = family_advantage(attacker->family, target->family);
    strike.critical = random->below(random, 10) == 0;

    int damage = attacker->atk - target->def / 2;
    /* Une petite carte égratigne toujours : aucun combat ne s'éternise. */
    if (damage < attacker->atk / 4) damage = attacker->atk / 4;
    damage += (int)random->below(random, 5);
    if (strike.advantage > 0) damage = damage * 5 / 4;
    if (strike.advantage < 0) damage = damage * 4 / 5;
    if (strike.critical) damage = damage * 3 / 2;
    if (damage < 1) damage = 1;

    strike.damage = damage;
    strike.target_hp = target_hp > damage ? target_hp - damage : 0;
    return strike;
}

void battle_run(const Fighter first[TEAM_SIZE], const Fighter second[TEAM_SIZE], Random *random, Battle *battle)
{
    const Fighter *teams[2] = {first, second};
    int active[2] = {0, 0};
    int hp[2] = {first[0].hp, second[0].hp};
    memset(battle, 0, sizeof *battle);

    while (battle->strike_count + 2 <= STRIKES_MAX) {
        battle->rounds++;
        int gap = teams[0][active[0]].speed - teams[1][active[1]].speed;
        int faster = gap > 0 ? 0 : gap < 0 ? 1 : (int)random->below(random, 2);

        for (int turn = 0; turn < 2; turn++) {
            int side = turn == 0 ? faster : 1 - faster;
            int other = 1 - side;
            Strike strike = strike_roll(&teams[side][active[side]], &teams[other][active[other]], hp[other], random);
            strike.attacker_side = side;
            battle->strikes[battle->strike_count++] = strike;
            hp[other] = strike.target_hp;
            if (hp[other] > 0) continue;

            if (++active[other] == TEAM_SIZE) {
                battle->winner_side = side;
                return;
            }
            hp[other] = teams[other][active[other]].hp;
            break; /* la remplaçante entre à la manche suivante */
        }
    }
    /* Garde-fou : l'équipe la plus avancée l'emporte, puis la mieux portante. */
    battle->winner_side = active[0] != active[1] ? active[0] > active[1] : hp[1] > hp[0];
}

/* ----------------------------------------------------------------- booster */

Rarity rarity_draw(Random *random, bool guaranteed)
{
    int first = guaranteed ? RARITY_PEU_COMMUN : RARITY_COMMUN;
    uint32_t total = 0;
    for (int i = first; i < RARITY_COUNT; i++) total += RARITY_WEIGHTS[i];

    uint32_t roll = random->below(random, total);
    int rarity = first;
    while (roll >= RARITY_WEIGHTS[rarity]) roll -= RARITY_WEIGHTS[rarity++];
    return (Rarity)rarity;
}

/* -------------------------------------------------------------- validation */

int forge_cost(const ForgeOrder *order)
{
    return order->atk + order->def + order->hp / 2 + order->speed / 4;
}

static bool within(int value, int min, int max) { return value >= min && value <= max; }

const char *forge_error(const ForgeOrder *order)
{
    Family family;
    if (!within(text_length(order->name), 2, CARD_NAME_MAX)) return "Le nom doit faire de 2 à 24 caractères.";
    if (!family_parse(order->family, &family)) return "Famille inconnue.";
    if (!within(order->atk, FORGE_ATK_MIN, FORGE_ATK_MAX)) return "L'attaque va de 5 à 70.";
    if (!within(order->def, FORGE_DEF_MIN, FORGE_DEF_MAX)) return "La défense va de 5 à 50.";
    if (!within(order->hp, FORGE_HP_MIN, FORGE_HP_MAX)) return "Les points de vie vont de 30 à 150.";
    if (!within(order->speed, FORGE_SPEED_MIN, FORGE_SPEED_MAX)) return "La vitesse va de 1 à 100.";
    if (forge_cost(order) > FORGE_BUDGET) return "La carte dépasse le budget de la forge.";
    return NULL;
}

const char *username_error(const char *name)
{
    static const char *const reserved[] = {"admin", "serveur", "server", "system", "systeme", "tous", "all"};
    if (!within((int)strnlen(name, USERNAME_MAX + 1), USERNAME_MIN, USERNAME_MAX))
        return "Le pseudo doit faire de 3 à 16 caractères.";
    for (const char *c = name; *c; c++)
        if (!isalnum((unsigned char)*c) && *c != '_' && *c != '-')
            return "Le pseudo accepte les lettres sans accent, les chiffres, _ et -.";
    for (size_t i = 0; i < COUNT(reserved); i++)
        if (strcasecmp(name, reserved[i]) == 0) return "Ce pseudo est réservé.";
    return NULL;
}

int text_length(const char *text)
{
    int count = 0;
    for (const unsigned char *c = (const unsigned char *)text; *c; count++) {
        int extra;
        uint32_t code;
        if (*c < 0x20 || *c == 0x7f) return -1;
        if (*c < 0x80)      { extra = 0; code = *c; }
        else if (*c < 0xc2) return -1;
        else if (*c < 0xe0) { extra = 1; code = *c & 0x1f; }
        else if (*c < 0xf0) { extra = 2; code = *c & 0x0f; }
        else if (*c < 0xf5) { extra = 3; code = *c & 0x07; }
        else return -1;
        for (int i = 1; i <= extra; i++) {
            if ((c[i] & 0xc0) != 0x80) return -1;
            code = code << 6 | (c[i] & 0x3f);
        }
        if (code >= 0x80 && code < 0xa0) return -1; /* contrôles C1 : U+009B vaut « ESC [ » */
        if ((extra == 2 && (code < 0x800 || within((int)code, 0xd800, 0xdfff)))
            || (extra == 3 && !within((int)code, 0x10000, 0x10ffff))) return -1;
        c += extra + 1;
    }
    return count;
}
