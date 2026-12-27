#!/usr/bin/env python3
"""Cycles of the badge from counts of the simulator: fits the four old ways of drawing, which were timed on the badge.
tools/rv/price.py  (reads run/rv/s1.txt, s8.txt and work/slot4/badge/frames-*-draw1.txt)"""
import numpy as np, sys
badge = {}
for l in '18':
    for s in open(f'work/slot4/badge/frames-{l}-draw1.txt'):
        if s.startswith('R '):
            x = s.split('|')
            badge[l, int(s.split()[1])] = ([int(v) for v in x[1].split()], int(s.split()[3]))
rows = {}
for l in '18':
    for s in open(sys.argv[1 if l == '1' else 2] if len(sys.argv) > 2 else f'run/rv/s{l}.txt'):
        w = s.split()
        rows[l, int(w[0].split('frame')[1]), w[2]] = np.array([float(v) for v in w[3:]])
X, Y, K = [], [], []
def terms(c):  # instructions, L1 misses to internal memory, to L2, to PSRAM, divisions, branches taken
    i, l1, inner, l2, div, br = c
    return [i, inner, l1 - inner, l2, div]
for (l, n, way), c in sorted(rows.items()):
    if way.startswith('old') and (l, n) in badge:
        k = ['old-flat', 'old-tex', 'old-mono', 'old-rgb'].index(way)
        X.append(terms(c)); Y.append(badge[l, n][0][k] * 360.0); K.append((l, n, way))
X, Y = np.array(X), np.array(Y)
import itertools
w = 1 / Y
from numpy.linalg import lstsq
# not below 1 a line, 0 for the rest
best = None
keep = list(range(X.shape[1]))
while True:
    c, *_ = lstsq(X[:, keep] * w[:, None], Y * w, rcond=None)
    if (c >= 0).all(): break
    keep = [k for k, v in zip(keep, c) if v >= 0]
P = np.zeros(X.shape[1]); P[keep] = c
err = X @ P / Y - 1
print('cycles: instruction %.2f, L1 miss inside %.1f, to L2 %.1f, to PSRAM %.1f, division %.1f; error rms %.1f%%, worst %.1f%%' % (*P, 100 * (err**2).mean()**.5, 100 * abs(err).max()))
tot = {}
for (l, n, way), c in rows.items():
    tot.setdefault((l, way), []).append(np.dot(terms(c), P) / 360e3)
for k, v in sorted(tot.items()):
    b = [badge[k[0], n][0][['old-flat', 'old-tex', 'old-mono', 'old-rgb'].index(k[1])] / 1000 for (l, n, way) in rows if l == k[0] and way == k[1] and (l, n) in badge] if k[1].startswith('old') else []
    print('level %s %-9s %5.1f ms' % (*k, np.mean(v)), ' badge %.1f' % np.mean(b) if b else '', 'most %.1f' % max(v))
