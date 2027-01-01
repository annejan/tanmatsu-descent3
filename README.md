# Descent 3 for the Tanmatsu

Descent 3 (Outrage Entertainment, 1999) on the [Tanmatsu](https://tanmatsu.cloud) badge (ESP32-P4, 32 MB PSRAM,
800x480, no graphics chip), from the source that the
[Descent Developers](https://github.com/DescentDevelopers/Descent3) keep. The badge draws every picture in software, at
400x240 shown twice as large.

| Level 12 | Level 8 |
|---|---|
| ![In the cockpit, in a hall with walls of lava](docs/level12.png) | ![In the cockpit, outside over snow](docs/level8.png) |

Pictures of the same engine on a PC, at the badge's 400x240, each pixel drawn twice as wide and high, as on the panel.

Measured on the badge with the builds of 27 and 28 December 2026, in flights by script:

| Level | Pictures a second (average) | Lowest free memory |
|---|---|---|
| 1 | 28 | 8.8 MB |
| 6 | 19 | 7.8 MB |
| 7 | 24 | about 8 MB |
| 8, the heaviest one measured | 15 to 16 | 3.7 MB, while a saved game loads |
| 9 | 19 | 7.8 MB |
| 10 | 14 to 18 | 5.9 MB |

- The start takes 80 to 95 seconds, until the main menu.
- Saving takes 2 to 10 seconds. Loading a saved game takes 20 to 46 seconds. Both were run by script in levels 1, 6, 7, 8
  and 10. A save of level 1 was also loaded in level 2.
- A person flew the training mission and level 1 with the keyboard, a USB mouse and a USB gamepad, with sound and music.
  Saving and loading by hand worked too.
- A person used the menus of 0.1.1 with the badge's keys alone and with a USB gamepad alone, also with the gamepad
  plugged in at the main menu, and flew with the gamepad.
- On a PC, a script flew every level of the campaign and the two secret ones with the same engine. On the badge, levels 2
  to 5 and 11 to 15 were **not** flown. A script ended levels 1 and 8 there and went on to the next one, but no level was
  played to its end by its goals on the badge yet, and nobody has played the campaign to its end.
- Not in this version: multiplayer, the films, and the expansion Mercenary.

## Files of the game

This repository and the app have no file of the game. You need your own copy of Descent 3
([Steam](https://store.steampowered.com/app/273590/Descent_3/) or [GOG](https://www.gog.com/game/descent_3_expansion)).
Copy these files from the game's folder to the folder `descent3` on the SD card, best with a card reader: over USB
500 MB takes about two hours.

```
/sd/descent3/d3.hog                  needed, 194 MB
/sd/descent3/ppics.hog               needed, 6 MB
/sd/descent3/missions/d3.mn3         needed, 78 MB: levels 1 to 4
/sd/descent3/missions/d3_2.mn3       needed, 216 MB: levels 5 to 15 and the secret levels
/sd/descent3/missions/training.mn3   the training mission, 5 MB
/sd/descent3/missions/d3voice1.hog   the voices, 4 MB
/sd/descent3/missions/d3voice2.hog   the voices, 6 MB
/sd/descent3/extra1.hog              Steam only, 0.5 MB
/sd/descent3/extra13.hog             0.3 MB
/sd/descent3/user/                   made by the app: your pilots and saved games
/sd/descent3/tmp/                    made by the app
/sd/descent3/d3-log.txt              made by the app: the log of the last run
/sd/descent3/crash.txt               made by the app: why a run before ended by a crash or a hang
```

- **Steam**: the names and sizes above are those of the Steam edition, the one that was tested. Its `extra.hog` (212 MB)
  belongs to the expansion Mercenary; the tests had it on the card, and the game was not run without it.
- **GOG**: not tested. There `extra.hog` is what Steam calls `extra1.hog`, so copy `extra.hog`. This comes from the
  engine's source, which looks for both names.
- Files from the CDs need the update to version 1.4 first (upstream's `USAGE.md`). Not tested.

When a needed file is not there, the app says which one.

## Install

The app is three files that belong together. The engine is linked against one build of the app, so always copy both of the
same build.

- `descent3.bin`: the app
- `d3.plg`: the engine, in `/sd/descent3/`
- `d3-tanmatsu.hog`: the engine's own texts, in `/sd/descent3/`

Installed from the app repository, the last two are in the app's own folder, and there is nothing to copy but the game.

## Controls

All of them can be changed in the game's menu: Esc or Start, then OPTIONS, CONFIG.

| | Badge or USB keyboard | USB gamepad | USB mouse |
|---|---|---|---|
| Pitch, turn | arrows | right stick | move |
| Forward, back | W, S | left stick up, down | |
| Slide left, right | A, D | left stick, d-pad | |
| Slide up, down | C, X | d-pad | |
| Bank | Q, E | shoulders | |
| Primary, secondary weapon | left, middle part of the space bar | A or right trigger, B or left trigger | left, right |
| Flare, afterburner | F, left Shift | Y, X | middle, - |
| Next primary, secondary weapon | comma, period | stick buttons | wheel |
| Automap, rear view, headlight, countermeasure | Tab, R, H, B | Select | |
| Menu: save, load, options, mission log, guide-bot, abort | Esc | Start | |
| Save, load, options, mission log, guide-bot | Alt+F2, Alt+F3, F2, Shift+Tab, F4 | in the menu | |
| In menus: move, choose, back | arrows, Enter, Esc | d-pad or left stick, A, B | move, left, - |
| On the automap: terrain, back to the ship, upright, close | F1, F2, F3, Esc | X, Y, left stick button, B | |
| Volume; frame rate; back to the launcher | volume keys; F6 (purple diamond); power button | | |

The sound starts at the launcher's volume each time; a change with the volume keys holds until you leave the game.

Saving writes the new game beside the old one first, so a save that is cut off does not take the older one with it.

## Build

You need ESP-IDF 6.0.2 and about 1.5 GB of disk space.

```
git clone --recurse-submodules https://github.com/annejan/tanmatsu-descent3
cd tanmatsu-descent3
tools/getengine.sh               # Descent 3's source with the changes of patches/, and headers
make release DEVICE=tanmatsu     # dist/: the three files
```

`make build PLAY=1` makes the build for tests: it has an app name of its own and reads settings from
`/sd/descent3/d3play.txt`. `host/build.sh play` builds the same engine as a PC program. `NOTES.md` has the measurements and
how the memory was cut from 64 MB to what fits.

## Licence

GPL-3.0-or-later, the engine's licence. `metadata/LICENSE` lists the parts and has every licence text;
`tools/reuse-check.sh` checks the headers. The icon is drawn by `tools/mkicon.py` and has no artwork of the game.
Descent is a trademark of its owner. This project has no connection with the owner.
