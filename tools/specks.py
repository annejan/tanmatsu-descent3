#!/usr/bin/env python3
"""Pixels that are bright in a picture and dark all around: tools/specks.py old-run new-run
Counts pixels of the new run that are far brighter than every pixel in 5x5 around the same place of the old run."""
import glob, os, sys
import numpy as np
def ppm(f):
    b = open(f, 'rb').read(); h, d = b.split(b'255\n', 1)
    w, k = map(int, h.split()[1:3])
    return np.frombuffer(d, np.uint8).reshape(k, w, 3).astype(int)
total = 0
for f in sorted(glob.glob(sys.argv[2] + '/pic*.ppm')):
    a, b = ppm(os.path.join(sys.argv[1], os.path.basename(f))), ppm(f)
    p = np.pad(a, ((2, 2), (2, 2), (0, 0)), 'edge')
    most = np.max([p[y:y + a.shape[0], x:x + a.shape[1]] for y in range(5) for x in range(5)], axis=0)
    n = int(((b - most).max(axis=2) > 60).sum())
    total += n
    if n:
        print(os.path.basename(f), n)
print('specks', total)
