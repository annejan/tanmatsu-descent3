#!/usr/bin/env python3
"""Milliseconds a picture by function, from the F lines of a simulator run of the engine: enginecost.py run/s8 [lines] [pictures]
instructions, lines of data and lines of code from PSRAM; the cost as in rvsim.c without the first caches' misses."""
import subprocess, sys
d = sys.argv[1]; top = int(sys.argv[2]) if len(sys.argv) > 2 else 40; n = float(sys.argv[3]) if len(sys.argv) > 3 else 101
rows = []
for l in open(d + '/log.txt', errors='replace'):
    if l.startswith('F '):
        _, i, m, c, name = l.split(None, 4)
        rows.append((int(i), int(m), int(c), name.strip()))
names = subprocess.run(['c++filt'], input='\n'.join(r[3] for r in rows), capture_output=True, text=True).stdout.splitlines()
cost = lambda r: (r[0] * 1.3 + (r[1] + r[2]) * 187) / 360e3 / n
tot = [sum(r[k] for r in rows) for k in range(3)]
print(f'all: {cost(tot):.1f} ms = {tot[0]*1.3/360e3/n:.1f} instructions ({tot[0]/n/1e6:.2f} M) + {tot[1]*187/360e3/n:.1f} data ({tot[1]/n:.0f} lines) + {tot[2]*187/360e3/n:.1f} code ({tot[2]/n:.0f} lines)')
for r, name in sorted(zip(rows, names), key=lambda x: -cost(x[0]))[:top]:
    print(f'{cost(r):6.2f} ms  {r[0]/n/1e3:7.0f} k  {r[1]/n:6.0f} data {r[2]/n:5.0f} code  {name.split("(")[0][:70]}')
# And by part of the picture (d3_parts.h): the ten dearest functions of each
parts = ['other', 'ai', 'objects', 'music', 'mixer', 'render', 'visible', 'rooms', 'terrain', 'models', 'hud', 'card']
q = {}
for l in open(d + '/log.txt', errors='replace'):
    if l.startswith('Q '):
        _, k, i, m, c, name = l.split(None, 5)
        q.setdefault(int(k), []).append((int(i), int(m), int(c), name.strip()))
for k, v in sorted(q.items(), key=lambda x: -sum(map(cost, x[1]))):
    t = [sum(r[j] for r in v) for j in range(3)]
    print(f'{parts[k]}: {cost(t):.1f} ms, {t[0]/n/1e3:.0f} k, {t[1]/n:.0f} data, {t[2]/n:.0f} code')
    v = sorted(v, key=lambda r: -cost(r))[:int(sys.argv[4]) if len(sys.argv) > 4 else 10]
    names = subprocess.run(['c++filt'], input='\n'.join(r[3] for r in v), capture_output=True, text=True).stdout.splitlines()
    for r, name in zip(v, names):
        print(f'    {cost(r):5.2f} ms {r[0]/n/1e3:6.0f} k {r[1]/n:5.0f} data {r[2]/n:4.0f} code  {name.split("(")[0][:60]}')
