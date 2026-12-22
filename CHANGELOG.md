# Journal des versions

Le format suit [Keep a Changelog](https://keepachangelog.com/fr/1.1.0/), et les numéros le [versionnage sémantique](https://semver.org/lang/fr/).

## [2.0.1] - 2026-12-22

### Corrigé
- L'arrêt du serveur ne croise plus le ménage d'OpenSSL dans le thread d'un joueur qui part au même moment.

### Modifié
- JavaFX passe à 21.0.13.1.

## [2.0.0] - 2026-12-22

Reprise complète du projet rendu en janvier 2026.

### Ajouté
- Client JavaFX redessiné : ouverture de booster animée, combats rejoués coup par coup, sons synthétisés, navigation au clavier.
- Jeu en terminal, aux flèches, avec les portraits des 52 créatures.
- Explorateur de blocs, où l'on peut essayer de falsifier la chaîne.
- Familles de créatures, budget de forge, recyclage, album, booster offert chaque heure.
- Deux niveaux de bots, débutant et expert.
- 52 cartes dessinées pour le projet.
- Conteneurs, tests sous AddressSanitizer et ThreadSanitizer, clients autonomes pour Windows, Linux et macOS.

### Modifié
- Le protocole passe à un message JSON par ligne.
- Une action est une seule transaction, qui écrit l'état du jeu et son bloc.
- Les messages de discussion ne sont plus gravés dans la chaîne.

### Corrigé
- La chaîne ne peut plus perdre un bloc ni se scinder. Le détail est dans [docs/AUDIT.md](docs/AUDIT.md).

### Sécurité
- Requêtes paramétrées, mots de passe en PBKDF2, contrôle de propriété à chaque action, aucun secret dans le code.

## [1.0.0] - 2026-01

Version rendue par le groupe J pour la SAÉ de troisième semestre.
