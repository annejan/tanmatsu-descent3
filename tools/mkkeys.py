#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the key script of the badge test with nobody at it, for port/play/d3_keys.c:
tools/mkkeys.py [<seconds of flight in level 1> <in the second level> <second level>] [--walk] > keys.txt
A new pilot, the menus, level 1 by its briefing and a flight (over 60 s: with a save and a load); then the second level by
the game's own level list, flight, save, load, the end of that level with its results and the briefing after it, the next
level, the power button. The robots of these levels kill a ship that flies blind, so it types the game's own word against
that, `burgergod` (it holds in the next level too), and `moreclang` for the level list. The energy before the save, after
more shots and after the load says whether the load did it.

It waits only for lines that the port writes itself: of the engine's own lines from one place in the code the log keeps the
first three (d3_log_line() in port/plugin/d3_main.cpp), so a later one never comes."""
import sys
walk = '--walk' in sys.argv  # play9's heap walks from the main menu to the end of level 1,
# and none after it; then without the shots after the save and the pages after the level
if walk:
    sys.argv.remove('--walk')
one, two, level = (int(x) for x in (sys.argv[1:] + ['120', '90', '8'][len(sys.argv) - 1:]))
W, S, A, D, ESC, ENTER, UP, DOWN, LEFT, RIGHT = '11', '1f', '1e', '20', '1', '1c', 'e048', 'e050', 'e04b', 'e04d'
out = []
p = lambda *lines: out.extend(lines)


def fly(seconds, name):
    # Forward most of the time, a turn after each leg, shots; every 30 s a note
    p('note before ' + name)
    legs = [(RIGHT, 500), (LEFT, 900), (UP, 250), (RIGHT, 800), (DOWN, 250), (LEFT, 400)]
    t, i, noted = 0.0, 0, 0
    while t < seconds:
        turn, ms = legs[i % len(legs)]
        p(f'key {W} down', 'wait 1500', 'bar L 400', 'wait 300', f'key {W} up', f'tap {turn} {ms}')
        t += 1.5 + .55 + .3 + ms / 1000 + .15
        if i % 5 == 4:
            p(f'tap {A} 500', f'tap {S} 600')
            t += 1.4
        i += 1
        if t - noted >= 30:
            noted = t
            p(f'note {name} at {t:.0f} s')
    p('pic ' + name.replace(' ', '-') + '-flown')


def save_and_load(slot, name):
    p('bar L 1500', 'wait 1500', f'note {name} before the save')
    p('key 38 down', 'tap 3c', 'key 38 up', 'wait 3000')
    p(*[f'tap {DOWN}'] * slot)
    p(f'tap {ENTER}', 'wait 2000', f'type test{slot}', 'wait 500', f'pic save{slot}', f'tap {ENTER}', 'wait 8000')
    p(f'file user/savegame/saveg00{slot}', f'note {name} after the save')
    if not walk:
        p('bar L 5000', 'wait 1500', f'note {name} after more shots')
    p('key 38 down', 'tap 3d', 'key 38 up', 'wait 3000')
    p(*[f'tap {DOWN}'] * slot)
    p(f'pic load{slot}', 'mark', f'tap {ENTER}', 'until stores: models @90', 'until view 1 @60', 'wait 2000')
    p(f'note {name} after the load', f'pic loaded{slot}')


p('until Found 0 pilots @150', 'note menu', *['walk on'] * walk, 'wait 5000', 'type badge', f'tap {ENTER}', 'wait 3000', *[f'tap {DOWN}'] * 3,
  f'tap {ENTER}', 'wait 5000', 'pic mainmenu', f'tap {ENTER}', 'until ship: @90', 'wait 2000', f'tap {ESC}', 'until Game paused @20',
  'wait 2000', *[f'tap {DOWN}'] * 8, f'tap {ENTER}', 'wait 1500', 'mark', f'tap {ENTER}', 'wait 8000', 'pic briefing', f'leave {ESC} stores: models @90', 'until view 1 @60', 'wait 1500')
p('type burgergod', 'wait 1000', 'pic code1')
fly(one, 'level 1')
if one > 60:
    save_and_load(0, 'level 1')
if walk:
    p('walk off', 'note level 1 flown, walks off')
p('type moreclang', 'wait 3000', *[f'tap {DOWN}'] * (level - 1), 'pic levels', 'mark', f'tap {ENTER}', 'wait 15000', 'note debriefing',
  'pic debriefing', f'leave {ESC} stores: models @120', 'until view 1 @90', 'wait 1500')
fly(two, f'level {level}')
save_and_load(1, f'level {level}')
# The end of the level as its script says it, the results, every page of what comes then, and the next level
p('level end', 'wait 6000', 'note results', 'pic results', 'mark', 'bar M 80', 'wait 12000', 'note page 0', 'pic page0')
for n in range(1, 1 if walk else 9):
    p(f'tap {RIGHT} 60', 'wait 2000', f'note page {n}', f'pic page{n}')
p(f'leave {ESC} stores: models @120', 'until view 1 @90', 'wait 1500')
fly(30, f'level {level + 1}')
p('power')
print('\n'.join(out))
