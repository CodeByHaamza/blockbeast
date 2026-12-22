# Architecture

## Le serveur

| Module | Rôle |
|---|---|
| `main`, `linebuf` | connexions, découpage du flux TCP en lignes |
| `protocol` | lecture des messages, aiguillage, notifications |
| `session`, `requests` | joueurs connectés, demandes en attente (en mémoire) |
| `game` | les actions du jeu, une transaction chacune |
| `rules` | combats, tirages, forge : aucune entrée-sortie |
| `blockchain` | empreintes, minage, contrôle : aucune entrée-sortie |
| `db`, `auth` | requêtes paramétrées, mots de passe |

`rules` et `blockchain` ne connaissent ni la base ni le réseau. Le hasard leur est fourni par l'appelant : les tests le remplacent
par une suite connue, et chaque coup d'un combat devient prévisible.

### Une action = une transaction = un bloc

```mermaid
sequenceDiagram
    participant J as Joueur
    participant G as game.c
    participant P as PostgreSQL
    J->>G: BOOSTER
    G->>P: BEGIN
    G->>P: retire un booster, s'il en reste
    G->>P: crée trois cartes
    G->>P: lit le dernier bloc
    Note over G: mine le suivant
    G->>P: ajoute le bloc
    G->>P: COMMIT
    G-->>J: les cartes, le numéro du bloc
```

Si une étape échoue, tout est annulé : ni carte, ni bloc, ni booster perdu. Le dernier bloc est relu en base à chaque fois :
aucune copie en mémoire ne peut s'en écarter.

### Concurrence

Chaque joueur a son thread. Un verrou protège l'unique connexion à la base, donc les actions s'enchaînent une par une ;
c'est aussi ce qui garantit une chaîne sans embranchement. Le hachage des mots de passe, volontairement lent, se fait hors du verrou.
Un joueur dont le réseau ne suit plus est déconnecté après deux secondes d'attente.

L'arrêt passe par `signalfd` : le signal est lu comme un message ordinaire, puis les sessions se ferment proprement.

**Limite assumée** : une transaction à la fois suffit pour les 64 joueurs prévus. Au-delà, il faudrait un groupe de connexions et un verrou
en base réservé au minage.

## La chaîne

L'empreinte d'un bloc est le SHA-256 de `id|horodatage|précédent|idAuteur|contenu|nonce`. Le minage cherche un `nonce` qui donne trois zéros
en tête, soit environ 4 000 essais. `contenu` est conservé tel quel, en texte : le relire à travers un type JSON changerait son empreinte.

`VERIFIER` contrôle pour chaque bloc, dans l'ordre, son numéro, son lien, son empreinte et sa preuve de travail. Le client Java refait ces calculs
de son côté, sans croire le serveur ([`Block.java`](../client/src/main/java/fr/blockbeast/model/Block.java)).

Ce que cela garantit :

- modifier une ligne de la base se voit, et le bloc fautif est désigné ;
- un joueur peut vérifier seul toute l'histoire du jeu.

Ce que cela ne garantit pas : l'administrateur de la base peut recalculer tous les blocs. Seule la comparaison avec une empreinte
gardée ailleurs le trahirait. Une vraie blockchain répond à ce problème par la distribution, hors du sujet ici.

## La base

Le schéma est dans [`db/01_schema.sql`](../db/01_schema.sql). `cards` contient les exemplaires possédés ; la vue `card_details` présente de la même façon
les cartes du catalogue et celles qui sont forgées. Une carte recyclée perd son propriétaire mais reste en base, car des blocs la citent.

## Les clients

**JavaFX.** `net` parle le protocole, `model` contient des données immuables, `ui` affiche. L'objet `Game` observe les notifications et les vues observent
`Game`. Les cartes sont des SVG lus par un petit analyseur maison, et les sons sont calculés depuis des formules : aucun fichier audio.

**Terminal.** `term` gère le mode brut et ne réécrit que les cellules modifiées, `widgets` fournit listes et champs, `screens` les écrans. Un texte venu
d'un autre joueur ne peut contenir aucun caractère de contrôle.

**Bots.** Ils utilisent le même protocole que tout le monde, avec un jeton à la place du mot de passe.
