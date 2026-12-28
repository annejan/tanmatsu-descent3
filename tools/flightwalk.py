#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Random keys, or random buttons of a pad, in the windows of the flight: tools/flightwalk.py keys|pad <seed> [<steps>] > keys.txt
For port/play/d3_keys.c, with one pilot in keytest/user. Level 1 starts, then each step opens the menu when the walk is in
flight for long, moves, chooses or goes back. A note after every 25 steps: no pictures there is a hang. At the end it has to
get back to the flight or the main menu by Esc (Start) alone and to leave by the power button; "the test is at its end" says so.
A walk can also abort the mission and quit the game by the main menu, which ends it early with code 0."""
import random
import sys

pad = sys.argv[1] == 'pad'
random.seed(int(sys.argv[2]))
steps = int(sys.argv[3]) if len(sys.argv) > 3 else 200
UP, DOWN, LEFT, RIGHT, OK, BACK, MENU = ('pad 1000', 'pad 2000', 'pad 4000', 'pad 8000', 'pad 1', 'pad 2', 'pad 200') if pad else (
    'tap e048', 'tap e050', 'tap e04b', 'tap e04d', 'tap 1c', 'tap 1', 'tap 1')
others = ['pad 4', 'pad 8', 'pad 100', 'pad 10', 'pad 20'] if pad else ['tap f', 'tap 39', 'tap 3b', 'tap 2e', 'tap e']
out = ['until Pilot To Use @100', 'wait 4000', 'tap 31', 'wait 1500', 'mark', 'tap 1c', 'wait 4000', 'leave 1 stores: models @90',
       'until view 1 @60', 'wait 1500']
for i in range(steps):
    if i % 12 == 0:
        # Into a window of the menu, wherever the walk is: up to the top, then down to one of the first seven;
        # the last, Abort game, ends in the main menu, and there Quit is near. The walk finds that one by itself now and then
        out += [MENU, 'wait 200'] + [DOWN + ' 40'] * random.randrange(7) + [OK]
    else:
        out.append(random.choices([UP, DOWN, LEFT, RIGHT, OK, BACK, random.choice(others)], [2, 5, 2, 3, 5, 1, 1])[0])
    out.append(f'wait {random.choice([30, 100, 250])}')
    if i % 25 == 24:
        out += [f'note step {i + 1}', f'pic walk{i + 1:03d}']
for i in range(8):
    out += [BACK, 'wait 700']
out += ['wait 3000', 'note back', 'pic back', 'power']
print('\n'.join(out))
