#!/usr/bin/env python3
"""Mean of the Q lines (new renderer) of frames.txt files: tools/drawsum.py run/q1/frames.txt ..."""
import sys
for f in sys.argv[1:]:
    s, n = {}, 0
    for l in open(f):
        if l.startswith('Q '):
            w = l.replace('|', ' ').split(); n += 1
            for a, b in zip(w[2:], w[3:]):
                if a.isalpha() and b.isdigit():
                    s[a] = s.get(a, 0) + int(b)
    print(f, n, ' '.join(f'{k} {v / n:.0f}' for k, v in s.items()))
