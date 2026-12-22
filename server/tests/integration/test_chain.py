import hashlib
import json
import os
import subprocess
import threading
import time

from blockbeast_client import fight
from conftest import BOT_TOKEN, BUILD
from test_accounts import refused


def whole_chain(client):
    blocks = client.call("BLOCS", limite=50)["blocs"]
    while blocks[-1]["id"] > 0:
        blocks += client.call("BLOCS", limite=50, avant=blocks[-1]["id"])["blocs"]
    return blocks[::-1]


def test_concurrent_actions_make_one_single_chain(player):
    """L'original accrochait 511 de ses 661 blocs à la genèse."""
    players = [player() for _ in range(8)]
    errors = []

    def play(client):
        try:
            for _ in range(3):
                client.call("BOOSTER")
        except Exception as error:
            errors.append(error)

    threads = [threading.Thread(target=play, args=(c,)) for c in players]
    [t.start() for t in threads]
    [t.join() for t in threads]
    assert not errors

    chain = whole_chain(players[0])
    assert [b["id"] for b in chain] == list(range(len(chain)))
    assert len(chain) == 1 + 8 + 24
    for previous, block in zip([{"hash": "0" * 64}] + chain, chain):
        assert block["precedent"] == previous["hash"]
        # Le hash se recalcule sans le serveur, avec la formule documentée.
        text = "|".join(str(block[k]) for k in ("id", "horodatage", "precedent", "idAuteur", "contenu", "nonce"))
        assert hashlib.sha256(text.encode()).hexdigest() == block["hash"]
        assert block["hash"].startswith("000")
        json.loads(block["contenu"])
    verdict = players[0].call("VERIFIER")
    assert verdict["valide"] and verdict["blocs"] == len(chain)


def test_tampering_with_the_database_is_seen(server, player):
    alice = player()
    alice.call("BOOSTER")
    target = alice.call("BLOCS", limite=2)["blocs"][1]["id"]
    original = server.sql(f"SELECT payload FROM blocks WHERE block_id = {target}")
    server.sql(f"UPDATE blocks SET payload = replace(payload, 'joueur', 'tricheur') WHERE block_id = {target}")
    verdict = alice.call("VERIFIER")
    assert not verdict["valide"] and verdict["blocFautif"] == target
    server.sql(f"UPDATE blocks SET payload = $${original}$$ WHERE block_id = {target}")
    assert alice.call("VERIFIER")["valide"]


def test_a_failed_action_leaves_no_trace(server, player):
    """Si la base refuse, ni la carte, ni le bloc, ni le débit ne restent."""
    alice = player()
    state = "SELECT (SELECT count(*) FROM blocks), (SELECT count(*) FROM cards), (SELECT sum(boosters) FROM players)"
    before = server.sql(state)
    server.sql("ALTER TABLE action_create_card RENAME TO absente")
    refused(500, alice, "BOOSTER")
    server.sql("ALTER TABLE absente RENAME TO action_create_card")
    assert server.sql(state) == before
    alice.call("BOOSTER")
    assert alice.call("VERIFIER")["valide"]


def test_everything_survives_a_restart(make_server):
    server = make_server()
    alice = server.connect()
    alice.register("Alice")
    alice.call("BOOSTER")
    cards = alice.cards()
    started = time.time()
    assert server.stop() == 0
    assert time.time() - started < 5, "un joueur connecté ne doit pas bloquer l'arrêt"
    server.start()
    alice = server.connect()
    alice.login("alice")
    assert alice.cards() == cards
    alice.call("BOOSTER")
    assert alice.call("VERIFIER")["valide"]
    alice.close()


def test_a_lost_database_connection_is_repaired(server, player):
    alice = player()
    server.sql(f"SELECT pg_terminate_backend(pid) FROM pg_stat_activity"
               f" WHERE datname = '{server.database}' AND pid <> pg_backend_pid()")
    refused(500, alice, "PROFIL")
    assert alice.call("PROFIL")["pseudo"] == alice.name


def test_an_idle_server_sleeps(server):
    """Sans terminal, l'original tournait à 92 % d'un cœur et écrivait 376 Mo de journal."""
    ticks = os.sysconf("SC_CLK_TCK")

    def cpu():
        with open(f"/proc/{server.process.pid}/stat", encoding="utf-8") as stat:
            return sum(map(int, stat.read().rsplit(")", 1)[1].split()[11:13])) / ticks

    before = cpu()
    time.sleep(2)
    assert cpu() - before < 0.1
    assert server.log.stat().st_size < 100_000


def test_bots_play_by_the_rules(server, player):
    environment = os.environ | {"BB_BOT_TOKEN": BOT_TOKEN}
    bots = [subprocess.Popen([BUILD / "blockbeast-bot", name, "127.0.0.1", str(server.port)],
                             env=environment | {"BB_BOT_NIVEAU": level},
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            for name, level in (("BotHugo", "expert"), ("BotLea", "debutant"))]
    try:
        alice = player()
        deadline = time.time() + 15
        while time.time() < deadline:
            online = [p["pseudo"] for p in alice.call("JOUEURS")["joueurs"] if p["bot"]]
            if len(online) == 2 and all(len(alice.cards(b)) == 14 for b in online):
                break
            time.sleep(0.2)
        assert set(online) == {"BotHugo", "BotLea"}
        # Les bots partageaient les mêmes cartes, faute d'identifiants uniques.
        hugo, lea = ({c["id"] for c in alice.cards(b)} for b in ("BotHugo", "BotLea"))
        assert not hugo & lea

        # Une grande collection dépasse 8 Ko par réponse : le bot doit tenir le coup.
        server.sql("INSERT INTO cards (owner_player_id, base_card_id)"
                   " SELECT player_id, base_card_id FROM players, base_cards WHERE is_bot")
        for bot in ("BotHugo", "BotLea"):
            alice.call("COMBAT", adversaire=bot, cartes=alice.team())
            assert alice.wait("COMBAT_RESULTAT")["defenseur"] == bot
        time.sleep(0.5)
        assert "BotHugo" in [p["pseudo"] for p in alice.call("JOUEURS")["joueurs"]]
        assert max(c["atk"] for c in fight(alice, None, "BotHugo")["equipes"][1]) == 98, "l'expert joue ses meilleures cartes"
        assert {c["rarete"] for c in fight(alice, None, "BotLea")["equipes"][1]} == {"commun"}, "le débutant ménage"

        def value(card):
            return card["atk"] + card["def"] + card["pv"] // 2 + card["vitesse"] // 4
        mine, theirs = sorted(alice.cards(), key=value), sorted(alice.cards("BotHugo"), key=value)
        alice.call("ECHANGE", receveur="BotHugo", carteOfferte=mine[0]["id"], carteDemandee=theirs[-1]["id"])
        assert alice.wait("DEMANDE_REFUSEE")["vers"] == "BotHugo"
        alice.call("ECHANGE", receveur="BotHugo", carteOfferte=mine[-1]["id"], carteDemandee=theirs[0]["id"])
        assert alice.wait("ECHANGE_CONCLU")["vers"] == "BotHugo"
    finally:
        for bot in bots:
            bot.kill()
            bot.wait()


def test_a_full_server_refuses_politely(make_server):
    server = make_server(BB_MAX_CLIENTS="2")
    time.sleep(0.2)
    first, second, third = (server.connect() for _ in range(3))
    first.register("Premier"), second.register("Second")
    try:
        third.register("Troisieme")
        raise AssertionError("la troisième connexion devait être refusée")
    except (ConnectionError, OSError):
        pass
    fight(first, second, "second")
    [c.close() for c in (first, second, third)]
