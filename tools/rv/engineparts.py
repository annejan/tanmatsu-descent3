#!/usr/bin/env python3
"""The parts of a picture on the simulator beside the badge's: engineparts.py <sim frames.txt> [<badge frames.txt>...]
Mean of the pictures that all files have; the clock of the simulator is a model (rvsim.c, cost[])."""
import sys
parts = ['other', 'ai', 'objects', 'music', 'mixer', 'render', 'visible', 'rooms', 'terrain', 'models', 'hud', 'card']
def load(f):
    g = []
    for s in open(f):
        w = s.split()
        if s.startswith('G '):
            at = 4 if w[3] == 'new' else 3
            g.append([int(x) / 1000 for x in w[at:at + 12]])
        elif s.startswith('P ') and 'wait' in s:
            g = []  # the flight starts
    return g
all_ = [load(f) for f in sys.argv[1:]]
n = min(map(len, all_)) - 1
print(f'{n} pictures ' + ' '.join(f'{p:>8}' for p in parts) + '      sum')
for f, g in zip(sys.argv[1:], all_):
    m = [sum(x[k] for x in g[5:n]) / (n - 5) for k in range(12)]
    print(f'{f[-14:]:14}' + ' '.join(f'{v:8.2f}' for v in m) + f'{sum(m):9.1f}')
