#!/usr/bin/env python3
"""Badge milliseconds against PC instructions, phase by phase.

    tools/badgerate.py <frames.txt of the badge> [<frames.txt of the PC, same d3run.txt>]

The PC's file comes from host/run.sh. The badge does not play the same frames bit for bit, so only whole phases
are compared. Time on the card is taken out before the division."""
import collections, sys

PARTS = 'other ai objects music mixer render visible rooms terrain models hud card'.split()


def phases(path):
    out, now = collections.OrderedDict(), []
    for l in open(path):
        w = l.split()
        if l.startswith('G '):
            new = w[3] == 'new'
            at = 4 if new else 3
            ins = int(w[at + 12][1:]) if w[at + 12].startswith('i') else 0
            now.append((int(w[2]), new, [int(x) for x in w[at:at + 12]], ins))
        elif l.startswith('P '):
            out[w[1]], now = now, []
    if now:
        out['(cut off)'] = now
    return out


def quantile(v, q):
    v = sorted(v)
    return v[min(len(v) - 1, int(q * len(v)))] / 1000 if v else 0


badge = phases(sys.argv[1])
pc = phases(sys.argv[2]) if len(sys.argv) > 2 else {}
for name, fr in badge.items():
    if not fr:
        continue
    n = len(fr)
    us = [f[0] for f in fr]
    dry = [f[0] - f[2][11] for f in fr]
    print(f'{name}: {n} frames, mean {sum(us)/n/1000:.1f} ms, median {quantile(us, .5):.1f}, 90% under '
          f'{quantile(us, .9):.1f}, longest {max(us)/1000:.0f}; without the card: median {quantile(dry, .5):.1f}')
    print('   parts, mean ms: ' + ' '.join(f'{p} {sum(f[2][i] for f in fr)/n/1000:.1f}' for i, p in enumerate(PARTS)))
    still = [f[0] for f in fr if not f[1]]
    if 0 < len(still) < n:
        print(f'   view point not new: median {quantile(still, .5):.1f} ms, 90% under {quantile(still, .9):.1f}')
    ref = pc.get(name)
    if ref and sum(f[3] for f in ref):
        m = sum(f[3] for f in ref) / len(ref) / 1e6
        print(f'   PC {m:.2f} M instructions a frame ({len(ref)} frames): {sum(dry)/n/1000/m:.1f} ms per million')
