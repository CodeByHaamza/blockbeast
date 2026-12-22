"""Le jeu en terminal, piloté touche par touche dans un pseudo-terminal."""

import fcntl
import os
import pty
import select
import struct
import subprocess
import termios
import time

import pyte
import pytest
from conftest import BUILD
from blockbeast_client import Refused

UP, DOWN, RIGHT, LEFT = "\x1b[A", "\x1b[B", "\x1b[C", "\x1b[D"
ENTER, ESCAPE = "\r", "\x1b"
ROWS, COLUMNS = 34, 100


class Terminal:
    def __init__(self, port):
        self.screen = pyte.Screen(COLUMNS, ROWS)
        self.stream = pyte.ByteStream(self.screen)
        self.fd, child = pty.openpty()
        fcntl.ioctl(child, termios.TIOCSWINSZ, struct.pack("HHHH", ROWS, COLUMNS, 0, 0))
        self.before = termios.tcgetattr(child)
        self.child = child
        self.process = subprocess.Popen([BUILD / "blockbeast", "127.0.0.1", str(port)], stdin=child, stdout=child, stderr=child)

    def pump(self, seconds):
        """Affiche ce que le jeu écrit pendant la durée donnée."""
        deadline = time.time() + seconds
        while (left := deadline - time.time()) > 0:
            if select.select([self.fd], [], [], left)[0]:
                try:
                    self.stream.feed(os.read(self.fd, 65536))
                except OSError:  # le jeu a rendu le terminal
                    return

    def text(self):
        return "\n".join(self.screen.display)

    def expect(self, text, seconds=20):
        deadline = time.time() + seconds
        while text not in self.text():
            assert time.time() < deadline, f"« {text} » jamais affiché :\n{self.text()}"
            self.pump(0.05)

    def press(self, *keys):
        for key in keys:
            os.write(self.fd, key.encode())
            self.pump(0.08)

    def open(self, title):
        """Descend le menu jusqu'à la ligne voulue, et l'ouvre."""
        self.expect("Entrée ouvrir")
        for _ in range(12):
            if any(line.startswith(" ▶ " + title) for line in self.screen.display):
                self.press(ENTER)
                return
            self.press(DOWN)
        raise AssertionError(f"{title} absent du menu :\n{self.text()}")

    def register(self, name):
        self.expect("Se connecter")
        self.press(DOWN, ENTER)
        self.expect("Pseudo")
        self.press(name, ENTER)
        self.expect("Mot de passe")
        self.press("motdepasse", ENTER)
        self.expect("Menu")


@pytest.fixture
def terminal(server):
    terminal = Terminal(server.port)
    yield terminal
    if terminal.process.poll() is None:
        terminal.process.kill()
    terminal.process.wait()
    os.close(terminal.fd)
    os.close(terminal.child)


def test_the_password_is_never_shown(terminal):
    terminal.expect("Se connecter")
    terminal.press(DOWN, ENTER)
    terminal.press("Discret", ENTER, "motdepasse")
    terminal.expect("**********")
    assert "motdepasse" not in terminal.text()


def test_arrows_drive_the_menu_and_a_booster_opens(terminal):
    terminal.register("Zoe")
    terminal.expect("3 boosters")
    terminal.open("Ouvrir un booster")
    terminal.expect("Ouverture d'un booster")
    for number in range(1, 4):
        terminal.expect(f"Carte {number} sur 3")
        terminal.expect("Une touche pour continuer")
        terminal.press(" ")
    terminal.expect("2 boosters")
    terminal.open("Ma collection")
    terminal.expect("Ma collection   ")
    assert sum("●" in line for line in terminal.screen.display) == 8


def test_the_deck_is_edited_with_space(terminal):
    terminal.register("Deckeur")
    terminal.open("Mon deck")
    terminal.expect("Espace cocher")
    terminal.press(" ", DOWN, " ", ENTER)
    terminal.expect("Deck enregistré")
    terminal.open("Mon deck")
    terminal.expect("Espace cocher")
    assert sum("★" in line for line in terminal.screen.display) == 3


def test_a_challenge_is_answered_and_shown(terminal, player):
    alice = player()
    terminal.register("Terminus")
    alice.call("COMBAT", adversaire="Terminus", cartes=alice.team())
    terminal.expect("attend ta réponse")
    terminal.press("\t")
    terminal.expect("te défie")
    terminal.press(ENTER)
    terminal.expect("Ton équipe")
    terminal.press(ENTER)
    result = alice.wait("COMBAT_RESULTAT")
    terminal.expect("Le combat commence")
    terminal.press(" ")
    terminal.expect("Victoire" if result["gagnant"] == "Terminus" else "Défaite")
    terminal.press(" ")
    terminal.expect("Entrée ouvrir")


def test_forging_and_reading_the_chain(terminal):
    terminal.register("Forgeron")
    terminal.open("Forger une créature")
    terminal.expect("Budget 135 / 140")
    terminal.press("Écureuil", DOWN, RIGHT, DOWN, RIGHT, RIGHT)
    terminal.expect("Budget 137 / 140")
    terminal.press(ENTER)
    terminal.expect("Carte 1 sur 1")
    terminal.expect("Une touche pour continuer")
    assert "Écureuil" in terminal.text()
    terminal.press(" ")
    terminal.open("La chaîne")
    terminal.expect("recalculée ici : identique")
    terminal.press(ENTER)
    terminal.expect("chaîne intacte")


def test_another_player_cannot_drive_the_terminal(terminal, player):
    """Un pseudo ou un message ne peut contenir aucune séquence d'échappement."""
    alice = player()
    terminal.register("Prudente")
    terminal.open("Discussion")
    alice.call("MESSAGE", texte="bonjour à toi")
    terminal.expect("bonjour à toi")
    for text in ("\x1b[2Jpiégé", "\u009b2Jpiégé"):
        with pytest.raises(Refused):
            alice.call("MESSAGE", texte=text)
    terminal.press("salut", ENTER)
    assert alice.wait("MESSAGE", lambda m: m["de"] == "Prudente")["texte"] == "salut"


def test_quitting_restores_the_terminal(terminal):
    terminal.expect("Se connecter")
    terminal.press(ESCAPE)
    assert terminal.process.wait(5) == 0
    assert termios.tcgetattr(terminal.child) == terminal.before


def test_the_game_leaves_when_the_server_stops(make_server):
    server = make_server()
    terminal = Terminal(server.port)
    terminal.register("Orpheline")
    server.stop()
    server.start()
    terminal.pump(0.5)
    assert terminal.process.wait(5) == 0
