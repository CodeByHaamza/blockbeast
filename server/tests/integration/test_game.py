import threading

import pytest
from blockbeast_client import fight
from test_accounts import refused


def booster(client):
    return client.call("BOOSTER")["cartes"]


def test_boosters_run_out_and_never_end_with_a_common(player):
    alice = player()
    for _ in range(3):
        cards = booster(alice)
        assert len(cards) == 3 and cards[-1]["rarete"] != "commun"
    refused(409, alice, "BOOSTER")
    assert len(alice.cards()) == 5 + 9


def test_boosters_come_back_with_time(server, player):
    alice = player()
    rewind = "UPDATE players SET recharged_at = recharged_at - interval '{}' WHERE username = '" + alice.name + "'"
    server.sql(rewind.format("150 minutes"))
    profile = alice.call("PROFIL")
    assert profile["boosters"] == 5
    assert 0 < profile["prochainBooster"] <= 1800
    server.sql(rewind.format("3 days"))
    assert alice.call("PROFIL")["boosters"] == 10


def test_two_boosters_at_once_cannot_spend_the_same_one(server, player):
    alice, bob = player(), player()
    server.sql("UPDATE players SET boosters = 1")
    results = []

    def opening(client):
        for _ in range(3):
            try:
                results.append((client.name, len(booster(client))))
            except Exception:
                pass

    threads = [threading.Thread(target=opening, args=(c,)) for c in (alice, bob)]
    [t.start() for t in threads]
    [t.join() for t in threads]
    assert sorted(results) == sorted([(alice.name, 3), (bob.name, 3)])


def test_the_deck_only_takes_your_own_cards(player):
    alice, bob = player(), player()
    mine, theirs = [c["id"] for c in alice.cards()], [c["id"] for c in bob.cards()]
    before = alice.team()
    refused(409, alice, "DECK", cartes=[theirs[0]])
    refused(409, alice, "DECK", cartes=[mine[0], mine[0]])
    assert alice.team() == before, "un refus ne change rien"
    alice.call("DECK", cartes=mine[:3])
    assert sum(c["dansDeck"] for c in alice.cards()) == 3
    assert sum(c["dansDeck"] for c in bob.cards()) == 5, "l'original vidait le deck des autres"


def test_five_spare_cards_make_a_booster(player):
    alice, bob = player(), player()
    for _ in range(2):
        booster(alice)
    spare = [c["id"] for c in alice.cards() if not c["dansDeck"]]
    deck = [c["id"] for c in alice.cards() if c["dansDeck"]]
    refused(400, alice, "RECYCLER", cartes=spare[:4])
    refused(409, alice, "RECYCLER", cartes=spare[:4] + [spare[0]])
    refused(409, alice, "RECYCLER", cartes=spare[:4] + [deck[0]])
    refused(409, bob, "RECYCLER", cartes=spare[:5])
    assert len(alice.cards()) == 11, "un refus ne détruit rien"
    assert alice.call("RECYCLER", cartes=spare[:5])["boosters"] == 2
    assert {c["id"] for c in alice.cards()} == {*deck, spare[5]}
    refused(409, alice, "RECYCLER", cartes=spare[:5])


FAIR = {"nom": "Loup d'été", "atk": 45, "def": 30, "pv": 90, "vitesse": 60, "famille": "crocs"}


def test_forging_uses_a_booster_and_every_field(player):
    alice = player()
    card = alice.call("CREER_CARTE", **FAIR)["cartes"][0]
    # Le champ « pv » du protocole était ignoré : la carte naissait avec 100.
    assert {key: card[key] for key in FAIR} == FAIR
    assert card["rarete"] == "forgee"
    assert alice.call("PROFIL")["boosters"] == 2


@pytest.mark.parametrize("change", [
    {"atk": 999999}, {"pv": 999999}, {"def": -3}, {"vitesse": 0}, {"famille": "dragon"}, {"nom": ""},
    {"nom": "x" * 25}, {"atk": 79, "def": 60, "pv": 200}, {"atk": "45"},
])
def test_the_forge_refuses_impossible_cards(player, change):
    alice = player()
    refused(400, alice, "CREER_CARTE", **(FAIR | change))
    assert alice.call("PROFIL")["boosters"] == 3


def test_a_battle_is_shown_to_both_and_recorded(server, player):
    alice, bob = player(), player()
    request = alice.call("COMBAT", adversaire=bob.name, cartes=alice.team())["demande"]
    proposal = bob.wait("COMBAT_PROPOSE")
    assert proposal["de"] == alice.name and "cartes" not in proposal
    bob.call("ACCEPTER", demande=request, cartes=bob.team())
    seen_by_alice, seen_by_bob = alice.wait("COMBAT_RESULTAT"), bob.wait("COMBAT_RESULTAT")
    assert seen_by_alice == seen_by_bob
    assert seen_by_bob["gagnant"] in (alice.name, bob.name)

    # Rejouer les coups doit mener au même vainqueur.
    hp = {card["id"]: card["pv"] for team in seen_by_bob["equipes"] for card in team}
    for strike in seen_by_bob["coups"]:
        hp[strike["cible"]] = max(0, hp[strike["cible"]] - strike["degats"])
        assert hp[strike["cible"]] == strike["pvRestants"]
    loser = seen_by_bob["equipes"][1 - seen_by_bob["campGagnant"]]
    assert all(hp[card["id"]] == 0 for card in loser)

    winner = alice if seen_by_bob["gagnant"] == alice.name else bob
    assert winner.call("PROFIL")["victoires"] == 1 and winner.call("PROFIL")["boosters"] == 4
    assert alice.call("HISTORIQUE")["combats"][0]["adversaire"] == bob.name
    assert winner.name in [p["pseudo"] for p in alice.call("CLASSEMENT")["joueurs"]]
    assert server.sql("SELECT count(*) FROM action_combat") != "0", "la table restait vide dans l'original"


def test_a_team_must_come_from_the_deck(player):
    alice, bob = player(), player()
    team = alice.team()
    refused(400, alice, "COMBAT", adversaire=bob.name, cartes=team[:2])
    refused(409, alice, "COMBAT", adversaire=bob.name, cartes=[team[0]] * 3)
    refused(409, alice, "COMBAT", adversaire=bob.name, cartes=bob.team())
    refused(400, alice, "COMBAT", adversaire=alice.name, cartes=team)
    refused(404, alice, "COMBAT", adversaire="personne", cartes=team)


def propose_trade(sender, receiver):
    offered, wanted = sender.cards()[0], receiver.cards()[0]
    request = sender.call("ECHANGE", receveur=receiver.name, carteOfferte=offered["id"], carteDemandee=wanted["id"])
    return request["demande"], offered, wanted


def test_a_trade_swaps_the_cards(player):
    alice, bob = player(), player()
    request, offered, wanted = propose_trade(alice, bob)
    seen = bob.wait("ECHANGE_PROPOSE")
    assert seen["cartes"]["offerte"]["nom"] == offered["nom"]
    bob.call("ACCEPTER", demande=request)
    assert wanted["id"] in [c["id"] for c in alice.cards()]
    assert offered["id"] in [c["id"] for c in bob.cards()]
    assert not next(c for c in alice.cards() if c["id"] == wanted["id"])["dansDeck"]


def test_only_the_receiver_can_accept(player):
    """Dans l'original, l'auteur acceptait à la place de sa victime."""
    alice, bob, carol = player(), player(), player()
    request, offered, _ = propose_trade(alice, bob)
    refused(404, alice, "ACCEPTER", demande=request)
    refused(404, carol, "ACCEPTER", demande=request)
    refused(404, carol, "ANNULER", demande=request)
    assert offered["id"] in [c["id"] for c in alice.cards()]
    bob.call("REFUSER", demande=request)
    assert alice.wait("DEMANDE_REFUSEE")["demande"] == request
    refused(404, bob, "ACCEPTER", demande=request)


def test_a_card_promised_twice_is_given_once(player):
    alice, bob, carol = player(), player(), player()
    offered = alice.cards()[0]["id"]
    requests = [
        alice.call("ECHANGE", receveur=c.name, carteOfferte=offered, carteDemandee=c.cards()[0]["id"])["demande"]
        for c in (bob, carol)]
    bob.call("ACCEPTER", demande=requests[0])
    refused(409, carol, "ACCEPTER", demande=requests[1])
    assert alice.wait("DEMANDE_ANNULEE")["vers"] == carol.name


def test_requests_are_limited_cancelled_and_dropped(player):
    alice, bob = player(), player()
    requests = [propose_trade(alice, bob)[0] for _ in range(3)]
    offered, wanted = alice.cards()[0]["id"], bob.cards()[0]["id"]
    refused(409, alice, "ECHANGE", receveur=bob.name, carteOfferte=offered, carteDemandee=wanted)
    alice.call("ANNULER", demande=requests[0])
    assert bob.wait("DEMANDE_ANNULEE")["demande"] == requests[0]
    alice.close()
    left = {bob.wait("DEMANDE_ANNULEE")["demande"] for _ in range(2)}
    assert left == set(requests[1:])


def test_unanswered_requests_expire(make_server):
    server = make_server(BB_REQUEST_TIMEOUT="1")
    alice, bob = server.connect(), server.connect()
    alice.register("Alice"), bob.register("Bob_le_vrai")
    request = alice.call("COMBAT", adversaire="bob_LE_vrai", cartes=alice.team())["demande"]
    assert alice.wait("DEMANDE_EXPIREE")["demande"] == request
    refused(404, bob, "ACCEPTER", demande=request, cartes=bob.team())
    alice.close(), bob.close()


def test_fights_in_a_row(player):
    alice, bob = player(), player()
    for _ in range(5):
        fight(alice, bob, bob.name)
    profile = alice.call("PROFIL")
    assert profile["victoires"] + profile["defaites"] == 5
