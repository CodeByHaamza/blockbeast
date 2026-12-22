# Sécurité

Une faille se signale en privé, par l'onglet
[Security → Report a vulnerability](https://github.com/CodeByHaamza/blockbeast/security/advisories/new).

## Ce que le projet garantit

- Les mots de passe sont stockés avec PBKDF2-SHA-256, 210 000 itérations et un sel par joueur.
- Toutes les requêtes SQL sont paramétrées.
- Le serveur ne croit jamais le client : propriété des cartes, budget de forge et équipes sont revérifiés à chaque action.
- Aucun secret n'est dans le dépôt : `make env` les tire au hasard.

## Ce qu'il ne garantit pas

- Le trafic n'est pas chiffré. Pour jouer hors d'un réseau de confiance, place le serveur derrière un tunnel TLS ou un VPN.
- La chaîne rend une falsification **visible**, pas impossible : qui contrôle la base peut recalculer tous les blocs.
  Seul un joueur qui a gardé une ancienne empreinte s'en apercevra.
