# Contribuer

```bash
make up        # base, serveur, deux bots
make play      # jouer dans le terminal
make client    # jouer avec l'interface graphique
make test      # tous les tests
```

## Conventions

- **Langue** : code en anglais ; commentaires, messages, interface et documentation en français.
- **C** : C11, `-Wall -Wextra -Wpedantic -Wconversion -Werror`. Une règle du jeu va dans `rules.c`, sans base ni réseau.
  Une action de jeu tient dans une seule transaction, qui écrit aussi son bloc.
- **Java** : `-Xlint:all -Werror`. Les vues observent `Game` et n'écoutent jamais le réseau.
- **Cartes** : `data/cards.json` est la seule source. Après un changement, `make cards`.
- **Commits** : [Conventional Commits](https://www.conventionalcommits.org/fr/) en français, un sujet par commit.
- **Bug corrigé** : un test qui échoue sans la correction.
