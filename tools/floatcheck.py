#!/usr/bin/env python3
"""Compares two runs of the same plan whose numbers differ: tools/floatcheck.py <reference folder> <folder>"""
import collections, math, re, sys


def read(d):
    objs, warn, phases, first = {}, collections.Counter(), [], []
    for l in open(d + '/frames.txt'):
        w = l.split()
        if l.startswith('O ') and w[1].isdigit():
            objs[int(w[1])] = (int(w[3]), int(w[5]), int(w[7]), [float(x) for x in w[11:14]], float(w[15]))
        elif l.startswith('P '):
            phases.append((w[1], int(w[3])))
        elif l.startswith('S '):
            first.append(w[2])
    for l in open(d + '/log.txt', errors='replace'):
        m = re.match(r'\s*[\d.]+ ([WEF]) (.*)', l)
        if m and 'REGISTRY' not in l:
            warn[m[1] + ' ' + re.sub(r'\d+(\.\d+)?', '#', m[2])[:80]] += 1
    return objs, warn, phases, first


a, wa, pa, fa = read(sys.argv[1])
b, wb, pb, fb = read(sys.argv[2])
same = next((i for i, (x, y) in enumerate(zip(fa, fb)) if x != y), len(fa))
print(f'{sys.argv[2]}: state equal for {same} frames of {len(fa)} and {len(fb)}; phases ' +
      ('equal' if pa == pb else f'{pa} against {pb}'))
types = 'wall fireball robot shard player weapon viewer powerup debris camera shockwave clutter ghost light coop ' \
        'marker building door room particle splinter dummy observer debug soundsource wind'.split()
name = lambda t: types[t] if t < len(types) else str(t)
ca, cb = (collections.Counter(name(o[0]) for o in s.values() if o[0] != 255) for s in (a, b))
print('  objects', len(a), len(b), 'differ in number:', {k: (ca[k], cb[k]) for k in ca | cb if ca[k] != cb[k]} or 'none')
both = [i for i in a if i in b and a[i][:2] == b[i][:2]]
for kind in ('robot', 'building', 'clutter', 'powerup', 'door'):
    d = sorted(math.dist(a[i][3], b[i][3]) for i in both if name(a[i][0]) == kind)
    s = sum(abs(a[i][4] - b[i][4]) > .5 for i in both if name(a[i][0]) == kind)
    if d:
        print(f'  {kind}: {len(d)}, moved apart > 0.01: {sum(x > .01 for x in d)}, > 1: {sum(x > 1 for x in d)}, > 20: '
              f'{sum(x > 20 for x in d)}, most {d[-1]:.1f}; shields differ {s}; other room {sum(a[i][2] != b[i][2] for i in both if name(a[i][0]) == kind)}')
odd = {k: (wa[k], wb[k]) for k in wa | wb if wa[k] != wb[k]}
print('  log lines that differ in number:', odd or 'none')
