#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
"""Draws the app's icons: the sister of tanmatsu-descent2's, a mine tunnel seen from inside as wire rings, with an
opening to a night sky at its end and the numeral III. Drawn from nothing: no game artwork.

    tools/mkicon.py            # writes metadata/icon16.png, icon32.png, icon64.png
"""
import math
import os

from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "metadata")
BIG = 512  # drawn large, then scaled down
BACK, WIRE, GLOW, SKY = (10, 12, 28), (80, 220, 120), (255, 170, 40), (30, 50, 110)
SIDES = 6


def ring(r):
    return [(BIG / 2 + r * math.cos(2 * math.pi * i / SIDES), BIG / 2 + r * math.sin(2 * math.pi * i / SIDES))
            for i in range(SIDES)]


def draw(size):
    im = Image.new("RGB", (BIG, BIG), BACK)
    d = ImageDraw.Draw(im)
    # Fewer rings in the small icons, so that the lines stay apart.
    rings = [ring(r) for r in {16: [240], 32: [244, 180], 64: [246, 206, 172]}[size]]
    width = {16: 34, 32: 20, 64: 12}[size]
    d.polygon(rings[-1], fill=SKY)
    for a, b in zip(rings, rings[1:]):
        for p, q in zip(a, b):
            d.line([p, q], fill=WIRE, width=width)
    for points in rings:
        d.line(points + [points[0]], fill=WIRE, width=width, joint="curve")
    h, w, step = {16: (192, 64, 96), 32: (192, 32, 64), 64: (176, 32, 64)}[size]  # whole pixels of the small picture
    for i in (-1, 0, 1):
        x = BIG / 2 + i * step
        d.rectangle([x - w / 2, BIG / 2 - h / 2, x + w / 2 - 1, BIG / 2 + h / 2 - 1], fill=GLOW)
    return im.resize((size, size), Image.BOX)


for size in (16, 32, 64):
    draw(size).save(os.path.join(OUT, "icon%d.png" % size), optimize=True)
