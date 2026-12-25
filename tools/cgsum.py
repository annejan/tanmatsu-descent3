#!/usr/bin/env python3
"""Instructions a frame from a callgrind run of the scout build.
Usage: python3 -I tools/cgsum.py <callgrind.out> <frames measured>
Takes the scout's own functions off the total and prints the top engine functions and a split by source folder."""
import subprocess, sys, re, collections
out, frames = sys.argv[1], int(sys.argv[2])
txt = subprocess.run(['callgrind_annotate', '--threshold=100', '--auto=no', out], capture_output=True, text=True).stdout
total = scout = 0
by = collections.Counter()
rows = []
for line in txt.splitlines():
    m = re.match(r'\s*([\d,]+) \([\d. ]+%\)\s+(.*)$', line)
    if not m:
        continue
    n = int(m.group(1).replace(',', ''))
    what = m.group(2)
    if what.startswith('PROGRAM TOTALS'):
        total = n
        continue
    fn = what.split(':', 1)[1] if ':' in what else what
    if 'scout.cpp' in what or 'scout_tour.cpp' in what or re.match(r'(scout_|mul\(|clip_plane)', fn):
        scout += n
        continue
    f = what.split(':', 1)[0]
    m2 = re.search(r'upstream/([^/]+)/', f)
    key = m2.group(1) if m2 else ('libc/libstdc++/libm' if ('glibc' in f or '/usr/include/c++' in f or 'libstdc' in f or f.startswith('???')) else ('glm' if 'glm' in f else 'other'))
    by[key] += n
    rows.append((n, what))
eng = total - scout
print('total %d, scout instrumentation %d, engine %d' % (total, scout, eng))
print('frames %d: %.2f M instructions a frame (engine, GL driver absent)' % (frames, eng / frames / 1e6))
print('by source folder (M a frame):')
for k, n in by.most_common(14):
    print('  %-22s %6.2f' % (k, n / frames / 1e6))
print('top functions (K a frame):')
for n, what in sorted(rows, reverse=True)[:22]:
    w = re.sub(r'\[/.*\]$', '', what)
    w = re.sub(r'^.*upstream/', '', w)
    print('  %7.0f  %s' % (n / frames / 1e3, w[:120]))
