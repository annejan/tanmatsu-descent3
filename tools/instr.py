#!/usr/bin/env python3
"""Instructions a game frame of a PC run of the badge's engine: tools/instr.py run/h8/frames.txt"""
import re, statistics as st, sys
for f in sys.argv[1:]:
    phase, v = [], {}
    cur = 'intro'
    n = 0
    for l in open(f):
        if l[0] == 'G':
            m = re.search(r' i(\d+)', l)
            k = 'new' if ' new ' in l else 'still'
            phase.append((int(m[1]), k))
        elif l.startswith('P '):
            name = l.split()[1]
            if len(phase) > 5:
                for kind in ('new', 'still'):
                    x = sorted(i for i, k in phase if k == kind)
                    if x:
                        print(f"{f} {name:10} {kind:5} {len(x):4} frames: median {st.median(x)/1e6:6.2f} M, mean {st.mean(x)/1e6:6.2f}, 90% under {x[int(.9*len(x))]/1e6:6.2f}, most {x[-1]/1e6:6.2f}")
            phase = []
