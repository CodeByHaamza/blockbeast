# Règles du jeu

Le code correspondant est dans [`server/src/rules.c`](../server/src/rules.c), sans base ni réseau.

## Démarrer

Un nouveau joueur reçoit cinq cartes (trois communes, deux peu communes), déjà dans son deck, et trois boosters.
On gagne ensuite un booster par combat gagné, et un par heure tant qu'on en a moins de dix.

## Boosters

Trois cartes. Les deux premières suivent ces probabilités, la dernière n'est jamais commune.

| Rareté | Cartes 1 et 2 | Carte 3 |
|---|---:|---:|
| Commun | 39 % | – |
| Peu commun | 30 % | 49,2 % |
| Rare | 15 % | 24,6 % |
| Épique | 10 % | 16,4 % |
| Légendaire | 5 % | 8,2 % |
| Mythique | 1 % | 1,6 % |

Cinq cartes hors du deck se recyclent en un booster.

## Combat

Chaque joueur choisit trois cartes de son deck, dans leur ordre d'entrée.

1. À chaque manche, la carte la plus rapide frappe d'abord ; à égalité, le hasard décide.
2. L'autre riposte si elle tient encore debout.
3. Une carte à 0 PV sort, et la suivante entre à la manche d'après. La gagnante garde ses blessures.
4. Le premier qui n'a plus de carte a perdu.

Les dégâts d'un coup, dans l'ordre :

| Étape | Calcul |
|---|---|
| Base | attaque − défense ÷ 2, et au moins un quart de l'attaque |
| Hasard | + 0 à 4 |
| Famille dominante | × 1,25 |
| Famille dominée | × 0,8 |
| Coup critique (1 sur 10) | × 1,5 |

**Crocs** bat **cornes**, qui bat **écailles**, qui bat **ailes**, qui bat **crocs**.

## Forge

Forger une créature coûte un booster. Son coût ne doit pas dépasser 140 points :

> attaque + défense + PV ÷ 2 + vitesse ÷ 4

| | Minimum | Maximum |
|---|---:|---:|
| Attaque | 5 | 70 |
| Défense | 5 | 50 |
| PV | 30 | 150 |
| Vitesse | 1 | 100 |

## Échanges

Une carte contre une carte, avec un joueur connecté. L'échange est revérifié au moment où il est accepté :
une carte promise à deux joueurs n'est donnée qu'une fois. Une demande sans réponse expire au bout d'une minute.
