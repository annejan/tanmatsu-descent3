#!/usr/bin/env python3
"""Profile of a PC run with D3_PROFILE: tools/hostprofile.py run/x/samples.txt [function whose callers to show]
Self share by function, then share with callees (functions on the call chain)."""
import bisect, collections, os, subprocess, sys
exe = os.environ.get('EXE') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '../build-host/d3host')
syms = []
for l in subprocess.run(['nm', '-C', '--defined-only', exe], capture_output=True, text=True).stdout.splitlines():
    a, t, n = l.split(None, 2)
    if t in 'tTwW':
        syms.append((int(a, 16), n.split('(')[0]))
syms.sort()
adr = [a for a, _ in syms]
def name(a):
    i = bisect.bisect_right(adr, a) - 1
    return syms[i][1] if i >= 0 and a < 0x10000000 else 'libc/libm'
self_, incl, callers = collections.Counter(), collections.Counter(), collections.Counter()
n = 0
want = sys.argv[2] if len(sys.argv) > 2 else None
for l in open(sys.argv[1]):
    c = [name(int(x, 16)) for x in l.split()]
    if not c:
        continue
    n += 1
    self_[c[0]] += 1
    for f in set(c):
        incl[f] += 1
    if want in c:
        callers[' < '.join(c[c.index(want):][:5])] += 1
print(n, 'samples')
if want:
    for k, v in callers.most_common(15):
        print(f'{100*v/n:5.1f}%  {k}')
else:
    for (a, x), (b, y) in zip(self_.most_common(40), incl.most_common(40)):
        print(f'{100*x/n:5.1f}% {a[:52]:52} | {100*y/n:5.1f}% {b[:52]}')
