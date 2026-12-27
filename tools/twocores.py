#!/usr/bin/env python3
"""Pictures a second with the engine on core 0 and the drawing on core 1, core 0 helping when it is done, estimated
frame by frame from the badge's times of slot 4 (work/slot4/badge) and the simulator's price of the new renderer.
What each part gives when it takes half its time. SHARE: how much slower drawing is while the engine runs."""
import os
parts = ['other', 'ai', 'objects', 'music', 'mixer', 'render', 'visible', 'rooms', 'terrain', 'models', 'hud', 'card']
SHARE = float(os.environ.get('SHARE', 1.2))
new = {'1': 32.2 / 55.4, '8': 31.0 / 62.3}  # drawing: simulator / the old way on the badge, same ten pictures
ENGINE = float(os.environ.get('ENGINE', 1.04))  # how much slower the engine is while the other core draws
MIX = int(os.environ.get('MIX', 0))  # 1: the sound is added up on core 1
panel = float(os.environ.get('PANEL', 0))
def load(l):
    g, r = [], []
    for s in open(f'work/slot4/badge/frames-{l}-draw1.txt'):
        w = s.split()
        if s.startswith('G '):
            at = 4 if w[3] == 'new' else 3
            g.append(dict(zip(parts, [int(x) / 1000 for x in w[at:at + 12]])))
        elif s.startswith('R '):
            r.append((int(w[w.index('us') + 1]) / 1000, int(s.split('|')[1].split()[3]) / 1000))
    return list(zip(g[-len(r):], r))
def run(l, half=None):
    out, before = [], 0
    for g, (hand, old) in load(l):
        e = sum(v * (.5 if k == half else 1) for k, v in g.items() if k != 'render' and not (MIX and k == 'mixer')) * ENGINE
        e += (hand + 1.5) * (.5 if half == 'list' else 1)
        d = before * SHARE + panel + (g['mixer'] * SHARE * (.5 if half == 'mixer' else 1) if MIX else 0)
        out.append(e if d <= e else (e + d) / 2)
        before = old * new[l] * (.5 if half == 'pixels' else 1)
    return out[1:]
for l in '18':
    base = None
    for half in (None, 'pixels', 'objects', 'hud', 'other', 'rooms', 'models', 'mixer', 'card', 'visible', 'terrain', 'list'):
        t = sorted(run(l, half))
        m = sum(t) / len(t)
        base = base or m
        print(f'level {l} {"now" if not half else half + " halved":16s} mean {m:5.1f} ms {1000 / m:5.1f} a second, '
              f'90% under {t[int(.9 * len(t))]:5.1f}, saves {base - m:4.1f}')
