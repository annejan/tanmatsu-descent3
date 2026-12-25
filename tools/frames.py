#!/usr/bin/env python3
"""Summarise a scout frame log (run/<name>/frames.txt).
Usage: python3 -I tools/frames.py run/<name>/frames.txt
For a tour, the last frame of every view is taken. Without a tour, every frame after the first 3D frame."""
import sys

def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(p / 100.0 * len(v)))] if v else 0

frames = {}   # game frame -> last render frame fields
tour = []     # (gframe, kind)
notes = []
cpu = {}
for line in open(sys.argv[1]):
    if line.startswith('#'):
        notes.append(line.rstrip())
    elif line.startswith('T'):
        _, g, kind, a, b = line.split()
        tour.append((int(g), int(kind)))
    elif line.startswith('G'):
        _, g, us = line.split()
        cpu[int(g)] = int(us)
    elif line.startswith('F'):
        parts = [p.split() for p in line[1:].split('|')]
        g = int(parts[0][1])
        w, h = map(int, parts[8][0].split('x'))
        frames[g] = dict(polys=int(parts[0][2]), tris=int(parts[0][3]), lm_tris=int(parts[1][1]),
                         blend_tris=int(parts[2][1]), tris2d=int(parts[3][1]),
                         area3d=float(parts[5][0]), area_lm=float(parts[5][1]), area_blend=float(parts[5][2]),
                         area2d=float(parts[5][3]), tex=int(parts[6][0]), tex_px=int(parts[6][1]),
                         lm=int(parts[6][2]), lm_px=int(parts[6][3]),
                         view=(w - 1) * (h - 1) if w % 2 else w * h, badw=int(parts[4][2]), g=g)

def table(title, rows):
    if not rows:
        return
    print('%s: %d frames' % (title, len(rows)))
    print('  %-38s %8s %8s %8s %8s %8s' % ('', 'median', 'p90', 'p99', 'max', 'mean'))
    def line(name, vals, fmt='%8.0f'):
        vals = list(vals)
        print(('  %-38s ' + ' '.join([fmt] * 5)) % (name, pct(vals, 50), pct(vals, 90), pct(vals, 99), max(vals),
                                                     sum(vals) / len(vals)))
    if cpu:
        line('host CPU ms in the game frame', (cpu.get(r['g'], 0) / 1000.0 for r in rows), '%8.2f')
    line('polygons (all)', (r['polys'] for r in rows))
    line('triangles (all)', (r['tris'] for r in rows))
    line('  of them with a lightmap', (r['lm_tris'] for r in rows))
    line('  of them blended (3D)', (r['blend_tris'] for r in rows))
    line('  of them 2D (HUD, text)', (r['tris2d'] for r in rows))
    line('3D area / view area (overdraw)', (r['area3d'] / r['view'] for r in rows), '%8.2f')
    line('  lightmapped part', (r['area_lm'] / r['view'] for r in rows), '%8.2f')
    line('  blended part', (r['area_blend'] / r['view'] for r in rows), '%8.2f')
    line('2D area / view area', (r['area2d'] / r['view'] for r in rows), '%8.2f')
    line('textures bound', (r['tex'] for r in rows))
    line('  their bytes at 16 bit, KB', (r['tex_px'] * 2 / 1024.0 for r in rows))
    line('lightmap pages bound', (r['lm'] for r in rows))
    line('  their bytes at 16 bit, KB', (r['lm_px'] * 2 / 1024.0 for r in rows))

if tour:
    per = tour[1][0] - tour[0][0] if len(tour) > 1 else 1
    ins, outs = [], []
    for g, kind in tour:
        f = frames.get(g + per - 1)
        if f and f['view'] > 0:
            (outs if kind == 2 else ins).append(f)
    table('Tour, views in and at rooms', ins)
    table('Tour, views over the terrain', outs)
else:
    rows = [f for g, f in sorted(frames.items()) if f['area3d'] > 0]
    table('All 3D frames', rows)
for n in notes:
    if not n.startswith('# rframe'):
        print(n)
