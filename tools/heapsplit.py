#!/usr/bin/env python3
"""heapsplit.py <dump> [top] [binary]: live heap bytes by call stack (upstream renderer/scout_heap.cpp), grouped by the
first function outside the allocator helpers.  heapsplit.py <dump> <top> <binary> stacks: the call stacks as well."""
import collections, os, subprocess, sys
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
dump = sys.argv[1]; top = int(sys.argv[2]) if len(sys.argv) > 2 else 40
exe = sys.argv[3] if len(sys.argv) > 3 else here + '/build32/build/Descent3'
full = len(sys.argv) > 4
base = None; end = 0; rows = []
for l in open(dump):
    if l.startswith('#'):
        if len(l.split()) > 6 and l.split()[6].endswith(('/build/Descent3', '.bin')):
            a = l[2:].split()[0].split('-')
            base = int(a[0], 16) if base is None else base
            end = max(end, int(a[1], 16))
        continue
    w = l.split(); rows.append((int(w[0]), int(w[1]), [int(x, 16) if x != '(nil)' else 0 for x in w[2:]]))
if base is None: base, end = 0x8048000, 0x9000000  # not PIE
addrs = sorted({x for r in rows for x in r[2] if base <= x < end})
out = subprocess.run(['addr2line', '-f', '-C', '-s', '-e', exe], input='\n'.join(hex(x - 1 - (0 if base == 0x8048000 else base)) for x in addrs), capture_output=True, text=True).stdout.splitlines()
name = {x: (out[2 * i].split('(')[0], out[2 * i + 1]) for i, x in enumerate(addrs)}
skip = ('mem_', 'std::', '__', 'operator', 'void std', 'bm_AllocateMemory', 'strdup', 'RoomMemAlloc', 'float*', 'char*', 'int*', 'cfopen', 'open_file')
g = collections.Counter(); n = collections.Counter(); st = collections.defaultdict(collections.Counter)
for b, c, ra in rows:
    fs = [name[x][0] + ' ' + name[x][1] if x in name else 'lib' for x in ra if x]
    k = next((f for f in fs if f != 'lib' and not f.startswith(skip)), 'lib')
    k = k.split(' ')[0] if not full else k
    g[k] += b; n[k] += c; st[k][' < '.join(fs[:6])] += b
print('total %.2f MB in %d blocks' % (sum(g.values()) / 1e6, sum(n.values())))
for k, b in g.most_common(top):
    print('%8.3f MB %6d  %s' % (b / 1e6, n[k], k))
    if full:
        for s, c in st[k].most_common(3): print('             %8.3f  %s' % (c / 1e6, s))
