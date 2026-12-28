#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Time by source line below one function: EXE=... tools/hostlines.py run/x/samples.txt do_fvi_terrain"""
import bisect, collections, os, subprocess, sys
exe = os.environ.get('EXE') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '../build-host/d3host')
syms = []
for l in subprocess.run(['nm', '-C', '--defined-only', exe], capture_output=True, text=True).stdout.splitlines():
    a, t, n = l.split(None, 2)
    if t in 'tTwW':
        syms.append((int(a, 16), n.split('(')[0]))
syms.sort()
adr = [a for a, _ in syms]
def name(x):
    a = int(x, 16)
    return syms[bisect.bisect_right(adr, a) - 1][1] if a < 0x10000000 else 'libc'
leaf, n = collections.Counter(), 0
for l in open(sys.argv[1]):
    c = l.split()
    n += 1
    if sys.argv[2] in [name(x) for x in c]:
        leaf[c[0]] += 1
own = [a for a in leaf if int(a, 16) < 0x10000000]
if not own:
    sys.exit('no samples in ' + sys.argv[2])
r = subprocess.run(['addr2line', '-e', exe] + own, capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout.split('\n')
lines = collections.Counter()
for a, w in zip(own, r):
    lines[name(a) + ' ' + os.path.basename(w.split(' ')[0])] += leaf[a]
for k, v in lines.most_common(int(sys.argv[3]) if len(sys.argv) > 3 else 40):
    print(f'{100 * v / n:5.2f}%  {k}')
