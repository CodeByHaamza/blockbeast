#!/usr/bin/env python3
"""Peuple un serveur neuf : quatre joueurs qui ouvrent, forgent, échangent et se battent.

    python3 tools/demo.py [hôte] [port]

Leurs mots de passe sont tirés au hasard et oubliés : personne ne peut s'y connecter.
"""

import itertools
import secrets
import sys

from blockbeast_client import Refused, connect, fight

FORGES = {
    "Mireille": {"nom": "Lampe-tempête", "atk": 45, "def": 30, "pv": 90, "vitesse": 60, "famille": "ecailles"},
    "Anatole": {"nom": "Vieux Granit", "atk": 40, "def": 45, "pv": 100, "vitesse": 20, "famille": "cornes"},
    "Oscar": {"nom": "Courant d'air", "atk": 60, "def": 15, "pv": 80, "vitesse": 100, "famille": "ailes"},
    "Zelie": {"nom": "Grogne-Nuit", "atk": 55, "def": 25, "pv": 90, "vitesse": 60, "famille": "crocs"},
}


def main(host="127.0.0.1", port="8080"):
    players = {name: connect(int(port), host) for name in FORGES}
    try:
        for name, client in players.items():
            client.register(name, secrets.token_urlsafe(24))
    except Refused as refusal:
        sys.exit(f"Ce serveur contient déjà la démonstration ({refusal}).")

    for name, client in players.items():
        client.call("BOOSTER")
        client.call("BOOSTER")
        client.call("CREER_CARTE", **FORGES[name])

    for (first, a), (second, b) in itertools.combinations(players.items(), 2):
        print(f"{first} contre {second} : {fight(a, b, second)['gagnant']} gagne")

    spare = {name: next(c["id"] for c in client.cards() if not c["dansDeck"]) for name, client in players.items()}
    request = players["Mireille"].call("ECHANGE", receveur="Anatole", carteOfferte=spare["Mireille"],
                                       carteDemandee=spare["Anatole"])["demande"]
    players["Anatole"].call("ACCEPTER", demande=request)
    chain = players["Mireille"].call("VERIFIER")
    print(f"{chain['blocs']} blocs, {chain['message']}")


if __name__ == "__main__":
    main(*sys.argv[1:])
