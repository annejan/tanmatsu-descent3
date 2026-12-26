#!/bin/sh
# Measure one state of upstream/: build, run two plans side by side (one core each, under a minute), compare with <ref>,
# and add a line to results/cuts.tsv.   Usage: tools/check.sh <tag> [ref tag]
here=$(cd "$(dirname "$0")/.." && pwd); cd "$here" || exit 1
tag=$1; ref=$2
./tools/build32.sh > run/b.log 2>&1 || { grep -E "error|undefined" run/b.log | head -20; exit 1; }
cp -f build32/build/Descent3 run/last.bin; echo $tag > run/last.tag
CORE=4 PICS=8 ./tools/run32.sh $tag-1 1 tour,save,load,wait:30,tour,warp:4,tour,exit > run/$tag-1.txt &
CORE=5 PICS=8 ./tools/run32.sh $tag-8 8 tour,save,load,wait:30,tour,exit > run/$tag-8.txt
r8=$?; wait $!; r1=$?
[ $r1 = 0 ] && [ $r8 = 0 ] || { echo "FAILED: level 1 run $r1, level 8 run $r8"; tail -4 run/$tag-1.txt run/$tag-8.txt; exit 1; }
st=$(./tools/static.sh)
python3 - "$tag" "$st" <<'P'
import sys
tag, st = sys.argv[1], int(sys.argv[2])
def ph(f):
    d = {}
    for l in open(f):
        w = l.split()
        if l.startswith('P '): d[w[1]] = (int(w[5]), int(w[7]))
    return d
a, b = ph('run/%s-1/frames.txt' % tag), ph('run/%s-8/frames.txt' % tag)
m = lambda v: '%.2f' % ((v + st) / 1e6)
pk = lambda d, ks: max([d[k][1] for k in d if k in ks] or [0])
g = lambda d, k, i: d.get(k, (0, 0))[i]
play = ('intro', '0-tour', '3-wait-30', '4-tour')
row = [tag, '%.2f' % (st / 1e6), m(pk(a, play)), m(g(a, 'loaded', 1)), m(g(a, '1-save-ok', 1)), m(g(a, '2-load', 1)),
       m(pk(a, ('6-tour',))), m(g(a, '5-warp-4', 1)), m(pk(b, play)), m(g(b, 'loaded', 1)), m(g(b, '2-load', 1))]
hd = 'tag static L1play L1load L1save L1restore L4play L4change L8play L8load L8restore'.split()
print('\t'.join(hd)); print('\t'.join(row))
import os
os.makedirs('results', exist_ok=True); new = not os.path.exists('results/cuts.tsv')
with open('results/cuts.tsv', 'a') as f:
    if new: f.write('# MB (10^6), heap of the engine + static data, highest value in each step; tools/check.sh\n' + '\t'.join(hd) + '\n')
    f.write('\t'.join(row) + '\n')
P
[ -n "$ref" ] && for l in 1 8; do echo "== level $l against $ref"; python3 tools/cmprun.py $ref-$l $tag-$l | head -4; done
rm -rf run/$tag-1/tmp run/$tag-8/tmp
