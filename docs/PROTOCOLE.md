# Protocole

Une connexion TCP, un message JSON par ligne, en UTF-8. Une requête fait 8 Ko au plus.

```
→ {"id": 7, "action": "BOOSTER", "contenu": {}}
← {"type": "REPONSE", "id": 7, "action": "BOOSTER", "code": 200, "contenu": {"cartes": [...], "bloc": 42}}
← {"type": "NOTIFICATION", "action": "BLOC_MINE", "contenu": {"bloc": 42}}
```

`id` est choisi par le client et recopié dans la réponse. Une notification peut arriver à tout moment, même entre une requête et sa réponse.

| Code | Sens |
|---|---|
| 200 | c'est fait |
| 400 | requête mal formée ou valeur interdite |
| 401 | identifiants refusés, ou connexion nécessaire |
| 404 | joueur ou demande introuvable |
| 409 | la règle du jeu s'y oppose |
| 500 | le serveur n'a pas pu enregistrer l'action ; rien n'a changé |

Une erreur porte toujours `{"message": "..."}`, prêt à être affiché.

## Actions

### Comptes

| Action | Contenu | Réponse |
|---|---|---|
| `INSCRIPTION` | `pseudo`, `motDePasse` (8 à 128 octets) | profil |
| `CONNEXION` | `pseudo`, `motDePasse` ; un bot envoie `jetonBot` à la place | profil |
| `PROFIL` | | profil |
| `JOUEURS` | | `joueurs` : `pseudo`, `bot` |

Un profil contient `id`, `pseudo`, `bot`, `victoires`, `defaites`, `boosters`, `prochainBooster` (secondes), `cartes` et `modeles`
(créatures différentes). Au cinquième mot de passe refusé, la connexion est coupée. Un compte n'a qu'une session à la fois.

### Cartes

| Action | Contenu | Réponse |
|---|---|---|
| `CATALOGUE` | | `cartes` : les 52 modèles |
| `COLLECTION` | `joueur` (soi-même par défaut) | `joueur`, `cartes` |
| `DECK` | `cartes` : cinq identifiants au plus | `deck` |
| `BOOSTER` | | `cartes`, `bloc` |
| `RECYCLER` | `cartes` : cinq identifiants hors du deck | profil, `bloc` |
| `CREER_CARTE` | `nom`, `atk`, `def`, `pv`, `vitesse`, `famille` | `cartes`, `bloc` |

Une carte contient `id`, `modele`, `nom`, `atk`, `def`, `pv`, `vitesse`, `rarete`, `famille`, `description` et `dansDeck`.

### Combats et échanges

| Action | Contenu | Réponse |
|---|---|---|
| `COMBAT` | `adversaire`, `cartes` : trois du deck | demande |
| `ECHANGE` | `receveur`, `carteOfferte`, `carteDemandee` | demande |
| `ACCEPTER` | `demande`, et `cartes` (trois du deck) pour un combat | demande |
| `REFUSER` | `demande` (par le destinataire) | demande |
| `ANNULER` | `demande` (par l'auteur) | demande |

Une demande contient `demande` (son numéro), `genre` (`COMBAT` ou `ECHANGE`), `de` et `vers`. Un joueur en a trois en attente au plus.

```mermaid
sequenceDiagram
    participant A as Alice
    participant S as Serveur
    participant B as Bob
    A->>S: COMBAT {adversaire: Bob, cartes}
    S-->>A: 200, demande 12
    S-->>B: COMBAT_PROPOSE {demande: 12}
    B->>S: ACCEPTER {demande: 12, cartes}
    Note over S: combat, bloc et victoires<br/>dans une seule transaction
    S-->>A: COMBAT_RESULTAT
    S-->>B: COMBAT_RESULTAT
    S-->>B: 200
```

### Discussion, tableaux et chaîne

| Action | Contenu | Réponse |
|---|---|---|
| `MESSAGE` | `texte` (280 caractères), `destinataire` facultatif | |
| `CLASSEMENT` | | `joueurs` : les vingt premiers |
| `HISTORIQUE` | | `combats` : les vingt derniers du joueur |
| `BLOCS` | `avant` (−1 pour les derniers), `limite` (1 à 50) | `blocs`, du plus récent au plus ancien |
| `VERIFIER` | | `valide`, `blocs`, `message`, `blocFautif` s'il y en a un |

## Notifications

| Notification | Reçue par | Contenu |
|---|---|---|
| `JOUEUR_CONNECTE`, `JOUEUR_DECONNECTE` | tous | `pseudo`, `bot` |
| `MESSAGE` | tous, ou le destinataire | `de`, `texte`, `prive` |
| `COMBAT_PROPOSE` | le joueur défié | demande |
| `ECHANGE_PROPOSE` | le receveur | demande, `cartes` : `offerte`, `demandee` |
| `DEMANDE_REFUSEE`, `DEMANDE_ANNULEE`, `DEMANDE_EXPIREE` | les deux joueurs | demande |
| `COMBAT_RESULTAT` | les deux joueurs | `attaquant`, `defenseur`, `gagnant`, `campGagnant`, `manches`, `equipes`, `coups`, `bloc` |
| `ECHANGE_CONCLU` | les deux joueurs | `de`, `vers`, `offerte`, `demandee`, `bloc` |
| `TIRAGE_RARE` | tous | `pseudo`, `carte`, `rarete` (épique ou mieux) |
| `BLOC_MINE` | tous | `bloc` |

Chaque élément de `coups` contient `camp` (0 pour l'attaquant), `attaquant`, `cible`, `degats`, `pvRestants`, `avantage` (1, 0 ou −1) et `critique`.
Les deux clients rejouent cette liste ; ils ne calculent aucun combat.
