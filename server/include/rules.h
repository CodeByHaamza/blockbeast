/* Les règles du jeu, sans base ni réseau. Le hasard est fourni par
 * l'appelant : les tests le remplacent par une suite connue. */
#ifndef BB_RULES_H
#define BB_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DECK_SIZE 5
#define TEAM_SIZE 3
#define BOOSTER_SIZE 3
#define STARTER_BOOSTERS 3
#define RECYCLE_SIZE 5 /* cartes rendues pour un booster */
#define BOOSTER_CAP 10 /* au-delà, le temps n'offre plus rien */

#define FORGE_BUDGET 140
#define FORGE_ATK_MIN 5
#define FORGE_ATK_MAX 70
#define FORGE_DEF_MIN 5
#define FORGE_DEF_MAX 50
#define FORGE_HP_MIN 30
#define FORGE_HP_MAX 150
#define FORGE_SPEED_MIN 1
#define FORGE_SPEED_MAX 100
#define USERNAME_MIN 3
#define USERNAME_MAX 16
#define CARD_NAME_MAX 24 /* caractères */
#define CARD_NAME_BYTES (CARD_NAME_MAX * 4 + 1)

typedef enum { FAMILY_CROCS, FAMILY_CORNES, FAMILY_ECAILLES, FAMILY_AILES, FAMILY_COUNT } Family;
typedef enum { RARITY_COMMUN, RARITY_PEU_COMMUN, RARITY_RARE, RARITY_EPIQUE, RARITY_LEGENDAIRE,
               RARITY_MYTHIQUE, RARITY_COUNT } Rarity;

/* Les noms partagés avec la base et le protocole. */
const char *rarity_name(Rarity rarity);
bool family_parse(const char *name, Family *out);

typedef struct Random {
    /* Un entier uniforme dans [0, bound[. */
    uint32_t (*below)(struct Random *self, uint32_t bound);
} Random;

Random *random_system(void);

typedef struct {
    int id;
    int atk, def, hp, speed;
    Family family;
} Fighter;

typedef struct {
    int attacker_side;  /* 0 : l'attaquant du combat, 1 : le défenseur */
    int attacker_id, target_id;
    int damage;
    int target_hp;      /* points de vie restants */
    int advantage;      /* 1 : famille dominante, -1 : dominée, 0 : neutre */
    bool critical;
} Strike;

#define STRIKES_MAX 400

typedef struct {
    Strike strikes[STRIKES_MAX];
    int strike_count;
    int rounds;
    int winner_side;
} Battle;

/* Crocs > cornes > écailles > ailes > crocs. */
int family_advantage(Family attacker, Family target);

/* Trois contre trois : la plus rapide frappe d'abord, la suivante entre quand
 * une carte tombe, et la gagnante garde les coups reçus. */
void battle_run(const Fighter first[TEAM_SIZE], const Fighter second[TEAM_SIZE], Random *random, Battle *battle);

/* Tire la rareté, puis une carte dans cette rareté. `guaranteed` exclut les
 * communes : c'est la dernière carte de chaque booster. */
Rarity rarity_draw(Random *random, bool guaranteed);

typedef struct {
    const char *name;
    int atk, def, hp, speed;
    const char *family;
} ForgeOrder;

int forge_cost(const ForgeOrder *order);
/* NULL si l'ordre est valable, sinon la raison du refus. */
const char *forge_error(const ForgeOrder *order);
const char *username_error(const char *name);

/* Nombre de caractères UTF-8, ou -1 si le texte est mal formé ou contient des
 * caractères de contrôle. */
int text_length(const char *text);

#endif
