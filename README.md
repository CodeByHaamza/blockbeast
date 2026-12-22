<div align="center">

<img src="assets/banner.svg" alt="BlockBeast : collectionne, forge, combats. Chaque carte est gravée dans une blockchain." width="100%">

<br><br>

<a href="https://iut.univ-cotedazur.fr/"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/logo-iut-dark.png">
  <img src="assets/logo-iut-light.png" alt="IUT Nice Côte d'Azur" height="56">
</picture></a>
&nbsp;&nbsp;&nbsp;&nbsp;
<a href="https://univ-cotedazur.fr/"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/logo-uca-dark.png">
  <img src="assets/logo-uca-light.png" alt="Université Côte d'Azur" height="42">
</picture></a>

<br>

<sub>SAÉ de troisième semestre, <b>BUT 2 Informatique</b>, IUT Nice Côte d'Azur</sub>

<br><br>

<a href="https://github.com/CodeByHaamza/blockbeast/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/CodeByHaamza/blockbeast/ci.yml?branch=main&style=for-the-badge&label=CI&labelColor=1b1233&color=4cc26b" alt="État de la CI"></a>
<a href="https://github.com/CodeByHaamza/blockbeast/releases/latest"><img src="https://img.shields.io/github/v/release/CodeByHaamza/blockbeast?style=for-the-badge&label=version&labelColor=1b1233&color=ffc93c" alt="Dernière version"></a>
<img src="https://img.shields.io/badge/C11-serveur-a55cf5?style=for-the-badge&labelColor=1b1233&logo=c&logoColor=white" alt="Serveur en C11">
<img src="https://img.shields.io/badge/JavaFX_21-client-ff6b3d?style=for-the-badge&labelColor=1b1233&logo=openjdk&logoColor=white" alt="Client JavaFX 21">
<img src="https://img.shields.io/badge/PostgreSQL_17-données-2fb4d6?style=for-the-badge&labelColor=1b1233&logo=postgresql&logoColor=white" alt="PostgreSQL 17">

<br><br>

**[Jouer](#jouer)** · **[Le jeu](#le-jeu)** · **[La chaîne](#la-chaîne)** · **[Sous le capot](#sous-le-capot)** · **[Tests](#tests)** · **[L'équipe](#léquipe)**

</div>

BlockBeast est un jeu de cartes à collectionner en réseau. Ouvre des boosters, forge tes propres créatures,
échange-les et défie les autres joueurs. Chaque tirage, chaque échange et chaque combat devient un bloc d'une
**blockchain écrite à la main en C**, que n'importe quel joueur peut recalculer sur sa machine.

<div align="center">
<img src="assets/captures/ouverture.webp" alt="Ouverture d'un booster : le paquet tremble, se déchire, et trois cartes se retournent" width="820">
</div>

## Jouer

Il faut [Docker](https://docs.docker.com/get-docker/), `make` et `openssl`.

```bash
git clone https://github.com/CodeByHaamza/blockbeast.git && cd blockbeast
make up      # base, serveur et deux bots
make play    # le jeu, dans ton terminal
```

Pour l'interface graphique, télécharge le client. Java est inclus.

| Système | Client |
|---|---|
| Windows | [BlockBeast-windows.zip](https://github.com/CodeByHaamza/blockbeast/releases/latest/download/BlockBeast-windows.zip) |
| Linux | [BlockBeast-linux.tar.gz](https://github.com/CodeByHaamza/blockbeast/releases/latest/download/BlockBeast-linux.tar.gz) |
| macOS (Apple Silicon) | [BlockBeast-macos.tar.gz](https://github.com/CodeByHaamza/blockbeast/releases/latest/download/BlockBeast-macos.tar.gz) |

Laisse `localhost:8080` dans le champ « Serveur », ou mets l'adresse de la machine qui héberge la partie.
Les fichiers ne sont pas signés : Windows et macOS demanderont une confirmation au premier lancement.
Avec Java 21 et Maven, `make client` évite le téléchargement.

<details>
<summary>Les autres commandes</summary>

| Commande | Effet |
|---|---|
| `make demo` | ajoute quatre joueurs, leurs cartes et leurs combats |
| `make logs` | suit le journal du serveur |
| `make test` | joue tous les tests dans des conteneurs |
| `make cards` | redessine les cartes depuis `data/cards.json` |
| `make down` | arrête tout, sans perdre les données |

</details>

## Le jeu

<table>
<tr>
<td width="50%"><img src="assets/captures/collection.webp" alt="La collection, triée par rareté"></td>
<td width="50%"><img src="assets/captures/combat.webp" alt="Un combat animé, coup par coup"></td>
</tr>
<tr>
<td><b>52 créatures à trouver</b>, en six raretés. L'album garde la trace de celles qui manquent, et cinq doubles se
recyclent en un booster.</td>
<td><b>Des combats à trois contre trois.</b> La plus rapide frappe d'abord. Crocs bat cornes, qui bat écailles, qui bat
ailes, qui bat crocs.</td>
</tr>
<tr>
<td><img src="assets/captures/atelier.webp" alt="L'atelier : les boosters et la forge"></td>
<td><img src="assets/captures/terminal.webp" alt="Le même jeu dans un terminal, au clavier"></td>
</tr>
<tr>
<td><b>Une forge.</b> Répartis 140 points entre attaque, défense, vie et vitesse, et donne un nom à ta créature.</td>
<td><b>Le même jeu en terminal</b>, aux flèches, avec les 52 portraits en pixels et les mêmes animations.</td>
</tr>
</table>

Les sons sont synthétisés à la volée, et tout se joue au clavier. `BotDebutant` se laisse battre, `BotExpert` beaucoup moins.
Le détail des calculs est dans [les règles](docs/REGLES.md).

## La chaîne

<div align="center">
<img src="assets/captures/triche.webp" alt="Un bloc modifié : il devient rouge, ainsi que tous ceux qui le suivent" width="820">
</div>

Chaque bloc contient l'empreinte SHA-256 du précédent et une preuve de travail. L'onglet « Chaîne » permet
d'**essayer de tricher** : modifie un vieux bloc, et tous les suivants virent au rouge. Mine-les à nouveau un par un, et ta copie
redevient cohérente, mais son dernier bloc n'est plus celui des autres joueurs.

C'est une chaîne centralisée, pas une cryptomonnaie : un seul serveur écrit les blocs. Elle rend la fraude visible,
elle ne l'empêche pas. [Le modèle complet](docs/ARCHITECTURE.md#la-chaîne) explique cette limite.

## Sous le capot

```mermaid
flowchart LR
    G["Client graphique<br/>JavaFX"] -- "JSON, une ligne<br/>par message" --> S
    T["Jeu en terminal<br/>C, sans bibliothèque"] --> S
    B["Bots<br/>C"] --> S
    S["Serveur C11<br/>un thread par joueur"] -- "une transaction<br/>par action" --> P[("PostgreSQL<br/>joueurs, cartes, blocs")]
```

- **Une action, une transaction, un bloc.** L'état du jeu et son bloc sont écrits ensemble, ou pas du tout.
- **Le serveur ne croit personne.** Propriété des cartes, budget de forge et équipes sont revérifiés à chaque action.
- **Une seule source pour les cartes.** `data/cards.json` produit le SQL, et un script dessine les 52 SVG et leurs portraits de terminal.
- **Aucun moteur de jeu.** Dessins vectoriels, particules, sons et rendu du terminal sont écrits à la main.

| Document | Contenu |
|---|---|
| [Architecture](docs/ARCHITECTURE.md) | modules, transactions, concurrence, chaîne |
| [Protocole](docs/PROTOCOLE.md) | les 20 actions et les notifications |
| [Règles](docs/REGLES.md) | combats, raretés, forge |
| [Avant / après](docs/AUDIT.md) | ce que la reprise a trouvé et corrigé |

## Tests

| Quoi | Comment |
|---|---|
| Règles, blocs, analyse des messages | tests unitaires en C, sous détection d'erreurs mémoire |
| Parties réelles | 65 tests en Python contre un vrai serveur et une vraie base, sous AddressSanitizer **et** ThreadSanitizer |
| Jeu en terminal | un pseudo-terminal, des touches, et la lecture de l'écran obtenu |
| Client graphique | JUnit, puis une partie complète de l'interface contre un bot à chaque push |
| Analyse statique | cppcheck, CodeQL, et zéro avertissement toléré à la compilation |

## L'équipe

Projet du groupe J, encadré par Thierry Vert, de septembre 2025 à janvier 2026.

| | Rôle |
|---|---|
| **Hamza Karrouchi** · [@CodeByHaamza](https://github.com/CodeByHaamza) | chef de projet, back-end C |
| **Damien Nouvellon** · [@Corbover](https://github.com/Corbover) | serveur, blockchain, tests |
| **Lucas Bagnis-Nguyen** | architecture, interface JavaFX |
| **Nino Bachilava** | design, logique de jeu |

La version 2, publiée ici, est une reprise complète menée par Hamza après le rendu. Elle garde l'idée, les règles de départ et les créatures
de l'équipe. [Ce qui a changé](docs/AUDIT.md).

<sub>Code sous [licence MIT](LICENSE). Polices Lilita One et Barlow sous licence OFL. Les logos appartiennent à leurs établissements.</sub>
