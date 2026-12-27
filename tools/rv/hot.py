#!/usr/bin/env python3
"""Disassembly of one function with the counts of a simulator run: tools/rv/hot.py run/rv/<frame> <part of the name> [least]"""
import glob, os, subprocess, sys
d, want = sys.argv[1:3]
least = int(sys.argv[3]) if len(sys.argv) > 3 else 1
b = sorted(glob.glob(os.path.expanduser('~/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin/riscv32-esp-elf-objdump')))[-1]
hist = {int(l.split()[0], 16): l.split()[1:] for l in open(d + '/rvsim.hist')}
on = False; total = {}; cur = ""; ONE = os.environ.get("LINES")
for l in subprocess.run([b, '-dl', '--no-show-raw-insn', os.path.dirname(d) + '/replay.elf'], capture_output=True, text=True).stdout.splitlines():
    if l.endswith('>:'):
        on = want in l
    if not on:
        continue
    w = l.split(':')[0].strip()
    try:
        n = hist.get(int(w, 16), ['0', '0'])
    except ValueError:
        if ".cpp:" in l or ".h:" in l: cur = l.split("/")[-1].split(" ")[0]
        continue
    if int(n[0]) >= least:
        total[cur]=total.get(cur,0)+int(n[0]); ONE or print(f'{n[0]:>8} {n[1]:>5} {l.strip()}')
if ONE:
    for k, v in sorted(total.items(), key=lambda x: -x[1])[:45]:
        print(f"{v:>9} {k}")
