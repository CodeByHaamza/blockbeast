#!/usr/bin/env python3
"""Compose la bannière animée du README à partir des cartes et des polices du client.

    pip install fonttools && python3 tools/gen_banner.py        écrit assets/banner.svg

Une image SVG ne peut charger ni police ni fichier : textes et dessins y sont recopiés en tracés.
"""

import json
import pathlib
import re

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.ttLib import TTFont

ROOT = pathlib.Path(__file__).resolve().parents[1]
FONTS = ROOT / "client/src/main/resources/fr/blockbeast/fonts"
WIDTH, HEIGHT = 1200, 460
GOLD, INK = "#ffc93c", "#1b1233"
LOOP = 12  # secondes
FAMILY_COLORS = {"crocs": "#ff6b3d", "cornes": "#4cc26b", "ecailles": "#2fb4d6", "ailes": "#8f7bf0"}
RARITY_COLORS = {"epique": "#a55cf5", "legendaire": "#ffa62b", "mythique": "#ff4d6d"}
HAND = ["C040", "C048", "C052", "C050", "C045"]
BLOCKS = 9
BROKEN_FROM = 4


def text(font, content, size, x, y, fill, anchor="start"):
    """Un texte en tracé, dont `x, y` est le point d'ancrage sur la ligne de base."""
    glyphs, cmap, scale = font.getGlyphSet(), font.getBestCmap(), size / font["head"].unitsPerEm
    pieces, advance = [], 0
    for char in content:
        name = cmap[ord(char)]
        pen = SVGPathPen(glyphs, ntos=lambda v: f"{v:.0f}")
        glyphs[name].draw(pen)
        if pen.getCommands():
            pieces.append(f'<path transform="translate({advance} 0)" d="{pen.getCommands()}"/>')
        advance += glyphs[name].width
    x -= {"start": 0, "middle": advance * scale / 2, "end": advance * scale}[anchor]
    return f'<g fill="{fill}" transform="translate({x:.1f} {y}) scale({scale:.4f} {-scale:.4f})">{"".join(pieces)}</g>'


def drawing(card_id):
    """Le dessin d'une carte, avec des identifiants propres à cette carte."""
    svg = (ROOT / f"assets/cards/{card_id}.svg").read_text(encoding="utf-8")
    body = re.search(r"<svg[^>]*>(.*)</svg>", svg, re.S).group(1)
    return re.sub(r'(id="|url\(#|href="#)', rf"\g<1>{card_id}-", body)


def card(index, data, title, body):
    color = RARITY_COLORS[data["rarete"]]
    angle, x = (index - 2) * 6, 610 + index * 96
    y = 62 + abs(index - 2) ** 2 * 9
    stats = "".join(
        text(body, f"{label} {data[key]}", 15, 16 + 84 * (i % 2), 196 + 24 * (i // 2), "#f5f0ff")
        for i, (label, key) in enumerate((("ATQ", "atk"), ("DEF", "def"), ("PV", "pv"), ("VIT", "vitesse"))))
    face = f"""<rect width="170" height="236" rx="13" fill="{INK}" stroke="{color}" stroke-width="5"/>
<circle cx="150" cy="21" r="8" fill="{FAMILY_COLORS[data['famille']]}"/>
{text(title, data['nom'], 16, 13, 27, "#ffffff")}
<svg x="11" y="40" width="148" height="111" viewBox="50 0 300 225" preserveAspectRatio="xMidYMid slice">{drawing(data['id'])}</svg>
{text(body, data['rarete'].replace("epique", "épique").replace("legendaire", "légendaire").upper(), 11, 85, 170, color, "middle")}
{stats}"""
    back = f"""<rect width="170" height="236" rx="13" fill="#3b2370" stroke="{GOLD}" stroke-width="5"/>
<path fill="{GOLD}" d="M58 80h54v14h-6v48h6v14H58v-14h6V94h-6z"/><path fill="#3b2370" d="M85 99l13 19-13 19-13-19z"/>"""
    return f"""<g transform="translate({x} {y}) rotate({angle} 85 236)"><g class="flotte" style="animation-delay:-{index * .7:.1f}s">
<g class="dos" style="animation-delay:{index * .22:.2f}s">{back}</g><g class="face" style="animation-delay:{index * .22:.2f}s">{face}</g></g></g>"""


def chain():
    """Une chaîne dont un bloc est falsifié : la rupture se propage, puis tout revient en ordre."""
    step, size, y = WIDTH / BLOCKS, 44, 388
    parts = []
    for i in range(BLOCKS):
        x = step * (i + .5) - size / 2
        broken = f' class="casse" style="animation-delay:{(i - BROKEN_FROM) * .16:.2f}s"' if i >= BROKEN_FROM else ""
        if i:
            parts.append(f'<path{broken} d="M{x - step + size + 6:.0f} {y + size / 2}H{x - 6:.0f}" stroke="{GOLD}" stroke-width="5"/>')
        parts.append(f'<g{broken} stroke="{GOLD}" stroke-width="3" fill="{INK}"><rect x="{x:.0f}" y="{y}" width="{size}" height="{size}" rx="9"/>'
                     f'<path fill="none" d="M{x + 12:.0f} {y + 16}h20M{x + 12:.0f} {y + 25}h20M{x + 12:.0f} {y + 34}h11"/></g>')
    return "".join(parts)


def main():
    cards = {c["id"]: c for c in json.loads((ROOT / "data/cards.json").read_text(encoding="utf-8"))}
    title, body = TTFont(FONTS / "LilitaOne-Regular.ttf"), TTFont(FONTS / "Barlow-Bold.ttf")
    hand = "".join(card(i, cards[card_id], title, body) for i, card_id in sorted(enumerate(HAND), key=lambda c: -abs(c[0] - 2)))
    svg = f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} {HEIGHT}" role="img" aria-label="BlockBeast : cinq créatures à collectionner au-dessus d'une chaîne de blocs">
<defs><radialGradient id="fond" cx=".76" cy=".45" r=".8"><stop offset="0" stop-color="#4a2a8c"/><stop offset=".55" stop-color="#22143f"/><stop offset="1" stop-color="#120b24"/></radialGradient>
<clipPath id="cadre"><rect width="{WIDTH}" height="{HEIGHT}" rx="22"/></clipPath></defs>
<style>
.rayons{{transform-origin:950px 210px;animation:tourne 90s linear infinite}}
.flotte{{animation:flotte 5s ease-in-out infinite}}
.face,.dos{{transform-origin:85px 118px;animation:face {LOOP}s ease-in-out infinite both}}
.dos{{animation-name:dos;transform:scaleX(0)}}
.casse{{animation:casse {LOOP}s linear infinite}}
@keyframes tourne{{to{{transform:rotate(360deg)}}}}
@keyframes flotte{{50%{{transform:translateY(-7px)}}}}
@keyframes face{{0%,5%{{transform:scaleX(0)}}8%,90%{{transform:none}}93%,100%{{transform:scaleX(0)}}}}
@keyframes dos{{0%,2%{{transform:none}}5%,93%{{transform:scaleX(0)}}96%,100%{{transform:none}}}}
@keyframes casse{{0%,45%{{stroke:{GOLD}}}46%,70%{{stroke:#ff4d6d}}71%,100%{{stroke:{GOLD}}}}}
@media (prefers-reduced-motion:reduce){{*{{animation:none!important}}}}
</style>
<g clip-path="url(#cadre)"><rect width="{WIDTH}" height="{HEIGHT}" fill="url(#fond)"/>
<g class="rayons" fill="#a98bff" opacity=".1">{"".join(f'<path transform="rotate({a} 950 210)" d="M950 210L830 -1000H1070z"/>' for a in range(0, 360, 30))}</g>
{text(title, "BlockBeast", 96, 62, 178, GOLD)}
{text(body, "Collectionne, forge, combats.", 30, 66, 232, "#f5f0ff")}
{text(body, "Chaque carte est gravée dans une blockchain.", 24, 66, 270, "#b9a8e0")}
{hand}{chain()}</g></svg>
"""
    (ROOT / "assets/banner.svg").write_text(svg, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
