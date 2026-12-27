#!/usr/bin/env python3
"""Who calls the soft double of the ROM and of the C library: from the samples of a badge profile.

    tools/romcallers.py d3-profile.bin <application.elf> <d3.plg.elf>

For each sample outside the plugin: the address in the ROM or app, and the first plugin function among the return
address and the stack's code addresses. Names in the ROM come from the plugin's own symbol list (absolute symbols)."""
import bisect, collections, glob, os, struct, subprocess, sys
nm = sorted(glob.glob(os.path.expanduser('~/.espressif/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin/riscv32-esp-elf-nm')))[-1]
def syms(elf, kinds):
    t = []
    for l in subprocess.run([nm, '-C', elf], capture_output=True, text=True, check=True).stdout.splitlines():
        w = l.split(' ', 2)
        if len(w) == 3 and w[0] and w[1] in kinds and not w[2].startswith(('.L', '$')):
            t.append((int(w[0], 16), w[2].split('(')[0]))
    t.sort(); return t
app = syms(sys.argv[2], 'tTwWA')
plg = [x for x in syms(sys.argv[3], 'tTwW') if 0x48000000 <= x[0] < 0x4a000000]
ka, kp = [x[0] for x in app], [x[0] for x in plg]
lo, hi = plg[0][0], plg[-1][0] + 0x400
def nam(t, k, a): return t[bisect.bisect_right(k, a) - 1][1]
d = open(sys.argv[1], 'rb').read()
fn, pair, n = collections.Counter(), collections.Counter(), 0
for i in range(0, len(d) - 91, 92):
    s = struct.unpack_from('<23I', d, i); n += 1
    if lo <= s[0] < hi or (s[2] & 255) > 1: continue
    f = nam(app, ka, s[0])
    if 0x4fc00000 <= s[0] < 0x4fd00000: f = 'ROM ' + f
    c = next((nam(plg, kp, a) for a in (s[1],) + s[3:] if lo <= a < hi), '-')
    fn[f] += 1; pair[f, c] += 1
for f, c in fn.most_common(30): print(f'{100*c/n:5.1f}%  {f}')
print()
for (f, c), k in pair.most_common(45): print(f'{100*k/n:5.1f}%  {f[:40]:42}{c}')
