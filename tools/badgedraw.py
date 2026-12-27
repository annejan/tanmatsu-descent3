#!/usr/bin/env python3
"""What drawing cost, from a run with D3_DRAW (port/plugin/d3_draw.cpp): tools/badgedraw.py <frames.txt>
The engine's own time is the frame less the part "render", which holds the drawing."""
import sys

engine, draw = [], []
for l in open(sys.argv[1]):
    w = l.split()
    if l.startswith('G '):
        at = 4 if w[3] == 'new' else 3
        parts = [int(x) for x in w[at:at + 12]]
        engine.append((int(w[2]) - parts[5], int(w[2]), parts[11]))
    elif l.startswith('R '):
        way = [int(x) for x in l.split('|')[1].split()]
        copy, wait, kind = l.split('|')[2].split()
        draw.append((kind, dict(zip(w[2:15:2], map(int, w[3:16:2]))), way, int(copy), int(wait)))
engine = engine[-len(draw):]


def line(name, v):
    v = sorted(v)
    print(f'  {name:34s} mean {sum(v) / len(v) / 1000:7.1f}  median {v[len(v) // 2] / 1000:7.1f}  90% under '
          f'{v[int(len(v) * .9)] / 1000:7.1f}  most {v[-1] / 1000:7.1f} ms')


for kind in ('all', 'both', 'alone'):
    k = [(e, d) for e, d in zip(engine, draw) if d[0] == kind and d[1]['polys'] > 5]
    if not k:
        continue
    n = len(k)
    mean = lambda key: sum(d[1][key] for _, d in k) / n
    print(f'{kind}: {n} frames; a frame: {mean("polys"):.0f} polygons, {mean("spans"):.0f} spans in bands, '
          f'{mean("tested") / 1000:.0f} k pixels tested ({mean("tested") / 96000:.2f} pictures), {mean("written") / 1000:.0f} k written')
    line('engine without drawing', [e[0] for e, _ in k])
    line('engine without drawing and card', [e[0] - e[2] for e, _ in k])
    line('hand-over and clipping', [d[1]['us'] for _, d in k])
    for i, name in enumerate(('flat', 'textured', 'textured, one light', 'textured, coloured light')):
        v = [d[2][i] for _, d in k]
        if any(v):
            line(name, v)
            print(f'  {"":34s} {sum(v) * 1000 / sum(d[1]["tested"] for _, d in k):.0f} ns a pixel tested')
    line('of it: copy to PSRAM', [d[3] for _, d in k])
    if kind == 'both':
        line('engine waits for the other core', [d[4] for _, d in k])
        line('whole frame', [e[1] for e, _ in k])
