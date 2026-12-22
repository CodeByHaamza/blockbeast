#include "check.h"
#include "rules.h"

/* Hasard truqué : toujours la même valeur, ramenée sous la borne. */
typedef struct {
    Random base;
    uint32_t value;
} Fixed;

static uint32_t fixed_below(Random *self, uint32_t bound)
{
    uint32_t value = ((Fixed *)self)->value;
    return value < bound ? value : bound - 1;
}

static Fixed fixed(uint32_t value) { return (Fixed){{fixed_below}, value}; }

static void families_form_a_cycle(void)
{
    CHECK(family_advantage(FAMILY_CROCS, FAMILY_CORNES) == 1);
    CHECK(family_advantage(FAMILY_CORNES, FAMILY_ECAILLES) == 1);
    CHECK(family_advantage(FAMILY_ECAILLES, FAMILY_AILES) == 1);
    CHECK(family_advantage(FAMILY_AILES, FAMILY_CROCS) == 1);
    CHECK(family_advantage(FAMILY_CORNES, FAMILY_CROCS) == -1);
    CHECK(family_advantage(FAMILY_CROCS, FAMILY_ECAILLES) == 0);
    CHECK(family_advantage(FAMILY_AILES, FAMILY_AILES) == 0);
}

static Fighter fighter(int id, int atk, int def, int hp, int speed)
{
    return (Fighter){.id = id, .atk = atk, .def = def, .hp = hp, .speed = speed, .family = FAMILY_CROCS};
}

static void team_of(Fighter team[TEAM_SIZE], int first_id, Fighter model)
{
    for (int i = 0; i < TEAM_SIZE; i++) {
        team[i] = model;
        team[i].id = first_id + i;
    }
}

static void the_fastest_strikes_first_and_wounds_remain(void)
{
    Fighter strong[TEAM_SIZE], weak[TEAM_SIZE];
    team_of(strong, 1, fighter(0, 50, 20, 100, 90));
    team_of(weak, 11, fighter(0, 20, 20, 60, 10));
    Fixed random = fixed(1); /* +1 dégât, jamais de critique */
    Battle battle;
    battle_run(strong, weak, &random.base, &battle);

    CHECK(battle.winner_side == 0);
    const Strike *first = &battle.strikes[0], *answer = &battle.strikes[1];
    CHECK(first->attacker_id == 1 && first->target_id == 11);
    CHECK(first->damage == 41 && first->target_hp == 19); /* 50 - 20/2 + 1 */
    CHECK(answer->damage == 11 && answer->target_hp == 89);
    /* La deuxième adversaire affronte une carte déjà blessée. */
    CHECK(battle.strikes[2].target_hp == 0);
    CHECK(battle.strikes[3].target_id == 12);
    CHECK(battle.strikes[4].target_hp == 78);
    CHECK(battle.strikes[battle.strike_count - 1].target_id == 13);
}

static void every_battle_ends(void)
{
    Fighter walls[2][TEAM_SIZE];
    team_of(walls[0], 1, fighter(0, 5, 75, 230, 50));
    team_of(walls[1], 11, fighter(0, 5, 75, 230, 50));
    Fixed random = fixed(0);
    Battle battle;
    battle_run(walls[0], walls[1], &random.base, &battle);
    CHECK(battle.strike_count > 0 && battle.strike_count <= STRIKES_MAX);
    CHECK(battle.winner_side == 0 || battle.winner_side == 1);
    for (int i = 0; i < 2000; i++) {
        battle_run(walls[0], walls[1], random_system(), &battle);
        CHECK(battle.strike_count <= STRIKES_MAX);
    }
}

/* Le tirage d'origine pesait chaque carte, pas chaque rareté : avec 3
 * mythiques sur 52 cartes, le « 1 % » annoncé valait en réalité 0,25 %. */
static void rarities_follow_the_announced_odds(void)
{
    enum { DRAWS = 200000 };
    static const double expected[RARITY_COUNT] = {.39, .30, .15, .10, .05, .01};
    int counts[RARITY_COUNT] = {0};
    for (int i = 0; i < DRAWS; i++) counts[rarity_draw(random_system(), false)]++;
    for (int i = 0; i < RARITY_COUNT; i++) {
        double share = (double)counts[i] / DRAWS;
        CHECK(share > expected[i] - .01 && share < expected[i] + .01);
    }
    CHECK(counts[RARITY_MYTHIQUE] > DRAWS / 200);
    for (int i = 0; i < 5000; i++) CHECK(rarity_draw(random_system(), true) != RARITY_COMMUN);

    Fixed lowest = fixed(0), highest = fixed(UINT32_MAX);
    CHECK(rarity_draw(&lowest.base, false) == RARITY_COMMUN);
    CHECK(rarity_draw(&highest.base, false) == RARITY_MYTHIQUE);
}

static void the_forge_refuses_cheaters(void)
{
    ForgeOrder fair = {.name = "Loup-garou", .atk = 45, .def = 30, .hp = 90, .speed = 60, .family = "crocs"};
    CHECK(forge_error(&fair) == NULL);
    ForgeOrder order = fair;
    order.atk = 999999;
    CHECK(forge_error(&order) != NULL);
    order = fair; order.atk = 70; order.def = 50;
    CHECK(forge_cost(&order) > FORGE_BUDGET && forge_error(&order) != NULL);
    order = fair; order.hp = -5;
    CHECK(forge_error(&order) != NULL);
    order = fair; order.family = "plumes";
    CHECK(forge_error(&order) != NULL);
    order = fair; order.name = "a\nb";
    CHECK(forge_error(&order) != NULL);
}

static void names_are_checked(void)
{
    CHECK(username_error("hamza_06") == NULL);
    CHECK(username_error("ab") != NULL);
    CHECK(username_error("un-pseudo-bien-trop-long") != NULL);
    CHECK(username_error("x'; DROP TABLE") != NULL);
    CHECK(username_error("Admin") != NULL);
    CHECK(text_length("Chèvre") == 6);
    CHECK(text_length("🐉") == 1);
    CHECK(text_length("\xc3") == -1);
    CHECK(text_length("\xed\xa0\x80") == -1); /* demi-zone Unicode interdite */
    CHECK(text_length("\x1b[31m") == -1);
    CHECK(text_length("\xc2\x9b" "31m") == -1); /* U+009B : « ESC [ » en un seul caractère */
    CHECK(text_length("\xc2\xa0") == 1);
}

int main(void)
{
    families_form_a_cycle();
    the_fastest_strikes_first_and_wounds_remain();
    every_battle_ends();
    rarities_follow_the_announced_odds();
    the_forge_refuses_cheaters();
    names_are_checked();
    return report("règles");
}
