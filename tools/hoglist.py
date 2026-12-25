#!/usr/bin/env python3
"""List a Descent 3 HOG2 archive by file type: count and bytes.
Usage: python3 -I tools/hoglist.py file.hog [-v]   (-v lists every member)"""
import struct, sys, collections, os

def members(path):
    with open(path, 'rb') as f:
        if f.read(4) != b'HOG2':
            raise SystemExit(path + ': not HOG2')
        n, off = struct.unpack('<II', f.read(8))
        f.seek(68)
        for _ in range(n):
            name, flags, length, ts = struct.unpack('<36sIII', f.read(48))
            yield name.split(b'\0')[0].decode('latin1'), length

for path in [a for a in sys.argv[1:] if a != '-v']:
    by = collections.defaultdict(lambda: [0, 0, 0])
    tot = 0
    for name, length in members(path):
        e = os.path.splitext(name)[1].lower()
        by[e][0] += 1; by[e][1] += length; by[e][2] = max(by[e][2], length)
        tot += length
        if '-v' in sys.argv:
            print('%10d %s' % (length, name))
    print('%s: %d members, %.1f MB' % (os.path.basename(path), sum(v[0] for v in by.values()), tot / 1e6))
    for e, (c, b, m) in sorted(by.items(), key=lambda kv: -kv[1][1]):
        print('  %-6s %5d files %9.2f MB  largest %8d' % (e or '(none)', c, b / 1e6, m))
