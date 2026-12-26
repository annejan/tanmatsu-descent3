#!/bin/sh
# Compile check of files in work/ (all that differ from <ref>, or the files named), on the cores of the build.
# Usage: tools/syntax.sh <ref> [file.cpp ...]
here=$(cd "$(dirname "$0")/.." && pwd); cd "$here" || exit 1
ref=$1; shift
[ -f run/compdb.json ] || ninja -C build32 -t compdb > run/compdb.json
[ $# = 0 ] && set -- $(git -C work diff --name-only "$ref" | grep '\.cpp$')
python3 - "$here" "$@" <<'P'
import json, sys, subprocess, re
here = sys.argv[1]
db = {}
for e in json.load(open(here + '/run/compdb.json')):
    if e['file'].startswith(here + '/upstream/') and e['file'] not in db: db[e['file']] = e
bad = 0
for f in sys.argv[2:]:
    e = db.get(here + '/upstream/' + f)
    if not e: print('not built:', f); continue
    c = e['command'].replace(here + '/upstream', here + '/work')
    c = re.sub(r'^.*?ccache\s+', '', c); c = re.sub(r' -o \S+', '', c); c = re.sub(r' -M[DTF]\S*( \S+\.(o|d))?', '', c); c = re.sub(r' -c ', ' -fsyntax-only -w ', c)
    r = subprocess.run('taskset -c 4,5 ' + c, shell=True, cwd=e['directory'], capture_output=True, text=True)
    if r.returncode:
        bad = 1; print('\n'.join(l for l in r.stderr.split('\n') if 'error' in l)[:1500])
print('syntax:', 'errors' if bad else 'ok', len(sys.argv) - 2, 'files')
P
