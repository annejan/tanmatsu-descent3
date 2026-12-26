#!/bin/sh
# Every campaign level with the build as it is: load, tour, save, load the save, exit.  Two at a time.
# Usage: tools/all.sh <tag> [game args]   Result: results/<tag>.tsv.  LEVELS="1 2 .." STRIDE=16
here=$(cd "$(dirname "$0")/.." && pwd); cd "$here" || exit 1
tag=$1; shift
one() { CORE=$1 STRIDE=${STRIDE:-16} ./tools/run32.sh "$tag-L$2" "$2" tour,save,load,wait:30,exit $ARGS > "run/$tag-L$2.txt" 2>&1 || echo "level $2 failed"; rm -rf "run/$tag-L$2/tmp"; }
ARGS=$*
set -- ${LEVELS:-1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17}
(while [ $# -gt 0 ]; do one 4 "$1"; shift; [ $# -gt 0 ] && shift; done) &
shift; (while [ $# -gt 0 ]; do one 5 "$1"; shift; [ $# -gt 0 ] && shift; done) &
wait
python3 - "$tag" "$(./tools/static.sh $BIN)" ${LEVELS:-1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17} <<'P'
import sys, re, os
tag, st = sys.argv[1], int(sys.argv[2]); out = []
for l in sys.argv[3:]:
    f = 'run/%s-L%s/frames.txt' % (tag, l); d = {}; B = []; M = ''
    if not os.path.exists(f): continue
    for x in open(f):
        w = x.split()
        if x[:2] == 'P ': d[w[1]] = (int(w[5]), int(w[7]), int(w[9]))
        elif x[:2] == 'B ': B.append((int(w[5]), int(w[7]), int(w[11]) if len(w) > 11 else 0))
        elif x[:2] == 'M ' and not M: M = x.strip()
    if '0-tour' not in d: out.append([l, 'failed']); continue
    t = lambda k: '%.2f' % ((max(d[q][1] for q in k if q in d) + st) / 1e6)
    b = sorted(x[1] for x in B); n = len(b) or 1
    out.append([l, t(['intro', '0-tour', '3-wait-30']), t(['loaded']), t(['1-save-ok', '1-save']) if any(k.startswith('1-save') for k in d) else '-', t(['2-load']) if '2-load' in d else '-',
                str(d['0-tour'][2]), '%.2f' % (sum(x[0] for x in B) / n), '%.1f' % (sum(b) / n / 1e3), '%.0f' % (b[-1] / 1e3 if b else 0), '%.2f' % (sum(x[2] for x in B) / n), M])
os.makedirs('results', exist_ok=True)
h = 'level play load save restore blocks pageins/frame kB/frame worst_kB lightmaps/frame holds'.split()
s = '# MB (10^6): peak heap of the engine in each step + %.2f static; tools/all.sh\n' % (st / 1e6) + '\n'.join('\t'.join(r) for r in [h] + out) + '\n'
open('results/%s.tsv' % tag, 'w').write(s); print(s)
P
