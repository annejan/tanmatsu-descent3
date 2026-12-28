#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""soundgaps.py <frames.txt of a badge run> [<ms ahead at least> <ms at most>]: plays the rule of d3_mix_blocks() over the
measured frames, and says when the speaker would run dry, for how long, and what the long frame did (ms by part, kB read)."""
import sys
PARTS = 'other ai objects music mixer render visible rooms terrain models hud card'.split()
least, most = (float(x) for x in (sys.argv[2:4] + ['0', '9999'][len(sys.argv) - 2:]))
ring = longest = 0.0
longest, playing, n, total, t, ahead, silent = 40.0, 0, 0, 0, 0.0, 0.0, 0.0
out = []
for line in open(sys.argv[1]):
    if line.startswith('P '):
        ring, longest = 200.0, 40.0
        continue
    if not line.startswith('G '):
        continue
    left, right = line.split('|')
    w = left.split()
    ms = int(w[2]) / 1000
    parts = [int(x) / 1000 for x in w[3:] if x.isdigit()]
    if ring < ms:
        n += 1
        silent += ms - ring
        top = sorted(zip(parts, PARTS), reverse=True)[:3]
        out.append((t / 1000, ms, ms - ring, ' '.join(f'{b} {a:.0f}' for a, b in top), right.split()[-1]))
    ring = max(0.0, ring - ms)
    longest = max(longest * .98, min(ms, 120.0))
    ring = max(ring, min(370.0, max(least, min(most, longest * 1.5 + 20))))
    ahead += ring
    t += ms
    total += 1
print(f'{total} frames in {t / 1000:.0f} s: {n} gaps, {silent:.0f} ms of silence, {ahead / total:.0f} ms ahead on average')
for at, ms, dry, what, kb in out:
    print(f'  {at:6.1f} s  frame {ms:4.0f} ms  silent {dry:4.0f} ms  {what}; {kb} kB from the card')
