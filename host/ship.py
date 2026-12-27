#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""The ship's answer to each step of a play test: host/ship.py <log.txt>. For every step of keys.txt the largest value
of each speed and turn, and how many shots and flares were in the air, until the next step."""
import re
import sys

names = "right up forward pitch heading bank shots flares".split()
step, best = None, {}


def show():
    if step and best:
        print(f"{step:32s}", " ".join(f"{k} {v:g}" for k, v in best.items() if abs(v) > (800 if k in ("pitch", "heading", "bank") else 5 if k in ("right", "up", "forward") else 0)))


for line in open(sys.argv[1], errors="replace"):
    if m := re.search(r"keys.txt: (.*)", line):
        if not m[1].startswith("wait"):
            show()
            step, best = m[1], {}
    elif "ship: " in line:
        for k in names:
            v = float(re.search(rf"{k} (-?[\d.]+)", line)[1])
            if abs(v) > abs(best.get(k, 0)):
                best[k] = v
show()
