import json
import time

import pytest
from blockbeast_client import Refused
from conftest import BOT_TOKEN


def refused(code, client, action, **content):
    with pytest.raises(Refused) as error:
        client.call(action, **content)
    assert error.value.code == code
    return str(error.value)


def test_a_new_player_can_play_at_once(player):
    alice = player()
    assert alice.profile["boosters"] == 3
    assert len(alice.team()) == 3
    assert len(alice.cards()) == 5


def test_login_needs_the_right_password(server, player):
    name = player().name
    other = server.connect()
    refused(401, other, "CONNEXION", pseudo=name, motDePasse="mauvais-mot")
    refused(401, other, "CONNEXION", pseudo="inconnu", motDePasse="mauvais-mot")


def test_password_is_never_stored_nor_logged(server):
    client = server.connect()
    client.register("Discrete", "un-secret-bien-a-moi")
    client.close()
    assert "un-secret" not in server.sql("SELECT password_hash FROM players")
    assert "un-secret" not in server.log.read_text(encoding="utf-8")


def test_names_ignore_case_and_are_unique(server, player):
    player("Lucas")
    other = server.connect()
    refused(409, other, "INSCRIPTION", pseudo="lucas", motDePasse="motdepasse")
    refused(400, other, "INSCRIPTION", pseudo="a'; DROP TABLE x", motDePasse="motdepasse")
    refused(400, other, "INSCRIPTION", pseudo="correct", motDePasse="court")


def test_one_session_per_account(server, player):
    alice = player()
    other = server.connect()
    refused(409, other, "CONNEXION", pseudo=alice.name, motDePasse="motdepasse")
    alice.close()
    for _ in range(50):
        try:
            other.login(alice.name)
            break
        except Refused:
            time.sleep(0.1)
    assert other.call("PROFIL")["pseudo"] == alice.name


def test_guessing_passwords_closes_the_connection(server, player):
    name = player().name
    other = server.connect()
    for _ in range(5):
        refused(401, other, "CONNEXION", pseudo=name, motDePasse="devinette")
    with pytest.raises(ConnectionError):
        other.call("CONNEXION", pseudo=name, motDePasse="motdepasse")


def test_bots_need_the_token(server):
    client = server.connect()
    refused(400, client, "INSCRIPTION", pseudo="BotPirate", motDePasse="motdepasse")
    refused(401, client, "CONNEXION", pseudo="BotPirate", jetonBot="faux")
    assert client.call("CONNEXION", pseudo="BotOfficiel", jetonBot=BOT_TOKEN)["bot"]


def test_everything_else_needs_a_login(server):
    client = server.connect()
    for action in ("PROFIL", "COLLECTION", "BOOSTER", "BLOCS", "MESSAGE"):
        refused(401, client, action)


def test_two_commands_in_one_packet_are_both_answered(server, player):
    """Le serveur d'origine perdait la seconde."""
    alice = player()
    alice.send_raw(b'{"id":901,"action":"PROFIL"}\n{"id":902,"action":"CLASSEMENT"}\n')
    answers = []
    while len(answers) < 2:
        message = alice.receive()
        if message["type"] == "REPONSE":
            answers.append(message["id"])
    assert answers == [901, 902]


def test_a_command_split_across_packets_is_understood(player):
    alice = player()
    for part in (b'{"id":7,"act', b'ion":"PRO', b'FIL"}\n'):
        alice.send_raw(part)
        time.sleep(0.05)
    message = alice.receive()
    while message["type"] != "REPONSE":
        message = alice.receive()
    assert message["code"] == 200


@pytest.mark.parametrize("line", [
    b"bonjour", b"[]", b"null", b'{"action":3}', b'{"action":"INCONNUE"}', b'{"action":"DECK","contenu":7}',
    b'{"action":"DECK","contenu":{"cartes":[1.5]}}', b'{"action":"DECK","contenu":{"cartes":[1,2,3,4,5,6]}}',
    b'{"action":"ACCEPTER","contenu":{"demande":"1"}}', b"\xff\xfe{}", b"[" * 5000,
    b'{"action":"MESSAGE","contenu":{"texte":"\\u001b[2J"}}',
], ids=range(12))
def test_garbage_gets_an_error_and_the_server_survives(player, line):
    alice = player()
    alice.send_raw(line + b"\n")
    message = alice.receive()
    while message["type"] != "REPONSE":
        message = alice.receive()
    assert message["code"] in (400, 404)
    assert alice.call("PROFIL")


def test_an_endless_line_is_cut(server):
    client = server.connect()
    with pytest.raises((ConnectionError, OSError)):
        client.send_raw(b"x" * 300_000)
        client.receive()


def test_chat_reaches_everyone_and_whispers_only_one(player):
    alice, bob, carol = player(), player(), player()
    alice.call("MESSAGE", texte="Salut « l'été » 🐉 | ;")
    for listener in (alice, bob, carol):
        assert listener.wait("MESSAGE") == {"de": alice.name, "texte": "Salut « l'été » 🐉 | ;", "prive": False}
    alice.call("MESSAGE", texte="secret", destinataire=bob.name)
    assert bob.wait("MESSAGE")["prive"]
    carol.call("PROFIL")
    assert not [n for n in carol.notifications if n["action"] == "MESSAGE"]
    refused(400, alice, "MESSAGE", texte="x" * 281)


def test_presence_is_announced(player):
    alice, bob = player(), player()
    assert alice.wait("JOUEUR_CONNECTE", lambda c: c["pseudo"] == bob.name)
    assert {p["pseudo"] for p in alice.call("JOUEURS")["joueurs"]} >= {alice.name, bob.name}
    bob.close()
    assert alice.wait("JOUEUR_DECONNECTE", lambda c: c["pseudo"] == bob.name)


def test_the_catalogue_is_the_shared_card_file(player):
    from conftest import ROOT
    source = {c["id"]: c for c in json.loads((ROOT / "data" / "cards.json").read_text(encoding="utf-8"))}
    served = player().call("CATALOGUE")["cartes"]
    assert len(served) == len(source) == 52
    for card in served:
        expected = source[card["modele"]]
        assert all(card[key] == expected[key] for key in ("nom", "atk", "def", "pv", "vitesse", "rarete", "famille"))
