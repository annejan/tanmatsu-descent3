#!/usr/bin/env python3
"""cmprun.py <run a> <run b>: do two runs of tools/run32.sh play the same game?
State: hash of every object, clock and random numbers, each game frame. Polygons: hash of all that goes to the GPU.
Pictures: pixels that differ (any channel by more than 0, and by more than 16)."""
import glob, os, sys
from PIL import Image, ImageChops
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
a, b = (p if '/' in p else here + '/run/' + p for p in sys.argv[1:3])
def rd(d):
    s = {}; ph = {}
    for l in open(d + '/frames.txt'):
        w = l.split()
        if l.startswith('S '): s[int(w[1])] = (w[2], w[3])
        elif l.startswith('P '): ph[w[1]] = (int(w[5]), int(w[7]))
    return s, ph
(sa, pa), (sb, pb) = rd(a), rd(b)
fr = sorted(set(sa) & set(sb))
print('frames %d and %d' % (len(sa), len(sb)))
for i, n in ((0, 'state'), (1, 'polygons')):
    d = [f for f in fr if sa[f][i] != sb[f][i]]
    print('%-9s differ in %d frames%s' % (n, len(d), ', first at %d' % d[0] if d else ''))
fs = sorted(set(map(os.path.basename, glob.glob(a + '/pics/*.ppm'))) & set(map(os.path.basename, glob.glob(b + '/pics/*.ppm'))))
if fs:
    dn = 0; tot = big = 0; worst = (0, '')
    for f in fs:
        d = ImageChops.difference(Image.open(a + '/pics/' + f), Image.open(b + '/pics/' + f))
        r, g, bl = d.split(); m = ImageChops.lighter(ImageChops.lighter(r, g), bl); h = m.histogram()
        n = sum(h[1:]); k = sum(h[17:]); tot += n; big += k; dn += n > 0; worst = max(worst, (k / 96000, f))
    print('pictures  %d of %d differ; pixels %.3f%%, by more than 16: %.3f%%; worst %.2f%% %s' % (dn, len(fs), tot / len(fs) / 960, big / len(fs) / 960, worst[0] * 100, worst[1]))
print('%-14s %9s %9s   %9s %9s' % ('step', 'heap a', 'peak a', 'heap b', 'peak b'))
for k in pa:
    if k in pb: print('%-14s %9.2f %9.2f   %9.2f %9.2f' % (k, pa[k][0] / 1e6, pa[k][1] / 1e6, pb[k][0] / 1e6, pb[k][1] / 1e6))
