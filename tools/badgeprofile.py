#!/usr/bin/env python3
"""Shares of a badge profile by whole function (inlined code counts for the function that holds it), app and plugin.

    tools/badgeprofile.py d3-profile.bin <application.elf> <d3.plg.elf>

Self: where the task was. Under: the function is the program counter, the return address or one of up to 20 code
addresses on the stack; those can be left over from older calls, so that column is an upper bound."""
import bisect, collections, glob, os, struct, subprocess, sys

nm = sorted(glob.glob(os.path.expanduser('~/.espressif/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin/riscv32-esp-elf-nm')))[-1]
table = []
for elf in sys.argv[2:]:
    # A: functions in the chip's ROM, soft double among them
    for l in subprocess.run([nm, '-C', '-n', elf], capture_output=True, text=True, check=True).stdout.splitlines():
        w = l.split(' ', 2)
        if len(w) == 3 and w[0] and w[1] in 'tTwWA' and not w[2].startswith(('.L', '$')):
            table.append((int(w[0], 16), w[2].split('(')[0]))
table.sort()
starts = [t[0] for t in table]


def name(a):
    i = bisect.bisect_right(starts, a) - 1
    return table[i][1] if i >= 0 else '?'


data = open(sys.argv[1], 'rb').read()
self_, under, n = collections.Counter(), collections.Counter(), 0
for i in range(0, len(data) - 91, 92):
    s = struct.unpack_from('<23I', data, i)
    n += 1
    self_[name(s[0])] += 1
    for f in {name(a) for a in (s[0], s[1]) + s[3:] if a}:
        under[f] += 1
print(f'{n} samples\n{"self":>6}{"":42}{"under":>6}')
for (a, x), (b, y) in zip(self_.most_common(32), under.most_common(32)):
    print(f'{100*x/n:5.1f}% {a[:38]:40} {100*y/n:5.1f}% {b[:44]}')
