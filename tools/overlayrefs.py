#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Who reaches into the levels' scripts, of which only one is in memory (link_plugin.py, --overlay)? Only the table of
d3_modules.cpp and a script itself may: tools/overlayrefs.py build/tanmatsu-play
Reads the relocations of all object files: a section that stays with the engine must not name a symbol of a script."""
import glob, os, re, subprocess, sys
b = sys.argv[1]
objdump = sorted(glob.glob(os.path.expanduser('~/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin/riscv32-esp-elf-objdump')))[-1]
levels = [m[len('.ov_'):].split()[0] for m in open(b + '/d3.plg.ld').read().split('    ') if m.startswith('.ov_')]
bad = n = 0
for f in glob.glob(b + '/esp-idf/descent3/CMakeFiles/d3_engine.dir/**/*.obj', recursive=True):
    own = os.path.basename(f)[len('script_'):-len('.cpp.obj')] if '/script_' in f else None
    if own not in levels and 'd3_modules' in f:
        continue
    where = ''
    for l in subprocess.run([objdump, '-r', f], capture_output=True, text=True).stdout.splitlines():
        if l.startswith('RELOCATION RECORDS FOR'):
            where = l.split('[')[1][:-2]
            continue
        m = re.search(r'm_(level[s0-9]+|trainingmission)(?![0-9]*[a-z])', l) if ' R_RISCV_' in l else None
        name = re.search(r'm_(levels?\d+?|trainingmission)(?=\d*[A-Z_])', l) if ' R_RISCV_' in l else None
        if own in levels:
            hit = f'm_{own}' in l and f'm_{own}' not in where and not where.startswith(('.debug', '.eh_frame', '.init_array'))
        else:
            hit = any(f'm_{x}' in l for x in levels) and not where.startswith('.debug')
        n += 1
        if hit:
            bad += 1
            if bad < 20:
                print(os.path.basename(f), where, l.split()[-1][:90])
print(f'{len(levels)} scripts, {n} references read, {bad} from outside')
sys.exit(bad > 0)
