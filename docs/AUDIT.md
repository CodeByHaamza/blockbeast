# Avant / après

La version rendue en janvier 2026 fonctionnait en démonstration. Pour la reprendre, elle a été relue, compilée et rejouée contre
une copie de sa base. Voici ce qui en est ressorti, et le test qui garde chaque correction.

## La chaîne

Sur les 661 blocs de la base d'origine :

| Constat | Blocs |
|---|---:|
| rattachés directement à la genèse | 511 |
| dont le précédent n'existe pas | 91 |
| correctement chaînés | 59 |

Deux causes. Les premières versions chaînaient depuis le premier bloc au lieu du dernier : le code rendu l'avait corrigé, mais les anciens blocs
étaient restés. Et la chaîne vivait en mémoire : quand la base refusait un bloc, il y restait quand même, et le suivant s'accrochait à un bloc absent.
Aujourd'hui, chaque bloc est miné depuis la base, dans la transaction de son action.
→ `test_concurrent_actions_make_one_single_chain`, `test_everything_survives_a_restart`

## Les failles

| Avant | Maintenant | Test |
|---|---|---|
| l'auteur d'un échange pouvait l'accepter lui-même | seul le destinataire répond | `test_only_the_receiver_can_accept` |
| on pouvait vider le deck d'un autre joueur | chaque carte est revérifiée | `test_the_deck_only_takes_your_own_cards` |
| une carte forgée pouvait avoir 999 999 d'attaque | budget contrôlé par le serveur | `test_the_forge_refuses_impossible_cards` |
| requêtes SQL assemblées avec le texte des joueurs | requêtes paramétrées | `test_garbage_gets_an_error_and_the_server_survives` |
| accès à la base écrits dans le code | variables d'environnement, secrets tirés au hasard | |

## Les bugs

| Avant | Maintenant | Test |
|---|---|---|
| la seconde commande d'un même paquet TCP était perdue | le flux est découpé en lignes | `test_two_commands_in_one_packet_are_both_answered` |
| sans terminal, 92 % d'un cœur et 376 Mo de journal | le serveur dort quand rien n'arrive | `test_an_idle_server_sleeps` |
| les PV choisis à la forge étaient ignorés | tous les champs sont pris en compte | `test_forging_uses_a_booster_and_every_field` |
| les bots partageaient les mêmes cartes | chacun a sa collection | `test_bots_play_by_the_rules` |
| combats et échanges jamais enregistrés dans leurs tables | écrits avec leur bloc | `test_a_battle_is_shown_to_both_and_recorded` |
| une mythique toutes les 400 cartes au lieu de 100 | probabilités vérifiées | tests unitaires des règles |

## Les choix

- **Commandes texte → JSON.** Un message par ligne, un numéro par requête, et une vraie distinction entre réponse et notification.
- **Discussion hors de la chaîne.** Un message n'a pas à être gravé pour toujours.
- **Des cartes toujours en pleine forme.** Les PV perdus ne sont plus conservés d'un combat à l'autre.
- **Images dessinées pour le projet.** Il en manquait ; les 52 créatures ont maintenant chacune la leur.

## Ajouts

Familles, budget de forge, recyclage, album, boosters horaires, jeu en terminal aux flèches, animations, sons, explorateur de blocs, bots de deux
niveaux, conteneurs, détection d'erreurs mémoire et intégration continue.
