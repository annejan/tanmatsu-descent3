#!/usr/bin/env python3
"""Sums of the Q lines (d3_raster) of frames.txt files: tools/drawsum.py run/q1/frames.txt ...
Means of the counts, then for each way (both cores, one core) the time from picture to picture in milliseconds.
PICS=n: the run kept every n-th picture; the frames that wrote one are left out."""
import os, sys
pics = int(os.environ.get('PICS', 0))
for f in sys.argv[1:]:
    s, n, wall, core, before = {}, 0, {}, {}, None
    for l in open(f):
        if not l.startswith('Q '):
            continue
        w = l.replace('|', ' ').split(); n += 1
        for a, b in zip(w[2:], w[3:]):
            if a.isalpha() and b.isdigit():
                s[a] = s.get(a, 0) + int(b)
        way = 'both' if 'both' in w else 'alone'
        i = w.index(way)
        frame, us = int(w[1]), int(w[w.index('wall') + 1])
        # The line of a flip has the time since the flip before it; a change of way and a kept picture spoil it
        if us and way == before and not (pics and frame % pics < 2):
            wall.setdefault(way, []).append(us / 1000)
            core.setdefault(way, []).append([int(x) / 1000 for x in w[i + 1:i + 4]])
        before = way
    print(f, n, ' '.join(f'{k} {v / n:.0f}' for k, v in s.items() if k not in ('both', 'alone')))
    for way, v in wall.items():
        t = sorted(v)
        c = [sum(x) / len(v) for x in zip(*core[way])]
        print(f'  {way}: {len(v)} pictures, mean {sum(t) / len(t):.1f} ms ({1000 * len(t) / sum(t):.1f} a second), median '
              f'{t[len(t) // 2]:.1f}, 90% under {t[int(.9 * len(t))]:.1f}, longest {t[-1]:.1f}; drawing on core 0 {c[0]:.1f}, '
              f'on core 1 {c[1]:.1f}, waiting {c[2]:.1f}')
