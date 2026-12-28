#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes d3-tanmatsu.hog, the engine's own library (its texts, three pictures, the names of its script modules) from
upstream/scripts/data/fullhog: tools/mkhog.py <output>
Upstream's build makes d3-linux.hog of the same list with the modules of a PC, 20.7 MB. Here the scripts are in the plugin,
so a module is only a name: 1.3 MB. The names are in order, as upstream's tool has them: the engine searches by halves."""
import os, struct, sys
top = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'upstream', 'scripts', 'data', 'fullhog')
names = open(os.path.join(top, 'd3-linux-fullhog.txt')).read().split()
names = sorted({n.lower(): n for n in names}.values(), key=str.lower)  # each once
there = {n.lower(): n for n in os.listdir(top)}
files = []
for n in names:
    if n.lower().endswith('.so'):
        files.append((n, b''))
    else:
        with open(os.path.join(top, there[n.lower()]), 'rb') as f:
            files.append((n, f.read()))
with open(sys.argv[1], 'wb') as f:
    f.write(b'HOG2' + struct.pack('<II', len(files), 68 + 48 * len(files)) + b'\xff' * 56)
    for n, d in files:
        f.write(struct.pack('<36sIII', n.encode(), 0, len(d), 0))
    for n, d in files:
        f.write(d)
print(f'{sys.argv[1]}: {len(files)} files, {sum(len(d) for n, d in files)} bytes')
