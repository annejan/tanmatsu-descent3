#!/usr/bin/env python3
"""levels.py: chunk sizes and room pool numbers of every campaign level, straight from the mission hogs (read only)."""
import glob, os, struct
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
print('%-14s %5s %6s %6s %7s %6s %8s  %s' % ('level', 'rooms', 'faces', 'verts', 'fverts', 'portal', 'pool new', 'largest chunks (kB)'))
for hog in sorted(glob.glob(here + '/gamedata/**/d3*.mn3', recursive=True)):
    with open(hog, 'rb') as f:
        f.read(4); n, off = struct.unpack('<II', f.read(8)); f.seek(68); m = []
        for _ in range(n):
            name, fl, ln, ts = struct.unpack('<36sIII', f.read(48)); m.append((name.split(b'\0')[0].decode('latin1'), off, ln)); off += ln
        for name, o, ln in m:
            if not name.lower().endswith('.d3l'): continue
            f.seek(o); d = f.read(ln)
            ver = struct.unpack_from('<I', d, 4)[0]
            p = d.find(b'TXNM')
            ch = {}; r = None
            while p + 8 <= len(d):
                t = d[p:p + 4]; s = struct.unpack_from('<I', d, p + 4)[0]
                if t == b'ROOM' and ver >= 85: r = struct.unpack_from('<5I', d, p + 8)
                ch[t.decode('latin1')] = s
                if s < 4: break
                p += 4 + s
            nr, nv, nf, nfv, np = r if r else (0,) * 5
            print('%-14s %5d %6d %6d %7d %6d %8.2f  %s' % (name, nr, nf, nv, nfv, np, (nf * 44 + nv * 12 + nfv * 12 + np * 32) / 1e6,
                  ' '.join('%s %d' % (k, v / 1000) for k, v in sorted(ch.items(), key=lambda x: -x[1])[:7])))
