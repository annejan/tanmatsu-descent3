# Changelog

## 0.1.5

- With a Stadia controller each trigger also did what the other one does: the primary and the secondary weapon fired together.
  Now the right trigger fires the primary weapon and the left one the secondary. Other controllers did not have this fault.
- The common code of the badge's ports is its version 0.4.3. In the game itself nothing changed.

Tested on a PC with the reports of a real Stadia controller, in the port kit's own test. Not played by hand.

## 0.1.4

- The sound starts at the volume that you set in the launcher, for the speaker or for headphones. Before, it always started at
  the highest. The volume keys change it until you leave the game, as before; the game does not store it. The volumes of
  effects and music in the options are another thing, and they are kept.
- The licence file of the app has the notice of the motion sensor's driver, which was missing.
- The app is built with ESP-IDF v6.1.1, and the common code of the badge's ports is its version 0.4.2. In the game itself
  nothing changed.
- Pilots, saved games and settings of the older versions stay as they are.

## 0.1.3

- A briefing, the windows to save and to load, and the main menu with the music off can stay open as long as you like. Before,
  the game went back to the launcher after four minutes there, and what was not saved was lost.
- A start that hangs ends in the launcher, after 20 seconds in most of its steps. Before, the badge stayed there until you
  switched it off.
- After a crash or a hang the next start writes `/sd/descent3/crash.txt`. Send that file with a report of the problem.
- Pilots, saved games and settings of the older versions stay as they are.

## 0.1.2

- Volume, brightness, detail and the other settings are kept when the game starts again. Before, they were lost.
- Esc (gamepad: Start) in flight opens a menu: resume, save, load, options, mission log, guide-bot, keys and abort. Before,
  Esc asked at once whether to abort, and the other windows needed a function key.
- Every window of the flight works with the badge's keys alone and with a gamepad alone. On the automap, B closes it.
- Esc in one screen of the mission log leaves that screen only.
- The controls' "?" buttons, which clear a key or invert an axis, can be reached with the arrow keys and the d-pad.
- The list of missions has each mission once.
- Pictures go to the screen in smaller pieces, against light blue blinks.

## 0.1.1

- The main menu, lists, sliders and text boxes show where the focus is.
- Arrow keys and the gamepad's d-pad reach every control of a page. Before, they stayed within a list, and only Tab left it.
- With one pilot the game starts at the main menu. With more, the last used pilot is chosen already.
- Esc (gamepad: B) on the page with the pilots takes the chosen pilot.
- Enter (gamepad: A) with an empty name for a pilot or a saved game gives it one.
- Enter on the second key or button of a control changes that one, and no longer the first.

## 0.1.0

- The first version: the campaign, the training mission, sound, music, keyboard, USB mouse and USB gamepad.
