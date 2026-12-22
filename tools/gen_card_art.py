"""Dessine les 52 cartes en SVG, à partir de polygones.

    python tools/gen_card_art.py [dossier]        par défaut assets/cards

Chaque animal est un visage symétrique : on décrit la moitié gauche, la droite
est son miroir dans une teinte plus sombre. L'origine est le milieu du visage,
y vers le bas. Aucune image extérieure : tout vient de ce fichier.
"""

import json
import math
import pathlib
import random
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
WIDTH, HEIGHT = 400, 300
INK = "#1b1622"


# ------------------------------------------------------------------ primitives

def mix(color, other, amount):
    a, b = ([int(c[i:i + 2], 16) for i in (1, 3, 5)] for c in (color, other))
    return "#" + "".join(f"{round(x + (y - x) * amount):02x}" for x, y in zip(a, b))


def dark(color, amount=.2):
    return mix(color, "#120a24", amount)


def light(color, amount=.3):
    return mix(color, "#fff6e0", amount)


def poly(points, color, r=5):
    """Un polygone aux coins arrondis par un contour de la même couleur."""
    text = " ".join(f"{x:g},{y:g}" for x, y in points)
    return f'<polygon points="{text}" fill="{color}" stroke="{color}" stroke-width="{r}" stroke-linejoin="round"/>'


def mirror(points):
    return [(-x, y) for x, y in points]


def both(points, color, r=5, shade=.2):
    return poly(points, color, r) + poly(mirror(points), dark(color, shade), r)


def disc(x, y, radius, color, ry=None):
    return f'<ellipse cx="{x:g}" cy="{y:g}" rx="{radius:g}" ry="{ry or radius:g}" fill="{color}"/>'


def line(points, color, width=4):
    text = " ".join(f"{x:g},{y:g}" for x, y in points)
    return (f'<polyline points="{text}" fill="none" stroke="{color}" stroke-width="{width}"'
            ' stroke-linecap="round" stroke-linejoin="round"/>')


def lines(points, color, width=4):
    return line(points, color, width) + line(mirror(points), color, width)


def eye(x, y, size, iris, lid=None, slit=False):
    """Un œil ; `lid` abaisse une paupière oblique, qui donne l'air féroce."""
    pupil = disc(x, y, size * .2, INK, size * .8) if slit else disc(x, y, size * .55, INK)
    art = disc(x, y, size * 1.18, INK) + disc(x, y, size, iris) + pupil + disc(x - size * .3, y - size * .35, size * .24, "#ffffff")
    if lid:
        side = 1 if x > 0 else -1
        inner, outer = x - side * size * 1.6, x + side * size * 1.6
        art += poly([(inner, y - size * .1), (outer, y - size * .95), (outer, y - size * 1.9), (inner, y - size * 1.9)], lid, 2)
    return art


def eyes(x, y, size, iris, lid=None, slit=False):
    return eye(-x, y, size, iris, lid, slit) + eye(x, y, size, iris, lid and dark(lid), slit)


def bust(color, width=100, top=50):
    return both([(0, top), (-width * .55, top), (-width, 130), (-width * 1.1, 170), (0, 170)], color, shade=.26)


# -------------------------------------------------------------------- visages

def stripes(color, rows):
    return "".join(both([(x0, y), (x1, y - 7), (x0, y + 9)], color, 1, .1) for x0, x1, y in rows)


def spots(color, points, size=6, ring=None):
    art = ""
    for x, y in points:
        for side in (-1, 1):
            art += disc(side * x, y, size, color)
            if ring:
                art += disc(side * x, y, size * .5, ring)
    return art


def cat_muzzle(pale, nose="#d9788a", y=0):
    return (both([(0, 22 + y), (-24, 26 + y), (-32, 44 + y), (-18, 58 + y), (0, 60 + y)], pale, shade=.12)
            + both([(0, 22 + y), (-12, 22 + y), (0, 36 + y)], nose, 3)
            + line([(0, 36 + y), (0, 46 + y)], INK, 3) + lines([(0, 46 + y), (-10, 52 + y), (-18, 48 + y)], INK, 3))


def whiskers(color="#ffffff", y=40):
    return "".join(lines([(-34, y + d), (-78, y - 6 + d * 2.2)], color, 1.6) for d in (-5, 3, 11))


def feline(coat, pale, iris, marks="", ears=None, mane=None, fierce=True, tufts=None, nose="#d9788a", beard=False):
    art = ""
    if mane:
        for radius, color in ((112, dark(mane, .35)), (96, mane)):
            points = []
            for i in range(26):
                angle = math.pi * i / 13
                reach = radius if i % 2 else radius * .84
                points.append((math.sin(angle) * reach, 8 - math.cos(angle) * reach))
            art += poly(points, color)
    art += bust(mane or coat)
    if mane:
        art += both([(0, 40), (-60, 40), (-70, 100), (-30, 140), (0, 160)], mane)
    art += ears or (both([(-22, -58), (-66, -98), (-72, -28)], coat) + both([(-36, -58), (-60, -82), (-62, -40)], dark(pale, .25), 3))
    if tufts:
        art += lines([(-66, -98), (-74, -124)], tufts, 7) + both([(-60, 10), (-104, 34), (-76, 40), (-92, 66), (-46, 52)], light(coat, .35))
    art += both([(0, -66), (-34, -62), (-68, -28), (-70, 12), (-44, 50), (-16, 66), (0, 68)], coat)
    art += both([(-10, -6), (-46, -20), (-56, 0), (-34, 14), (-14, 12)], pale, 3, .15)
    art += marks + eyes(32, -4, 11, iris, coat if fierce else None, True)
    if beard:
        art += both([(0, 56), (-22, 54), (-12, 84), (0, 92)], pale)
    return art + cat_muzzle(pale, nose) + whiskers()


def canine(coat, pale, iris, mask=None, fierce=True, flop=False, big_ears=1.0, tongue=False):
    ears = (both([(-30, -56), (-74, -52), (-92, 18), (-66, 26), (-54, -18)], dark(coat, .35)) if flop else
            both([(-14, -54), (-58, -60 - 52 * big_ears), (-74, -20)], coat)
            + both([(-32, -54), (-56, -52 - 42 * big_ears), (-64, -30)], dark(coat, .5), 3))
    art = bust(coat) + both([(0, 60), (-34, 60), (-48, 130), (0, 150)], pale) + ears
    art += both([(0, -62), (-36, -58), (-66, -22), (-72, 14), (-34, 44), (-20, 66), (0, 70)], coat)
    art += both([(-14, 4), (-52, 0), (-72, 16), (-34, 46), (-18, 60), (0, 64), (0, 20)], pale, 3)
    if mask:
        art += both([(0, -40), (-14, -50), (-52, -14), (-48, 6), (-18, 6), (0, 30)], mask, 3)
    art += both([(0, 4), (-16, 14), (-22, 46), (-12, 64), (0, 66)], light(pale, .3) if not mask else pale)
    art += eyes(34, -10, 10, iris, coat if fierce else None)
    if tongue:
        art += both([(0, 60), (-10, 60), (-10, 82), (0, 88)], "#e8697c", 4)
    art += both([(0, 34), (-15, 34), (-10, 46), (0, 52)], INK, 5, 0)
    return art + lines([(0, 52), (0, 58), (-14, 62)], INK, 3)


def bear(coat, muzzle, iris="#5a3417", patch=None, ear=None, fierce=True):
    ear = ear or coat
    art = bust(coat, 118) + disc(-58, -52, 25, ear) + disc(58, -52, 25, dark(ear))
    art += disc(-58, -50, 13, dark(ear, .45)) + disc(58, -50, 13, dark(ear, .5))
    art += both([(0, -66), (-40, -62), (-76, -24), (-82, 20), (-54, 58), (-20, 72), (0, 74)], coat)
    if patch:
        art += both([(-18, -14), (-40, -26), (-60, -2), (-50, 24), (-28, 16)], patch, 6)
    art += both([(0, 6), (-26, 14), (-38, 40), (-24, 60), (0, 64)], muzzle, shade=.12)
    art += eyes(36, -4, 9, iris, (patch or coat) if fierce else None)
    art += both([(0, 14), (-17, 14), (-13, 28), (0, 34)], INK, 5, 0)
    return art + line([(0, 32), (0, 46)], INK, 3) + lines([(0, 46), (-14, 52)], INK, 3)


def rodent(coat, pale, ears, iris="#2a1a12", patch=None, teeth=True, cheeks=74):
    art = bust(coat, 90, 40) + both([(0, 40), (-40, 50), (-50, 160), (0, 160)], pale) + ears
    art += both([(0, -56), (-36, -52), (-64, -16), (-cheeks, 24), (-52, 56), (-18, 66), (0, 66)], coat)
    if patch:
        art += both([(0, -56), (-14, -54), (-22, 10), (0, 20)], patch, shade=.1)
    art += both([(0, 10), (-22, 14), (-56, 24), (-44, 54), (-14, 62), (0, 62)], pale, shade=.12)
    art += disc(-50, 34, 10, "#f2a3a0") + disc(50, 34, 10, "#d98a92")
    art += eyes(34, -6, 13, iris)
    art += both([(0, 16), (-10, 16), (0, 27)], "#d9788a", 4) + line([(0, 27), (0, 36)], INK, 3) + lines([(0, 36), (-10, 41)], INK, 3)
    if teeth:
        art += poly([(-7, 41), (7, 41), (6, 54), (-6, 54)], "#ffffff", 3) + line([(0, 41), (0, 54)], "#b9b0c0", 1.5)
    return art + whiskers("#ffffff", 32)


def hoofed(coat, muzzle, horns="", ears=None, iris="#5a3417", blaze=None, nose=INK, wide=1.0, fierce=False, marks="", hair=None):
    ears = ears or (both([(-40, -36), (-96, -48), (-104, -30), (-74, -14), (-44, -18)], coat)
                    + both([(-52, -32), (-92, -40), (-72, -22)], dark(muzzle, .3), 3))
    x = 62 * wide
    art = bust(coat, 96) + horns + ears
    art += both([(0, -66), (-34, -62), (-x, -30), (-x + 6, 6), (-36 * wide, 54), (-28 * wide, 78), (0, 86)], coat)
    if blaze:
        art += both([(0, -60), (-12, -56), (-10, 10), (-18, 40), (0, 44)], blaze, 4, .1)
    art += marks
    art += both([(0, 40), (-28 * wide, 44), (-32 * wide, 66), (-18 * wide, 84), (0, 86)], muzzle)
    art += eyes(42 * wide, -14, 10, iris, coat if fierce else None)
    art += both([(-8, 56), (-20 * wide, 54), (-17 * wide, 65), (-8, 64)], nose, 3, 0) + lines([(0, 72), (-14, 77)], INK, 3)
    if hair:
        art += both([(0, -78), (-26, -66), (-34, -40), (-16, -28), (-8, -44), (0, -20)], hair)
    return art


def horn(points, color="#e8d9b8", width=13):
    """Une corne le long de `points`, qui s'affine jusqu'à la pointe."""
    left, right = [], []
    for i, (x, y) in enumerate(points):
        (x0, y0), (x1, y1) = points[max(0, i - 1)], points[min(len(points) - 1, i + 1)]
        length = math.hypot(x1 - x0, y1 - y0)
        half = width / 2 * (1 - i / (len(points) - 1))
        nx, ny = (y0 - y1) / length * half, (x1 - x0) / length * half
        left.append((x + nx, y + ny))
        right.append((x - nx, y - ny))
    return both(left + right[::-1], color, 3)


def bird(coat, face, beak, iris, crest="", chest=None, hooked=False, brow=True, neck=54, bill=False, cheek=""):
    """Une tête de profil, tournée vers la droite."""
    chest = chest or face
    art = poly([(-neck, 0), (-neck - 40, 170), (neck + 26, 170), (neck - 14, 10)], coat)
    art += poly([(0, 40), (-20, 170), (neck + 26, 170), (neck - 14, 30)], chest)
    art += crest
    art += poly([(-30, -66), (-62, -34), (-64, 10), (-40, 44), (20, 46), (50, 14), (50, -28), (22, -62)], coat)
    art += poly([(0, -40), (-24, -8), (-12, 30), (24, 40), (50, 14), (50, -28), (30, -44)], face) + cheek
    if bill:
        art += poly([(44, -18), (76, 0), (116, 4), (120, 14), (84, 18), (44, 14)], beak) + poly([(44, 14), (84, 18), (112, 17), (84, 28), (46, 26)], dark(beak, .25))
        art += disc(66, 0, 3, INK, 2)
    elif hooked:
        art += poly([(42, -34), (74, -30), (98, -4), (96, 30), (82, 8), (44, 8)], beak)
        art += poly([(44, 8), (80, 8), (70, 22), (46, 22)], dark(beak, .3)) + disc(58, -18, 3.5, INK)
    else:
        art += poly([(44, -22), (92, 2), (46, 6)], beak) + poly([(46, 6), (92, 2), (48, 20)], dark(beak, .25))
    art += eye(18, -14, 12, iris)
    if brow:
        art += poly([(-6, -30), (40, -20), (38, -30), (4, -42)], dark(coat, .3), 3)
    return art


# --------------------------------------------------------- créatures entières

def goldfish():
    body, fin = "#ff8a2b", "#ffc04d"
    art = poly([(-60, 6), (-128, -58), (-108, 6), (-130, 66)], fin) + poly([(-60, 6), (-108, -22), (-100, 6), (-110, 34)], body)
    art += poly([(-30, -44), (-6, -92), (44, -46)], fin) + poly([(-10, 50), (-30, 88), (30, 54)], fin)
    art += poly([(-72, 6), (-30, -48), (40, -52), (92, -14), (98, 10), (70, 40), (10, 58), (-36, 44)], body)
    art += poly([(-72, 6), (-30, 24), (40, 30), (98, 10), (70, 40), (10, 58), (-36, 44)], light(body, .35), 3)
    art += "".join(line([(x, y - 10), (x - 8, y), (x, y + 10)], dark(body, .15), 3) for x, y in ((-20, -14), (4, -26), (4, 2), (-40, 0), (26, -12)))
    art += poly([(10, 8), (-22, 26), (10, 34)], fin, 4)
    return art + eye(62, -10, 13, "#ffffff") + line([(88, 20), (78, 24)], INK, 3)


def turtle():
    skin, shell = "#8fb35a", "#6b5a2f"
    art = poly([(-96, 60), (-112, 96), (-74, 96), (-60, 60)], dark(skin)) + poly([(30, 60), (34, 98), (72, 98), (70, 56)], dark(skin))
    art += poly([(60, 40), (86, -10), (116, -20), (138, 0), (136, 22), (106, 34), (84, 62)], skin)
    art += poly([(-118, 62), (-104, 6), (-60, -44), (0, -56), (52, -34), (82, 14), (90, 62)], shell)
    for points in ([(-60, -34), (-26, -44), (-16, -6), (-48, 10), (-78, -6)], [(-16, -46), (24, -40), (30, -4), (-6, -6)],
                   [(34, -30), (58, -4), (62, 24), (40, 0)], [(-86, 2), (-56, 18), (-62, 46), (-104, 46)],
                   [(-46, 18), (-8, 2), (-2, 46), (-52, 46)], [(2, 4), (34, 6), (48, 46), (8, 46)]):
        art += poly(points, "#c09a4a", 3)
    art += poly([(-120, 54), (92, 54), (84, 70), (-110, 70)], "#d8bd78")
    return art + eye(114, -2, 9, "#ffe9a8") + line([(136, 16), (118, 18)], INK, 3)


def crocodilian(skin, belly, iris):
    art = poly([(-160, 170), (-140, 40), (-70, -20), (-10, 0), (0, 170)], dark(skin))
    art += "".join(poly([(x, y), (x + 9, y - 22), (x + 20, y - 4)], dark(skin, .35), 3) for x, y in ((-140, 34), (-120, 14), (-100, -4), (-80, -16)))
    art += poly([(-60, 50), (20, 46), (134, 62), (142, 76), (60, 88), (-50, 96)], dark(belly, .12))
    art += "".join(poly([(x, 52), (x + 12, 52), (x + 6, 36)], "#fffbe8", 2) for x in range(0, 120, 22))
    art += poly([(-78, 40), (-74, -22), (-44, -52), (-10, -42), (14, -8), (90, 6), (124, -2), (146, 16), (142, 38), (30, 40), (-50, 60)], skin)
    art += poly([(14, -8), (90, 6), (124, -2), (146, 16), (60, 20), (10, 10)], light(skin, .2), 3)
    art += "".join(poly([(x, 38), (x + 12, 38), (x + 6, 56)], "#ffffff", 2) for x in range(-10, 130, 22))
    art += "".join(disc(x, y, 4, dark(skin, .3)) for x, y in ((-54, 12), (-40, 26), (-60, 30), (30, 12), (52, 14), (74, 17)))
    return art + disc(130, 8, 4, INK) + eye(-28, -26, 14, iris, None, True) + poly([(-50, -40), (-4, -32), (-6, -44), (-40, -54)], dark(skin), 3)


def python():
    skin, mark = "#b5a04c", "#5a4a22"
    art = "".join(line(points, color, width) for color, width in ((dark(skin, .3), 62), (skin, 52))
                  for points in ([(-150, 130), (-60, 96), (60, 104), (130, 136)],))
    art += "".join(poly([(x - 14, y), (x, y - 16), (x + 14, y), (x, y + 16)], mark, 3) for x, y in ((-110, 114), (-62, 98), (-12, 100), (40, 104), (90, 118)))
    art += line([(0, 100), (-26, 60), (-10, 20), (0, 0)], dark(skin, .3), 60) + line([(0, 100), (-26, 60), (-10, 20), (0, 0)], skin, 50)
    art += both([(0, -76), (-34, -66), (-58, -26), (-50, 10), (-24, 44), (0, 52)], skin)
    art += both([(0, -76), (-14, -70), (-24, -30), (-10, 0), (0, 4)], mark) + both([(-58, -26), (-30, -6), (-40, 24), (-50, 10)], mark, 3)
    art += eyes(36, -14, 10, "#ffd23f", skin, True) + disc(-9, 30, 3, INK) + disc(9, 30, 3, INK)
    return art + line([(0, 48), (0, 76), (-10, 92)], "#e0344f", 4) + line([(0, 76), (10, 92)], "#e0344f", 4)


def whale():
    skin = "#3f74b5"
    art = poly([(-70, 20), (-120, -10), (-150, -60), (-112, -48), (-96, -74), (-84, -20), (-40, 0)], dark(skin))
    art += poly([(-84, 0), (-20, -52), (70, -58), (132, -18), (140, 30), (90, 72), (0, 78), (-60, 44)], skin)
    art += poly([(-40, 52), (30, 34), (140, 30), (90, 72), (0, 78)], "#cfe3f2")
    art += "".join(line([(24 + d, 40 + d * .2), (6 + d, 72)], "#8fb4d3", 3) for d in range(0, 96, 16))
    art += poly([(10, 46), (-34, 104), (46, 62)], dark(skin, .3))
    art += "".join(line(points, "#e6f7ff", 6) for points in ([(60, -64), (60, -92), (38, -108)], [(60, -92), (84, -108)]))
    return art + eye(92, 10, 7, "#ffffff") + line([(140, 30), (100, 28)], INK, 3)


def orca():
    skin, white = "#1f2638", "#f4f7fb"
    art = poly([(-72, 26), (-126, 0), (-152, 34), (-116, 42), (-122, 78), (-60, 50)], skin) + poly([(-14, -48), (-22, -112), (34, -54)], skin)
    art += poly([(-86, 32), (-30, -44), (50, -58), (112, -22), (142, 14), (100, 56), (10, 70), (-50, 58)], skin)
    art += poly([(142, 14), (90, 20), (20, 40), (-40, 54), (10, 70), (100, 56)], white) + poly([(60, -28), (88, -32), (102, -16), (74, -12)], white)
    art += poly([(18, 30), (-22, 92), (54, 48)], dark(skin, .4)) + poly([(-30, -38), (4, -46), (-20, -24)], "#8d9bb5", 3)
    art += "".join(poly([(x, 18 - (x - 100) * .1), (x + 9, 17 - (x - 100) * .1), (x + 4, 27)], "#ffffff", 1) for x in range(92, 130, 11))
    return art + eye(56, -8, 6, "#9fd8ff")


def elephant():
    skin, inner = "#8d93a8", "#c99aa4"
    art = bust(skin, 110) + both([(-40, -60), (-110, -76), (-146, -20), (-130, 48), (-88, 66), (-48, 24)], skin)
    art += both([(-56, -40), (-104, -56), (-126, -14), (-112, 34), (-84, 44), (-56, 10)], inner)
    art += both([(0, -84), (-36, -78), (-62, -40), (-58, 10), (-34, 40), (0, 46)], light(skin, .1))
    art += both([(-22, 26), (-46, 34), (-62, 84), (-44, 104), (-46, 70), (-20, 46)], "#fff3d6")
    art += both([(0, 0), (-26, 10), (-24, 70), (-18, 120), (0, 126)], skin)
    art += "".join(lines([(0, y), (-18, y - 4)], dark(skin, .3), 3) for y in range(30, 116, 14))
    return art + eyes(38, -14, 9, "#ff8a3d", light(skin, .1)) + lines([(-30, -52), (-10, -46)], dark(skin, .3), 4)


def hippo():
    skin, pink = "#8a6f8f", "#d79aa8"
    art = bust(skin, 124) + disc(-52, -74, 15, skin) + disc(52, -74, 15, dark(skin)) + disc(-52, -72, 7, pink) + disc(52, -72, 7, dark(pink))
    art += both([(0, -74), (-46, -68), (-60, -26), (-86, 20), (0, 20)], skin)
    art += both([(0, 40), (-84, 34), (-88, 76), (-46, 100), (0, 102)], dark(skin, .3)) + both([(0, 44), (-70, 42), (-68, 72), (-36, 88), (0, 90)], "#c2566c")
    art += both([(-44, 88), (-62, 84), (-58, 46), (-46, 48)], "#fff3d6", 4)
    art += both([(0, -10), (-52, -4), (-96, 18), (-94, 44), (-60, 52), (0, 44)], light(skin, .14))
    art += both([(-28, 48), (-42, 48), (-35, 66)], "#fffbe8", 3) + disc(-34, 10, 8, INK, 6) + disc(34, 10, 8, INK, 6)
    return art + eyes(38, -40, 10, "#ffcf4a", skin)


def gorilla():
    fur, face = "#2f2f3d", "#5b5666"
    art = bust(fur, 138, 30) + both([(0, -92), (-34, -84), (-72, -36), (-84, 16), (-60, 62), (0, 78)], fur)
    art += both([(0, -40), (-24, -46), (-54, -30), (-56, 0), (-38, 16), (-52, 46), (-28, 70), (0, 74)], face)
    art += both([(0, -44), (-26, -50), (-60, -30), (-54, -18), (0, -20)], dark(face, .45))
    art += eyes(27, -8, 9, "#d98a2b") + both([(0, 8), (-10, 4), (-26, 18), (-20, 32), (0, 30)], dark(face, .4))
    art += disc(-12, 22, 6, INK, 5) + disc(12, 22, 6, INK, 5)
    return art + lines([(0, 50), (-26, 54), (-34, 48)], INK, 4)


def camel():
    coat = "#d8a763"
    art = poly([(-150, 170), (-120, 70), (-88, 60), (-50, 170)], dark(coat, .3))
    return art + hoofed(coat, light(coat, .45), ears=both([(-34, -60), (-64, -84), (-72, -62), (-48, -44)], coat), wide=.92,
                        hair=dark(coat, .45)) + poly([(-52, -30), (-28, -30), (-30, -22), (-54, -20)], coat, 3) + poly([(52, -30), (28, -30), (30, -22), (54, -20)], dark(coat), 3)


def rabbit():
    coat, pale = "#c9b8a8", "#fff4e8"
    ears = both([(-10, -48), (-26, -132), (-52, -138), (-56, -40)], coat) + both([(-24, -52), (-34, -118), (-46, -120), (-46, -48)], "#eda9ac", 3)
    return rodent(coat, pale, ears, "#7a2f3a", cheeks=66)


def goat():
    ears = both([(-38, -32), (-94, -22), (-100, 0), (-70, 2), (-46, -8)], "#e9e2d6")
    horns = horn([(-20, -56), (-34, -92), (-58, -112)], "#8b7660", 16)
    return hoofed("#e9e2d6", "#fffaf0", horns, ears, "#f2b632", hair="#b08a5a") + both([(0, 86), (-12, 84), (-6, 116), (0, 124)], "#fffaf0")


def deer(coat="#a8683a"):
    antlers = "".join(horn(p, "#d9c09a", w) for p, w in (
        ([(-20, -58), (-38, -96), (-78, -122), (-84, -144)], 11), ([(-36, -92), (-22, -122), (-30, -144)], 8), ([(-62, -110), (-100, -108), (-116, -124)], 8)))
    return hoofed(coat, "#ecd3ad", antlers, iris="#3a2010", blaze=light(coat, .25))


def boar():
    coat = "#6d4c3d"
    crest = "".join(both([(x, -58), (x - 6, -92 + abs(x) * .5), (x - 16, -54)], "#2e1f1d", 3) for x in (0, -14, -28))
    ears = both([(-34, -52), (-72, -86), (-78, -34)], dark(coat))
    art = bust(coat, 124) + crest + ears + both([(0, -64), (-40, -58), (-72, -18), (-62, 34), (-34, 66), (0, 74)], coat)
    art += both([(0, 20), (-28, 24), (-36, 56), (-22, 74), (0, 76)], light(coat, .25)) + eyes(38, -14, 9, "#ff7a3a", coat)
    art += both([(-30, 60), (-50, 56), (-58, 20), (-42, 44)], "#fff3d6", 4)
    return art + both([(0, 36), (-22, 36), (-20, 60), (0, 62)], "#d58f86") + disc(-9, 49, 5, INK, 7) + disc(9, 49, 5, INK, 7)


def bovine(coat, muzzle, horn_points, iris, hair, wide=1.18, horn_color="#e8d9b8", width=20, boss=""):
    return hoofed(coat, muzzle, horn(horn_points, horn_color, width), iris=iris, wide=wide, fierce=True, hair=hair) + boss


def antelope():
    coat = "#c98a4b"
    rings = "".join(lines([(-22 - i * 3.6, -70 - i * 13), (-13 - i * 3.6, -72 - i * 13)], "#2b211f", 3) for i in range(5))
    marks = both([(-30, -22), (-24, 22), (-14, 40), (-12, 0)], "#3a2723", 3)
    return hoofed(coat, "#fff0d8", horn([(-16, -58), (-34, -124), (-28, -146)], "#5a4a44", 13) + rings, blaze="#fff0d8", marks=marks, wide=.92)


def kangaroo():
    coat = "#bd7b4e"
    ears = both([(-14, -56), (-40, -132), (-66, -120), (-60, -40)], coat) + both([(-28, -58), (-44, -114), (-58, -106), (-54, -48)], "#e9b7a2", 3)
    art = hoofed(coat, "#f0d3b2", ears=ears, wide=.95, fierce=True)
    glove = both([(-70, 92), (-112, 84), (-124, 120), (-100, 146), (-64, 136)], "#d8283f") + both([(-70, 92), (-58, 104), (-70, 118)], "#d8283f")
    return art + glove + lines([(-108, 100), (-88, 98)], "#ff8f9a", 5)


def okapi():
    coat = "#5b2f2a"
    ears = both([(-36, -42), (-96, -74), (-110, -42), (-76, -14), (-48, -18)], coat) + both([(-52, -40), (-94, -60), (-76, -26)], "#d9a99a", 3)
    zebra = "".join(both([(-30, y), (-86, y + 12), (-86, y + 22), (-30, y + 10)], "#f7efe4", 2) for y in (92, 114, 136))
    art = hoofed(coat, "#3a2430", horn([(-20, -60), (-24, -92)], "#a88a72", 14), ears, wide=.9, marks=both([(-20, 4), (-52, -2), (-34, 44), (-18, 40)], "#e9d5c0", 3))
    return art + zebra


def pony():
    coat, mane = "#a9683b", "#f3d79a"
    ears = both([(-18, -58), (-40, -100), (-56, -46)], coat)
    return both([(0, -80), (-50, -50), (-86, 20), (-84, 120), (-40, 110), (0, 90)], mane) + hoofed(coat, "#7a4a34", ears=ears, blaze="#fff6e6", wide=.95, hair=mane)


def hyena():
    coat = "#b39a72"
    mane = "".join(both([(x, -54), (x - 4, -92), (x - 14, -52)], "#4a3a30", 3) for x in (0, -14, -28))
    art = mane + canine(coat, "#5a463c", "#ffb03a", big_ears=.45) + spots("#5a463c", ((20, -40), (44, -34), (58, 4), (8, -26), (70, 96), (86, 120), (58, 126)), 5)
    return art + both([(0, 58), (-20, 56), (-14, 72), (0, 76)], "#5b1220", 3) + "".join(both([(-x, 58), (-x - 6, 58), (-x - 3, 66)], "#fffbe8", 1, 0) for x in (1, 9))


def red_panda():
    coat, pale = "#c4522d", "#fff1de"
    ears = both([(-26, -54), (-70, -92), (-84, -34)], pale) + both([(-38, -56), (-68, -80), (-74, -40)], "#5a2a22", 3)
    art = bust("#4a2320") + ears + both([(0, -62), (-36, -60), (-70, -22), (-80, 18), (-46, 54), (0, 66)], coat)
    art += both([(-14, -26), (-40, -36), (-54, -22), (-24, -14)], pale, 4) + both([(-34, 8), (-78, 14), (-48, 50), (-26, 40)], pale, 4)
    art += both([(-26, 2), (-40, 4), (-44, 50), (-30, 54)], coat, 3) + both([(0, 12), (-22, 18), (-28, 44), (0, 60)], pale)
    return art + eyes(34, -4, 10, "#2a1512") + both([(0, 22), (-13, 22), (0, 36)], INK, 4, 0) + lines([(0, 38), (0, 44), (-10, 48)], INK, 3)


def small_ears(color, inner="#e9a6a6"):
    return disc(-52, -46, 19, color) + disc(52, -46, 19, dark(color)) + disc(-52, -45, 10, inner) + disc(52, -45, 10, dark(inner))


def hen():
    crest = "".join(poly([(x, -56), (x + 6, -92 + abs(x) * .4), (x + 24, -56)], "#e02f3c") for x in (-30, -8, 14))
    return bird("#f7eee2", "#fffaf2", "#f5a623", "#ff9c3a", crest, "#e6cfae", brow=False) + poly([(44, 22), (58, 24), (56, 52), (42, 50)], "#e02f3c")


def duck():
    return bird("#1f7a4d", "#24915b", "#f5b52a", "#2a1a12", chest="#8a5a3a", brow=False, bill=True) + poly([(-50, 46), (30, 48), (36, 58), (-54, 58)], "#ffffff", 4)


def goose():
    return bird("#f4f5f8", "#ffffff", "#ff8b2b", "#4aa3e0", neck=40, bill=True)


def parrot():
    crest = poly([(-28, -60), (-70, -104), (-54, -40)], "#ffcf33") + poly([(-10, -62), (-40, -118), (4, -64)], "#ff8b2b")
    return bird("#e2323e", "#fff3e6", "#2d2a36", "#ffd23f", crest, "#2f86d8", hooked=True, brow=False,
                cheek="".join(line([(-6, y), (30, y + 4)], "#e2323e", 2.4) for y in (6, 14, 22)))


def eagle(coat, head, beak, crest=""):
    return bird(head, light(head, .15), beak, "#ffcf33", crest, coat, hooked=True) + "".join(
        poly([(x, 60), (x + 12, 88), (x + 24, 60)], dark(coat, .25), 3) for x in (-48, -24, 0, 24))


def dragon():
    skin, belly, spike = "#c4303b", "#ffb44a", "#ffd98a"
    wings = both([(-50, 50), (-120, -70), (-178, -96), (-166, -20), (-184, 30), (-150, 60), (-156, 110), (-90, 110)], "#7c1c39")
    wings += lines([(-60, 60), (-120, -66)], dark(skin, .3), 6) + lines([(-122, -64), (-164, -18)], "#5a1230", 4) + lines([(-120, -60), (-150, 58)], "#5a1230", 4)
    art = wings + bust(skin, 92) + both([(0, 60), (-26, 62), (-40, 170), (0, 170)], belly)
    art += "".join(lines([(0, y), (-34, y - 4)], dark(belly, .25), 3) for y in (96, 116, 136))
    art += horn([(-32, -56), (-54, -98), (-48, -140)], spike, 20) + both([(-58, -16), (-108, -34), (-86, -4), (-104, 22), (-56, 24)], dark(skin, .2))
    art += both([(0, -76), (-34, -64), (-64, -24), (-58, 16), (-36, 44), (-38, 72), (-20, 88), (0, 90)], skin)
    art += "".join(both([(0, y - 22), (-10, y), (0, y + 4)], spike, 3) for y in (-70, -48, -26))
    art += both([(-12, 18), (-30, 26), (-36, 66), (-20, 84), (0, 86), (0, 30)], light(skin, .2), 4)
    art += both([(-14, 56), (-26, 52), (-24, 64)], INK, 3, 0) + both([(-22, 80), (-32, 74), (-28, 98)], "#fffbe8", 2)
    return art + eyes(38, -12, 13, "#ffe14d", skin, True)


def griffin():
    plume, gold = "#f3ead8", "#d99a35"
    wings = "".join(both([(-50, 60), (-110 - i * 12, -90 + i * 34), (-150 - i * 8, -92 + i * 40), (-120, 40 + i * 24)], c)
                    for i, c in enumerate(("#8a5a24", "#b57a2c", "#e0ab4c")))
    art = wings + bust(gold, 92) + both([(0, 50), (-50, 40), (-64, 84), (-44, 96), (-40, 130), (-18, 124), (0, 150)], plume)
    art += both([(-20, -56), (-54, -118), (-70, -30)], gold) + both([(-34, -56), (-54, -98), (-60, -38)], "#7a4a24", 3)
    art += both([(0, -74), (-36, -66), (-66, -24), (-64, 20), (-40, 46), (0, 60)], plume)
    art += both([(0, -74), (-12, -70), (-26, -36), (0, -14)], gold)
    return art + eyes(36, -10, 13, "#ff9d2e", dark(plume, .12)) + both([(0, -4), (-22, 8), (-20, 34), (-8, 46), (0, 72)], "#f2b632") + both([(-8, 14), (-14, 12), (-12, 20)], INK, 2, 0)


def chimera():
    violet, gold, cyan = "#5b3bb0", "#ffd36a", "#6ff0ff"
    wings = "".join(both([(-46, 60), (-96 - i * 22, -110 + i * 40), (-172, -84 + i * 46), (-118, 50 + i * 20)], c)
                    for i, c in enumerate(("#37d0e8", "#7f6bf0", "#e58af0")))
    art = wings + bust(violet, 92) + both([(0, 50), (-30, 54), (-44, 170), (0, 170)], "#efe6ff")
    art += horn([(-30, -58), (-66, -96), (-62, -142)], gold, 18) + horn([(-12, -66), (-20, -118)], cyan, 12)
    art += both([(-56, -10), (-104, -40), (-92, -8), (-114, 14), (-82, 20), (-90, 48), (-50, 36)], "#37d0e8")
    art += both([(0, -78), (-34, -66), (-64, -24), (-58, 16), (-34, 46), (0, 62)], violet)
    art += both([(0, -60), (-14, -46), (0, -18)], cyan) + both([(-20, 14), (-50, 8), (-32, 36)], "#8d6bea", 3)
    return art + eyes(37, -10, 14, cyan, violet, True) + both([(0, -2), (-20, 10), (-22, 38), (-8, 54), (0, 78)], gold) + both([(-8, 20), (-15, 18), (-12, 26)], INK, 2, 0)


ROSETTES = ((16, -50), (38, -44), (56, -26), (62, 10), (26, -34), (52, 26), (62, 96), (84, 116), (44, 116), (72, 136))
TIGER = ((-68, -30, -14), (-70, -36, 14), (-62, -34, 32))

ART = {
    "C001": lambda: feline("#e59a4c", "#ffeed6", "#7fd06a", stripes("#b8662a", TIGER) + both([(0, -64), (-7, -62), (0, -34)], "#b8662a", 2), fierce=False),
    "C002": lambda: canine("#c98d52", "#fff0da", "#5a3417", fierce=False, flop=True, tongue=True),
    "C003": rabbit,
    "C004": lambda: rodent("#e8a85c", "#fff3e0", small_ears("#d08f45"), patch="#fff3e0", cheeks=88),
    "C005": parrot,
    "C006": goldfish,
    "C007": lambda: bird("#ffd532", "#ffe677", "#ff9a3a", "#2a1a12", poly([(-20, -60), (-44, -92), (8, -64)], "#ffc21a"), "#fff0a8", brow=False),
    "C008": lambda: rodent("#6b4636", "#fff3e6", both([(-38, -46), (-80, -52), (-82, -18), (-52, -20)], "#c98d7c"), patch="#e9a35a", cheeks=80),
    "C009": turtle,
    "C010": red_panda,
    "C011": goat,
    "C012": pony,
    "C013": hen,
    "C014": duck,
    "C015": goose,
    "C016": lambda: canine("#e8702a", "#fff4e6", "#f2b632", big_ears=1.1),
    "C017": lambda: canine("#8b93a6", "#eef1f7", "#7cc7ff", fierce=False, mask="#5d6478"),
    "C018": deer,
    "C019": boar,
    "C020": lambda: canine("#b8936a", "#f3e3c8", "#ffcf4a", big_ears=1.35, mask="#a0683c"),
    "C021": lambda: feline("#c79a68", "#fff0dc", "#c8e05a", spots("#7a5636", ROSETTES[:5], 4), tufts="#2b211f"),
    "C022": lambda: bear("#2f2b38", "#b98d63"),
    "C023": antelope,
    "C024": lambda: canine("#dd9a4a", "#fff0d6", "#a86a24", big_ears=.9),
    "C025": lambda: bovine("#6a4330", "#3b2826", [(-46, -52), (-88, -58), (-94, -92)], "#ff9c3a", "#2f1d1b", 1.2) + both([(0, 86), (-24, 80), (-14, 124), (0, 134)], "#2f1d1b"),
    "C026": camel,
    "C027": lambda: eagle("#6b4a33", "#f4f1ea", "#f2b632"),
    "C028": lambda: feline("#e8ab54", "#fff0d2", "#ffb52e", mane="#a8501f", beard=True, nose="#6a3a34"),
    "C029": lambda: feline("#f0812a", "#fff6ea", "#ffe04d", stripes(INK, TIGER) + both([(0, -64), (-8, -62), (0, -38)], INK, 2) + both([(-14, -44), (-34, -52), (-16, -34)], INK, 2)),
    "C030": lambda: feline("#eab04c", "#fff3da", "#9ad45a", spots("#4a2d1c", ROSETTES, 6, "#c4832e")),
    "C031": lambda: feline("#d98f35", "#ffeed0", "#ffd23f", spots("#3a2017", ROSETTES, 8, "#a8641f") + spots("#3a2017", ((38, -44), (62, 10)), 2)),
    "C032": hyena,
    "C033": lambda: crocodilian("#5f8a3c", "#dfe0a0", "#ffd23f"),
    "C034": python,
    "C035": gorilla,
    "C036": lambda: bear("#8a5a36", "#d9b080", "#ffb03a") + both([(-30, 56), (-34, 52), (-32, 60)], INK, 1),
    "C037": lambda: feline("#2a2738", "#4b4660", "#ffe04d", nose="#1b1622"),
    "C038": kangaroo,
    "C039": lambda: bear("#fbf7f0", "#ffffff", "#2a1a12", patch="#2a2630", ear="#2a2630", fierce=False) + both([(-52, 92), (-108, 118), (-120, 170), (-48, 170)], "#2a2630"),
    "C040": lambda: feline("#eef3fb", "#ffffff", "#5ec8ff", stripes("#39415a", TIGER) + both([(0, -64), (-8, -62), (0, -38)], "#39415a", 2) + both([(-14, -44), (-34, -52), (-16, -34)], "#39415a", 2)),
    "C041": whale,
    "C042": lambda: feline("#b9cbe0", "#f6fbff", "#6ff0d0", spots("#6d83a3", ROSETTES[:5], 4), tufts="#2f3b55"),
    "C043": okapi,
    "C044": lambda: crocodilian("#efe6e2", "#ffd9d4", "#ff5a6a"),
    "C045": lambda: eagle("#5a371f", "#b57a2f", "#ffc93a", poly([(-46, -52), (-92, -66), (-62, -30)], "#d99a45") + poly([(-60, -20), (-98, -20), (-62, 6)], "#d99a45")),
    "C046": hippo,
    "C047": lambda: bovine("#3a3238", "#231d24", [(-14, -58), (-70, -46), (-118, -58), (-120, -98), (-98, -116)], "#ff5a3a", None, 1.2, "#8d8490", 26,
                           both([(0, -76), (-34, -72), (-40, -48), (0, -44)], "#a39aa6")),
    "C048": orca,
    "C049": elephant,
    "C050": dragon,
    "C051": griffin,
    "C052": chimera,
}


# ------------------------------------------------------------- cartes forgées

def golem(rock, glow, extra):
    """Les cartes forgées partagent un golem, décoré selon la famille."""
    art = bust(dark(rock, .15), 122) + extra
    art += both([(0, -78), (-46, -70), (-76, -30), (-68, 30), (-40, 66), (0, 72)], rock)
    art += both([(0, -78), (-22, -74), (-10, -40), (0, -34)], light(rock, .3)) + both([(-76, -30), (-50, -18), (-46, 24), (-68, 30)], light(rock, .12))
    art += both([(-14, -16), (-56, -30), (-54, -2), (-18, 4)], dark(rock, .6), 3, 0) + disc(-35, -10, 8, glow) + disc(35, -10, 8, glow)
    art += lines([(-6, -60), (-16, -36), (-8, -22)], glow, 3) + lines([(-60, 34), (-38, 44), (-32, 62)], glow, 3)
    return art + both([(0, 40), (-32, 34), (-28, 50), (0, 56)], dark(rock, .6), 3, 0)


FORGED = {
    "crocs": lambda: golem("#8a5560", "#ffb14a", "") + "".join(both([(-x, 38), (-x - 10, 36), (-x - 5, 58)], "#fff3d6", 2) for x in (4, 18)),
    "cornes": lambda: golem("#5d8a62", "#e9ff8a", horn([(-40, -56), (-92, -78), (-100, -128)], "#e8d9b8", 26)),
    "ecailles": lambda: golem("#3f7d9c", "#8affea", "".join(both([(-58, y), (-104, y - 16), (-88, y + 20), (-58, y + 24)], "#2a5a80") for y in (-44, -10, 24))),
    "ailes": lambda: golem("#7a78b8", "#ffd9f2", "".join(both([(-50, 40), (-120 - i * 14, -96 + i * 42), (-168, -70 + i * 44), (-110, 56 + i * 18)], c) for i, c in enumerate(("#c9c6f5", "#a9a5e2", "#8b87cc")))),
}


# --------------------------------------------------------------------- décors

SCENES = {  # ciel haut, ciel bas, relief lointain, relief proche, astre
    "crocs": ("#5a2350", "#f08a4b", "#a8445a", "#5e2548", "#ffd98a"),
    "cornes": ("#1f6f6b", "#d9e58a", "#5da565", "#256149", "#fff3b0"),
    "ecailles": ("#0f2f66", "#3fb6c9", "#2479a6", "#123f73", "#bdf3f0"),
    "ailes": ("#3a4fae", "#f3b7c4", "#8f8fd6", "#4a4a9c", "#fff0d0"),
}


def scene(family, rarity, rng):
    top, bottom, far, near, sun = SCENES[family]
    art = f'<rect width="{WIDTH}" height="{HEIGHT}" fill="url(#ciel)"/>'
    if rarity in ("epique", "legendaire", "mythique"):
        rays = "".join(
            f'<polygon points="200,150 {200 + 420 * math.cos(a):.0f},{150 + 420 * math.sin(a):.0f} '
            f'{200 + 420 * math.cos(a + .13):.0f},{150 + 420 * math.sin(a + .13):.0f}"/>'
            for a in (i * math.pi / 12 for i in range(24)))
        art += f'<g fill="{sun}" opacity=".22">{rays}</g>'
    art += disc(200, 128, 104, sun).replace("/>", ' opacity=".34"/>') + disc(200, 128, 84, sun).replace("/>", ' opacity=".4"/>')
    for color, base, height in ((far, 200, 46), (near, 244, 34)):
        points, x = [(-10, HEIGHT + 10)], -10
        while x < WIDTH + 40:
            points.append((x, base - rng.random() * height))
            x += rng.randint(28, 56)
        art += poly([*points, (WIDTH + 40, HEIGHT + 10)], color, 2)
    if rarity == "mythique":
        art += "".join(disc(rng.randint(8, 392), rng.randint(6, 150), rng.choice((1.4, 2, 3)), "#ffffff") for _ in range(46))
    defs = (f'<defs><linearGradient id="ciel" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{top}"/>'
            f'<stop offset="1" stop-color="{bottom}"/></linearGradient></defs>')
    return defs + art


def draw(name, seed, family, rarity, subject):
    rng = random.Random(seed)  # même décor à chaque génération
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} {HEIGHT}" role="img" aria-label="{name}">'
            f'{scene(family, rarity, rng)}<g transform="translate(200 158)">{subject()}</g></svg>\n')


def main():
    target = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "assets" / "cards"
    target.mkdir(parents=True, exist_ok=True)
    cards = json.loads((ROOT / "data" / "cards.json").read_text(encoding="utf-8"))
    drawings = {c["id"]: draw(c["nom"], c["id"], c["famille"], c["rarete"], ART[c["id"]]) for c in cards}
    drawings |= {f"forge-{family}": draw("Carte forgée", family, family, "forgee", subject) for family, subject in FORGED.items()}
    for name, svg in drawings.items():
        (target / f"{name}.svg").write_text(svg, encoding="utf-8", newline="\n")
    print(f"{len(drawings)} dessins dans {target}")


if __name__ == "__main__":
    main()
