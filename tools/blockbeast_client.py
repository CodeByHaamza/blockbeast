"""Client BlockBeast minimal, partagé par les tests et les données de démonstration."""

import json
import socket
import time


class Refused(Exception):
    """Le serveur a répondu autre chose que 200."""

    def __init__(self, code, message):
        super().__init__(f"{code} {message}")
        self.code = code


class Client:
    def __init__(self, port, host="127.0.0.1", timeout=15):
        self.socket = socket.create_connection((host, port), timeout)
        self.lines = self.socket.makefile("r", encoding="utf-8")
        self.notifications = []
        self.last_id = 0

    def close(self):
        self.lines.close()
        self.socket.close()

    def send_raw(self, data):
        self.socket.sendall(data)

    def receive(self):
        line = self.lines.readline()
        if not line:
            raise ConnectionError("connexion fermée par le serveur")
        return json.loads(line)

    def call(self, action, **content):
        """Envoie une requête et rend le contenu de sa réponse."""
        self.last_id += 1
        request = {"type": "REQUETE", "id": self.last_id, "action": action, "contenu": content}
        self.send_raw(json.dumps(request).encode() + b"\n")
        while True:
            message = self.receive()
            if message["type"] == "NOTIFICATION":
                self.notifications.append(message)
            elif message.get("id") == self.last_id:
                if message["code"] != 200:
                    raise Refused(message["code"], message["contenu"]["message"])
                return message["contenu"]

    def wait(self, action, match=lambda content: True):
        """Rend le contenu de la prochaine notification `action`, déjà reçue ou à venir."""
        while True:
            for i, message in enumerate(self.notifications):
                if message["action"] == action and match(message["contenu"]):
                    return self.notifications.pop(i)["contenu"]
            message = self.receive()
            if message["type"] == "NOTIFICATION":
                self.notifications.append(message)

    # Raccourcis de jeu

    def register(self, username, password="motdepasse"):
        return self.call("INSCRIPTION", pseudo=username, motDePasse=password)

    def login(self, username, password="motdepasse"):
        return self.call("CONNEXION", pseudo=username, motDePasse=password)

    def cards(self, username=""):
        return self.call("COLLECTION", joueur=username)["cartes"]

    def team(self):
        return [card["id"] for card in self.cards() if card["dansDeck"]][:3]


def connect(port, host="127.0.0.1", attempts=100):
    """Attend que le serveur écoute, puis s'y connecte."""
    for _ in range(attempts):
        try:
            return Client(port, host)
        except OSError:
            time.sleep(0.1)
    raise TimeoutError(f"aucun serveur sur le port {port}")


def fight(challenger, opponent, opponent_name):
    """Joue un combat et rend son résultat. Un bot accepte tout seul : `opponent` vaut alors None."""
    request = challenger.call("COMBAT", adversaire=opponent_name, cartes=challenger.team())["demande"]
    if opponent:
        opponent.call("ACCEPTER", demande=request, cartes=opponent.team())
        opponent.wait("COMBAT_RESULTAT")
    return challenger.wait("COMBAT_RESULTAT")
