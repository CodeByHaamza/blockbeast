"""Réduit les dessins des cartes en portraits de 40 × 30 pixels pour le jeu en terminal.

    python tools/gen_card_ansi.py        écrit server/src/portraits.c

À relancer après tools/gen_card_art.py. Demande cairosvg et Pillow. Chaque portrait est une
palette de 16 couleurs et un chiffre hexadécimal par pixel.
"""

import io
import pathlib

import cairosvg
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[1]
WIDTH, HEIGHT, COLORS = 40, 30, 16
SCALE = 10  # pixels calculés par pixel gardé
ZOOM = 1.28  # on resserre sur le visage, pour que les yeux restent lisibles


def portrait(path):
    width, height = round(WIDTH * SCALE * ZOOM), round(HEIGHT * SCALE * ZOOM)
    image = Image.open(io.BytesIO(cairosvg.svg2png(url=str(path), output_width=width, output_height=height))).convert("RGB")
    left, top = (width - WIDTH * SCALE) // 2, round((height - HEIGHT * SCALE) * .4)
    image = image.crop((left, top, left + WIDTH * SCALE, top + HEIGHT * SCALE))
    # Peu de points moyennés par case : les traits restent nets.
    image = image.resize((WIDTH * 2, HEIGHT * 2), Image.Resampling.NEAREST).resize((WIDTH, HEIGHT), Image.Resampling.BOX)
    image = image.quantize(COLORS, method=Image.Quantize.MAXCOVERAGE, kmeans=4, dither=Image.Dither.NONE)
    palette = (image.getpalette() + [0] * COLORS * 3)[:COLORS * 3]
    colors = ", ".join(f"0x{palette[i]:02x}{palette[i + 1]:02x}{palette[i + 2]:02x}" for i in range(0, COLORS * 3, 3))
    pixels = bytes(image.getdata())
    rows = "\n".join('     "' + "".join(f"{p:x}" for p in pixels[y * WIDTH:(y + 1) * WIDTH]) + '"' for y in range(HEIGHT))
    return f'    {{"{path.stem}", {{{colors}}},\n{rows}}},\n'


def main():
    drawings = sorted((ROOT / "assets" / "cards").glob("*.svg"))
    text = ("/* Écrit par tools/gen_card_ansi.py : ne pas modifier à la main. */\n#include \"portraits.h\"\n\n"
            "const Portrait PORTRAITS[] = {\n" + "".join(map(portrait, drawings)) + "};\n\n"
            "const int PORTRAIT_COUNT = sizeof PORTRAITS / sizeof *PORTRAITS;\n")
    (ROOT / "server" / "src" / "portraits.c").write_text(text, encoding="utf-8", newline="\n")
    print(f"{len(drawings)} portraits")


if __name__ == "__main__":
    main()
