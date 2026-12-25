#!/usr/bin/env python3
"""Trial compile of the Descent 3 sources for the badge's compiler (riscv32-esp-elf, -Os), one file at a time.
Not a port: it only answers "does it compile" and "how large is the code".
Usage: python3 tools/rv32.py <compdb.json> <outdir> [--int32-int]
  compdb.json: `ninja -t compdb` of a host build.  --int32-int forces int32_t to int (size measure only).
Writes <outdir>/result.tsv: status, object, first error line."""
import json, os, shlex, subprocess, sys, glob

compdb, out = sys.argv[1], os.path.abspath(sys.argv[2])
force = '--int32-int' in sys.argv
tc = sorted(glob.glob(os.path.expanduser('~/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin')))[-1]
inc = os.path.join(out, 'inc')
os.makedirs(inc, exist_ok=True)
for name in ('SDL3', 'zlib.h', 'zconf.h'):
    if not os.path.lexists(os.path.join(inc, name)):
        os.symlink('/usr/include/' + name, os.path.join(inc, name))
stub = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'rvstub')
base = ['-isystem', stub, '-Os', '-march=rv32imafc_zicsr_zifencei', '-mabi=ilp32f', '-ffunction-sections', '-fdata-sections',
        '-D_GNU_SOURCE', '-isystem', inc, '-w', '-fmax-errors=3']
if force:
    base += ['-U__INT32_TYPE__', '-D__INT32_TYPE__=int', '-U__UINT32_TYPE__', '-D__UINT32_TYPE__=unsigned int',
             '-Wno-builtin-macro-redefined']
res = open(os.path.join(out, 'result.tsv'), 'w')
ok = bad = 0
for e in json.load(open(compdb)):
    src = e['file']
    if not src.endswith(('.cpp', '.c')):
        continue
    args = shlex.split(e['command'])
    cxx = src.endswith('.cpp')
    obj = None
    keep = []
    i = 1
    while i < len(args):
        a = args[i]
        if a in ('-MF', '-MT'):
            i += 2; continue
        if a == '-o':
            obj = args[i + 1]; i += 2; continue
        if a in ('-MD', '-fPIC', '-g', '-O2', '-O3', '-c', '-DNDEBUG') or a == src or a.startswith('-W'):
            i += 1; continue
        keep.append(a); i += 1
    objpath = os.path.join(out, 'obj', obj)
    os.makedirs(os.path.dirname(objpath), exist_ok=True)
    cmd = [os.path.join(tc, 'riscv32-esp-elf-g++' if cxx else 'riscv32-esp-elf-gcc')] + keep + base + \
          ['-DNDEBUG', '-c', src, '-o', objpath]
    if os.path.exists(objpath):
        ok += 1; res.write('ok\t%s\t\n' % obj); continue
    p = subprocess.run(cmd, capture_output=True, text=True, cwd=e['directory'])
    if p.returncode == 0:
        ok += 1; res.write('ok\t%s\t\n' % obj)
    else:
        bad += 1
        err = [l for l in p.stderr.splitlines() if 'error' in l]
        res.write('FAIL\t%s\t%s\n' % (obj, err[0] if err else p.stderr[:200].replace('\n', ' ')))
        with open(objpath + '.err', 'w') as f:
            f.write(p.stderr)
    res.flush()
print('ok %d, failed %d' % (ok, bad))
