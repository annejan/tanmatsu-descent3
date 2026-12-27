#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""What a change would give, from the badge's own times of slot 5 (work/slot5): both cores ran, so the price of sharing
PSRAM is in every number, and no simulator is. tools/twocores.py is the older estimate, from one core's times.

Core 0 runs the engine for a picture while core 1 draws the one before; then core 0 helps. The first line checks that this
says what was measured. Usage: twocores5.py [name=factor ...], where name is a part of the engine, 'list' or 'draw'."""
import re
import sys

parts = ['other', 'ai', 'objects', 'music', 'mixer', 'render', 'visible', 'rooms', 'terrain', 'models', 'hud', 'card']


def load(level):
    g, q = {}, {}
    for s in open(f'work/slot5/{level}both-frames.txt'):
        w = s.split()
        if s.startswith('G '):
            at = 4 if w[3] == 'new' else 3
            g[len(g)] = dict(zip(parts, [int(x) / 1000 for x in w[at:at + 12]]))
        elif m := re.match(r'Q (\d+) .*both (\d+) (\d+) (\d+) wall (\d+) mix (\d+)', s):
            q[int(m[1])] = [int(x) / 1000 for x in m.groups()[1:]]
    first = len(g) - len(q)
    return [(g[first + n], q[n]) for n in sorted(q) if n > 5 and n % 100 > 2]


def run(level, change):
    out = []
    for g, (c0, c1, wait, wall, mix) in load(level):
        e = wall - c0 - wait  # the engine's time, making the list too
        for k, f in change.items():
            if k == 'list':
                e -= (g['render'] - c0 - wait) * (1 - f)
            elif k != 'draw':
                e -= g[k] * (1 - f)
        d = (c0 + c1 - mix) * change.get('draw', 1) + mix
        out.append(e if d <= e else (e + d) / 2)
    return out, [q[3] for _, q in load(level)]


if __name__ == '__main__':
    change = {k: float(v) for k, v in (a.split('=') for a in sys.argv[1:])}
    for level in '18':
        t, wall = run(level, change)
        for name, v in (('measured', wall), ('by the rule', run(level, {})[0]), ('changed', t)):
            v = sorted(v)
            print(f'level {level} {name:12s} {sum(v) / len(v):5.1f} ms {1000 * len(v) / sum(v):5.1f} a second, '
                  f'90% under {v[int(.9 * len(v))]:5.1f}')
