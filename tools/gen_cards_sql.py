"""Génère db/02_base_cards.sql depuis data/cards.json, source unique des cartes.

    python tools/gen_cards_sql.py           écrit le fichier
    python tools/gen_cards_sql.py --check   échoue s'il n'est plus à jour (CI)
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "data" / "cards.json"
TARGET = ROOT / "db" / "02_base_cards.sql"


def quote(value: object) -> str:
    return str(value) if isinstance(value, int) else "'" + str(value).replace("'", "''") + "'"


def render() -> str:
    cards = json.loads(SOURCE.read_text(encoding="utf-8"))
    columns = ("id", "nom", "atk", "def", "pv", "vitesse", "rarete", "famille", "description")
    rows = ",\n".join("  (" + ", ".join(quote(card[c]) for c in columns) + ")" for card in cards)
    return (
        "-- Fichier généré par tools/gen_cards_sql.py : modifier data/cards.json, pas ici.\n"
        "INSERT INTO base_cards\n"
        "  (base_card_id, name, atk, def, hp_max, speed, rarity, family, description)\n"
        f"VALUES\n{rows};\n"
    )


if __name__ == "__main__":
    sql = render()
    if "--check" in sys.argv:
        if TARGET.read_text(encoding="utf-8") != sql:
            sys.exit("db/02_base_cards.sql n'est pas à jour : lancer tools/gen_cards_sql.py")
    else:
        TARGET.write_text(sql, encoding="utf-8", newline="\n")
