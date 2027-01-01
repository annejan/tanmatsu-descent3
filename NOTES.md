# Notes: Descent 3 on the Tanmatsu

State on 2026-12-26: two scouts on the PC (`SCOUT.md`), and a badge build of the engine without a picture, for
levels 1 and 8. It ran on the badge on 2026-12-27: results below.

## The engine test on the badge (branch `badge-null`)

The question: how long does a game frame take without a renderer? Stop rule: level 8 under about 80 ms a frame, or a
profile that shows a way there.

- App: `components/descent3/port/app` (loader, heartbeat, time limit, unpacker), 0.77 MB. Engine: `d3.plg`, 2.3 MB of
  code and data, 7.46 MB in PSRAM with its .bss, in an area of 7.7 MB (`D3_PLUGIN_AREA_KB`). App and plugin belong
  together: copy both after every build.
- `host/build.sh` makes the same engine as a 32-bit PC program, `build-host/d3host`. `host/run.sh <folder>` runs it on a
  card folder. Its state hashes were equal to those of the scout build in all 868 frames of level 1 and 934 of
  level 8, until the change to single precision, which rounds differently.
- `tools/slot.sh` makes `work/slot`: `levels.tgz` (20.1 MB, 67 MB unpacked), `d3.plg`, four `d3run-*.txt`,
  `autotest.txt` (time limit in seconds), and `pc/` with the PC's frames. `-k` keeps `levels.tgz`.
- `d3run.txt`: lines with a minus sign are game arguments, `NAME=value` goes to the environment, `$D` is the folder.
  `D3_STEP_MS` is the fixed game step; 0 takes the real clock. `D3_PROFILE=0-wait-60` profiles the tour.
  `STACK_INTERNAL_KB=100` asks for the engine's stack in internal RAM.
- Sounds in `levels.tgz` are zeros of the right length, and textures only of the two levels. It is not a game folder.

Slot, with `B=~/Projects/tanmatsu-homm2/badgelink/tools/badgelink.sh` and
`S=~/Projects/tanmatsu-descent3/work/slot` (the tanmatsu MCP tools do the same):

1. `$B appfs upload com.annejan.descent3 "Descent 3 engine test" 1 ~/Projects/tanmatsu-descent3/build/tanmatsu/application.bin`
2. `$B fs mkdir /sd/descent3`, then `$B fs upload /sd/descent3/<file> $S/<file>` for `levels.tgz`, `d3.plg` and
   `autotest.txt`, and `$S/d3run-1.txt` as `/sd/descent3/d3run.txt`.
3. `$B start com.annejan.descent3`. It unpacks once, plays level 1 and goes back to the launcher by itself.
4. Fetch `d3-log.txt` and `frames.txt` from `/sd/descent3`: the next run writes over `frames.txt`.
5. The same with `d3run-8.txt`, then with `d3run-8-profile.txt` (fetch `d3-profile.bin` too). Optional:
   `d3run-8-stack.txt`, if the internal RAM in the log has 100 kB in one block.
6. Read: `tools/badgerate.py <badge frames.txt> work/slot/pc/frames-8.txt` and
   `python3 port-kit/tools/profile_report.py d3-profile.bin build/tanmatsu/d3.plg.elf`.
7. After the tests delete `/sd/descent3` and the app.

A run after a crash only writes the crash record to `d3-log.txt` and goes back to the launcher. Start it once more.

## Badge results, 2026-12-27, 02:05 to 02:31

Tour of `tools/slot.sh` (429 frames in level 1, 557 in level 8, fixed step of 16 ms, null renderer, sound mixed but not
played). Every figure is a time of the whole game frame on core 0, in ms.

| Run | Build | Mean | Median | 90% under | Longest | Median without the card |
|---|---|---|---|---|---|---|
| Level 1 | ff11507 | 110.8 | 49.9 | 286.8 | 597 | 49.2 |
| Level 8, profiler on | ff11507 | 178.9 | 165.7 | 248.1 | 456 | 158.9 |
| Level 8, stack in internal RAM | ff11507 | 177.3 | 164.0 | 247.5 | 453 | 157.4 |
| Level 1 | single precision | 71.4 | 30.9 | 150.5 | 468 | 29.7 |
| Level 8, profiler on | single precision | 109.1 | 93.0 | 161.6 | 366 | 88.3 |

- "Single precision" is `D3_FLOAT_SOURCES` in `engine.cmake`: -O3, `-fsingle-precision-constant`, float forms of sqrt() and
  the others in the files of physics, AI, vectors, models, objects and sound sources, and FixSin()/FixCos() without
  double.
- Lowest free PSRAM: 13.37 MB in level 1, 7.81 MB in level 8 (7.49 MB while a profile was saved). Lowest free internal
  RAM: 280 kB. Stack: 75 kB used.
- The level 1 figures are too high: the card folder had two sound streams without their last bytes, and in 78 of 429
  frames the game tried to open them again, for about 110 ms each. With the sound part of all frames and the card part of
  those 78 taken out: mean 51.4, median 28.6, 90% under 114, longest 468. The three streams of level 8 failed too, once
  each, so level 8 ran without decoding music and speech. `tools/cardfolder.py` is corrected (a stream's header is at its end); not run on
  the badge since.
- Load: 81 to 89 s for level 1 and 96 to 110 s for level 8, 55 to 61 s of it on the card. Unpacking 65 MB: 27 s.
- Profile of level 8 in single precision (last minute of the tour): 13% waits in the card driver, 14% in the chip's ROM,
  fvi_room() 6%. Before: sqrt 16%, ROM 20%. Correction: the first reading said that the ROM time was soft double. By
  return address (`tools/romcallers.py`) about 8% of all time was memset(), called for local arrays because the build has
  `-ftrivial-auto-var-init=zero`, and 6.5% was soft double.

## After that slot: work on the PC, 2026-12-27 (measured in the slot of 03:31, see below)

Mean PC instructions of a frame, in millions, for the tour of `tools/slot.sh`, view point new / not new:

| | Level 1 | Level 8 |
|---|---|---|
| Double precision, before the shortcuts | 8.33 / 6.61 | 17.58 / 14.36 |
| Single precision, before the shortcuts | 6.98 / 5.34 | 14.76 / 11.63 |
| Now | 5.14 / 4.23 | 11.34 / 9.20 |

What changed, all with an equal state of all objects in every frame (`S` lines):
- Edges far from the path are rejected before square roots and a matrix; terrain cells as a box; objects by their box
  first; face boxes compared as integers; poses of submodels, pairs of letters and the first free sound kept.
  `host/build.sh check` does the full work beside the edge, terrain and pose shortcuts: no difference in levels 1, 3, 8,
  13 and 15. The collision, face box and pose code
  of before against that of now: equal in all 15 levels (10,001 frames). The sound and text changes: levels 1 and 8.
- The build without `D3_BADGE` (`tools/run32.sh`) still gives the hashes of the memory round, levels 1 and 8.
- Local arrays that are written before they are read carry `D3_NOINIT`; the drag has a float form (largest error of the
  velocity 2.2e-6 of its value); the files of terrain, rooms, objects, HUD and effects are in `D3_FLOAT_SOURCES`. No hot function calls the ROM's
  double any more (objdump of the plugin).
- Saving while glass flies crashed (level 8): `SGSObjects()` took a model number from shards, which have none. Upstream has
  the same code. Fixed.

Stores: at the first frame of a level the four stores get what the level leaves over 4 MB + 1.3 MB for play
(`d3_share_memory()`, `D3_KEEP_FREE` in kB, -1 keeps the given sizes). Order by time saved per MB: models to 2.7 MB (all of
a level), sounds to 2 MB, then lightmaps and textures. A sound that is too far away to hear is not read any more. Level 8:

| | Tour before | Tour now | Flight now (500 frames of 60 ms) |
|---|---|---|---|
| Read from the card | 57.8 MB, 3,630 reads | 23.2 MB, 1,457 reads | 5.9 MB, 378 reads |
| Textures, lightmaps, models | 371, 187, 247 | 367, 187, 30 | 84, 21, 20 |

Cost of one load on the badge, by regression over 833 frames of the last slot: texture 3.9 ms, lightmap 9.2, model 5.7
(without reading its numbers), and 4.9 ms a frame for the rest, mostly sounds (r2 0.62). Lowest free memory by the PC's count, over tour, save, load and
a change of level: 4.8 MB in level 8, 4.3 MB in level 15.

Moving objects in level 8, share of the frame's instructions (`tools/objparts.py`): flight 22% (collision 19), AI 17
(path search 7, weapons 2, sight 2), effects 8 (collision 6), walkers 6 (collision 4), other 2.

Changes of play that would save more (`tools/try-play-changes.patch`, a sketch for counting only: skipped robots lose
that time instead of catching up). Mean of level 8, view point not new, 9.21 M:

| Change | M | Saved |
|---|---|---|
| Robots more than 200 units away think in one frame of four | 6.62 | 28% |
| The same robots move in one frame of four | 7.25 | 21% |
| A path search that failed is tried again after 8 frames (92% of the searches fail, 18 a frame) | 8.33 | 10% |
| Effects (sparks, debris) without collision | 8.57 | 7% |
| Sounds too far to hear are looked at in one frame of eight | 8.79 | 5% |
| All together | 4.78 | 48% |

Single against double precision (`tools/floatcheck.sh`): the numbers part in the first frames, and then robots that fight
take other ways. The same double build with every robot moved by 0.0001 units does that too, to about the same size where
robots are awake (levels 3, 4, 6, 11, 15) and less in levels 1, 2, 12 and 13. Example, level 8 after 700 frames: 56 of 176 robots are more than 1 unit apart
(nudged: 23), 10 have other shields (4). Doors and buildings are equal, powerups and clutter nearly. Phases, saves, loads and
level changes end the same way in levels 1, 8 and 15; no new kind of warning. A demo recorded by the double build plays in both with every
object at the same place (0.01 units) in levels 1 and 8. The game folder has no demo files. Levels 5, 7, 9, 10 and 14 were shorter
than the frame of the comparison: only their phases are compared.

Drawing test: `port/plugin/d3_draw.cpp`, `D3_DRAW=1` draws the real polygons of each frame four times (flat, textured, one
light, coloured light) at 400x240 in bands in internal memory and times each; `D3_DRAW=4` draws on core 1, in turns
beside the engine and alone. The pictures of the PC run are the game (`D3_DRAW_PICS=30`). On a flight: level 8 522
polygons and 1.95 pictures of pixels a frame, level 1 612 and 2.77.

### Plan of the slot of 03:31 to 03:56 (done as written)

`S=~/Projects/tanmatsu-descent3/work/slot`, folder `/sd/descent3`. Each run: upload the file as `d3run.txt`,
start, wait for the launcher, fetch `frames.txt` and `d3-log.txt`.

| Step | Minutes |
|---|---|
| Claim, install the app, upload `d3.plg`, `levels.tgz` (new: whole sound streams), `autotest.txt` | 6 |
| `d3run-8.txt`: the tour of the last slot. Was 109.1 mean, 93.0 median | 3.5 |
| `d3run-8-draw1.txt`: flight, the engine's time and four ways to draw | 4.5 |
| `d3run-8-draw4.txt`: flight, drawing on core 1 | 3 |
| `d3run-1-draw1.txt`: flight in level 1 | 4.5 |
| `d3run-8-profile.txt`: fetch `d3-profile.bin` too. First to drop | 3.5 |
| Fetching, deleting the app, release | 2 |

Read with `tools/badgerate.py <frames> $S/pc/frames-8.txt`, `tools/badgedraw.py <frames>`, and
`tools/badgeprofile.py` and `tools/romcallers.py` with `work/slot4/application.elf` and `d3.plg.elf`.

## Badge results, 2026-12-27, 03:31 to 03:56: the shortcuts, larger stores and drawing

Five runs, all ended by themselves. Data in `work/slot4/badge`. Tour of level 8, whole frame, ms, null renderer:

| Run | Mean | Median | 90% under | Longest | Median without the card |
|---|---|---|---|---|---|
| Last slot, profiler on | 109.1 | 93.0 | 161.6 | 366 | 88.3 |
| Now, profiler on | 73.0 | 65.1 | 101.6 | 296 | |
| Now | 72.6 | 64.7 | 101.0 | 292 | 64.0 |

6.5 ms for a million PC instructions on the tour. Objects 47.9 ms (was 68), card 5.5 ms.

Flight (`fly:500:60`), 400x240, ms a frame, mean:

| | Level 8 | Level 1 |
|---|---|---|
| Polygons; screens of pixels tested | 523; 1.97 | 614; 2.77 |
| Engine without drawing | 42.4 | 29.7 |
| Hand-over and clipping | 1.6 | 1.9 |
| Flat | 16.2 | 21.6 |
| Textured | 36.8 | 47.9 |
| Textured, one light | 54.5 | 67.9 |
| Textured, coloured light | 57.7 | 71.7 |
| Whole picture on one core, coloured light (sum) | 101.6 | 103.2 |
| Whole picture, drawing on core 1 | 69.6 (measured) | about 87 (estimated) |

- Beside the engine the drawing takes 367 ns a tested pixel, alone 305: the cores share the PSRAM. The level 1 figure
  on two cores takes the larger of engine x 1.04 and the previous frame's drawing x 1.2, per frame. The same sum gives
  70.4 for level 8.
- Not in these figures: getting the picture to the panel, fog, specular light, sound output.
- Lowest free PSRAM in play: level 8 4.32 MB, with the drawing test's buffers 4.09 (one core) and 2.90 (two cores);
  while the level is left at exit 3.86, 3.54 and 2.35. Level 1 with drawing 10.05 and 9.32. The 4 MB target is missed at exit
  and with a second list of polygons: a renderer needs its buffers counted in `d3_share_memory()`.
- State hashes on the badge differ from the PC's from frame 0, and are equal between two badge runs (934 frames). The
  cause is not looked into. Polygons a frame are within 0.4% on average.

## The renderer for both cores, 2026-12-27, on the PC; not yet run on the badge

The bar, set before the measurement. The flight of 500 pictures (`fly:500:60`, 400x240, coloured lightmaps, panel on,
sound mixed but not played), time from picture to picture:

- Worth playing: at least 20 pictures a second on average in level 1 AND level 8, and 90% of the pictures under 66 ms.
- Good: 90% under 50 ms in both.
- Stop: level 8 under 15 a second on average with this renderer. Then only changes of play are left, and the owner decides
  on those. Between 15 and 20: one more round on core 0 (sound, HUD, objects), then the bar again.

What was built (`port/plugin/d3_raster.cpp`, `D3_DRAW=5` both cores, `6` one core, `7` in turns of 50 pictures):

- The polygons of a picture go in a list. While the engine makes the next one, core 1 draws the list in bands of 12
  lines in internal RAM; core 0 helps as soon as the engine is done. A picture is thus shown one frame late.
- Solid faces from the last to the first with a depth test, then faces with holes and blended ones in their order. The
  engine lists from far to near, so the hidden 81,000 (level 1) and 44,000 (level 8) pixels cost no texel.
- Blocks of 16 columns: 1/w division, mip level and light at the corners only, linear between them; lines are halved where
  a face is steep. Texels, light and blending eight at a time with the P4's vector instructions, checked against C at the start.
- A face counts as one with holes only when its texture has holes.
- `Bitmap_before_free` (patch 43): the renderer ends its picture before pixels are freed.
- `D3_SHOW=1`: the pictures go to the panel through `tpk_display` (PPA, two times larger).
- `D3SCOUT_HASH=n`: the state hash in every n-th frame only.

Prices, from the simulator (`tools/rv/all.sh`: the badge's compiler, 10 pictures of each level, cycles fitted to the badge's times of the
four old ways, 10.7% rms error, worst 44%):

| ms a picture, one core | Level 1 | Level 8 |
|---|---|---|
| Old, coloured light: badge / simulator | 55.4 / 56.0 | 62.3 / 56.5 |
| New: list | 1.5 | 1.6 |
| New: drawing, as committed | 32.5 (most 45.1) | 31.2 (most 38.9) |
| New: drawing, before two repairs of the look; the rows below compare with this one | 32.0 | 30.8 |
| New at 320x192 | 22.7 | 22.2 |
| New at 272x160 | 17.9 | 17.6 |
| New without any lightmap | 32.7 | 31.0 |
| New without faces under 6 / 16 pixels | 31.7 / 31.1 | 30.4 / 29.6 |

So the cut-off for small faces and simple light far away are not worth their looks: under 1.5 ms together.

Checked on the PC: the state hashes of levels 1 and 8 (625 and 608 frames) are the same with no drawing, the old way and
the new one in modes 5, 6 and 7; 20 pictures of each level drawn by two threads are equal, byte for byte, to those of one.

Checked on the PC as well: the plan "20 frames, flight, save, 20 frames, load, change to level 1, flight" with stores of
300 kB, so that textures go all the time: 541 equal state hashes with and without drawing, and no report of the address sanitizer
(`host/build.sh asan`). With the cut files of the card folder the sanitizer reported one read of a byte in front of
`Terrain_seg` in `hlsSystem::ComputePlayInfo()`: see "After the report" below, repaired since.

Estimate for the badge (`tools/twocores.py`: the badge's engine time of each picture in slot 4 x 1.04, drawing scaled by the
simulator x 1.2 for the shared PSRAM, no panel). Time from picture to picture, ms:

| | Level 1 | Level 8 |
|---|---|---|
| Estimate | 42.9 (23.3 a second), 90% under 61.7 | 47.4 (21.1 a second), 90% under 58.6 |
| With drawing 1.4 times slower and 3 ms for the panel | 48.3 (20.7) | 48.3 (20.7) |
| Pixels in half the time | saves 8.2 | saves 0.3 |
| Objects in half the time | 1.4 | 8.7 |
| HUD in half the time | 1.5 | 2.8 |
| Other in half the time | 0.9 | 2.7 |
| Rooms / models / mixer / card in half the time | 1.4 / 1.0 / 0.6 / 0.8 | 1.7 / 1.9 / 1.4 / 1.0 |

So level 8 waits for the engine on core 0 and no longer for pixels: a smaller picture gives it nothing. The estimate is just above
the bar, and its error (11 to 20%) is larger than the margin. Only the badge can tell.

### Plan of the slot, at most 12 minutes

`tools/slot.sh -k` made `work/slot`. `/sd/descent3` still has the unpacked data of levels 1 and 8; the app is gone from the AppFS.

1. Install the app, upload `d3.plg` (2.4 MB) and `autotest.txt`: about 1 minute.
2. `d3run-8-both.txt` as `/sd/descent3/d3run.txt`: level 8 for the bar. About 2 minutes with the load. Fetch `frames.txt`, `d3-log.txt`.
   Look first for "vector rows that differ from C: 0" and "Pictures of 400 x 240 on the panel: ESP_OK".
3. `d3run-1-both.txt`: level 1 for the bar.
4. `d3run-8-turns.txt`: one core and two in turns: the price of the drawing alone, against the simulator.
5. If there is time, `d3run-1-small.txt`: 320x192 in level 1.
6. Fetch one `pic00100.565`; delete the app, back to BadgeLink mode, release.

`both` and `small` have the sound added up on core 1 (`D3_MIX=1`), `turns` has not: the S lines of level 8 must be equal in both.
The heartbeat in `d3-log.txt` counts key events: press some keys in a run and see that they come in.

Read with `PICS=100 python3 tools/drawsum.py frames.txt`. Sound is mixed but does not go to the speaker.

### After the report, same day

- **Keys.** The BSP's task that reads the keys and the short press of the power button has priority 0 and would get no time beside
  this renderer. `raise_key_tasks()` in `port/app/d3_app.c` puts it and FreeRTOS's timer task at 7, as tanmatsu-jazz2 does. The
  heartbeat (now priority 5, above the drawing) writes how many key events came in 10 s. Not yet seen on the badge. **The app has
  no controls yet**: the ship flies by a script, and no key reaches the engine.
- **The byte in front of `Terrain_seg`.** Real, and it happens with the full data too: `exit()` inside a level frees all objects
  while their scripts are attached; the super trooper's script destroys its other half, with a sound, after the player's object
  has gone. Shown with `D3_ATEXIT=1` under the sanitizer, gone with patch 44. It does not happen in play: no case in all 17 levels with
  tour, save and load (`tools/all.sh noroom`), and a normal end of a level detaches the scripts first. The badge's exit() goes
  straight to the launcher, so it never ran this code.
- **Sound on core 1** (patch 45, `port/plugin/d3_mix.cpp`, `D3_MIX=1`). The game moves its sounds on at the start of a frame, as
  before, and notes the pieces; core 1 adds them up between two bands. So nothing that the game asks depends on the other core.
  Equal on the PC: state hashes in levels 1 and 8 and over save, load and level change, three times; and a hash of the sound
  itself with the real samples. The sanitizer reports nothing. Estimate: level 8 47.4 to 44.9 ms (21.1 to 22.3 a second),
  level 1 no gain (43.0): its core 1 is the busy one.

## Badge results, 2026-12-27, 23:47 to 23:55: both cores, panel on

Three runs of the frozen build, all ended by themselves. Data and pictures in `work/slot5`. Vector code equal to C, panel on. Time from picture to
picture on the flight of 500 pictures, without the pictures that were saved to the card:

| | Level 1 | Level 8 | Bar |
|---|---|---|---|
| Mean | 46.0 ms, 21.7 a second | 54.2 ms, 18.4 a second | 20 a second in both |
| Median | 42.9 | 51.3 | |
| 90% under | 61.4 | 65.8 | 66 |
| Core 1 (drawing and sound) | 43.1 | 47.7 | |
| Core 0 drawing | 8.6 | 2.4 | |
| Estimate before | 43.0 | 44.9 | |
| Lowest free PSRAM | 9.3 MB | 5.0 MB | |

**Level 1 passes, level 8 misses the bar by 1.6 pictures a second**: one more round on core 0, by the rule above. The state hashes are equal to
those of the slot of 03:31 (187 of 187). Nobody pressed a key: the keyboard's task had priority 7, but no key was seen.

**The price of two cores in one PSRAM.** Level 8 ran twice, once with both cores always and once in turns, so 239 pictures were made both ways:

| ms a picture | Alone | Together | Factor |
|---|---|---|---|
| Drawing | 30.6 | 44.7 | 1.46 |
| Engine, without the sound | 45.6 | 52.0 | 1.14 |

The estimate had 1.2 and 1.04. Against slot 4's engine times the factor is 1.19 in level 1 and 1.20 in level 8. The panel (PPA) is in these figures.
`tools/twocores5.py` now starts from the measured times of both cores, with no simulator: it gives 45.4 and 53.4 ms where 46.2 and 54.3 were
measured, 1.7% low. `tools/twocores.py` with `SHARE=1.46 ENGINE=1.14` is right on average and 8% off for each level, in opposite directions.

## The play build, 2026-12-28

The game for a person: `make build DEVICE=tanmatsu PLAY=1` (folder `build/tanmatsu-play`, app `com.annejan.descent3.play`), and
`host/build.sh play` on the PC. The measuring build stays as it is. On the card in `/sd/descent3`: the full game files (`MANIFEST-descent3.txt` in the
staging folder), and the plugin of the same build as `d3play.plg`. An optional `d3play.txt` adds to the settings, as `d3run.txt` does.

Controls, from tanmatsu-descent2 (the bindings are in `Controller_needs[]`, `Descent3/Controls.cpp`, and can be changed in the game's own menu):

| | Badge or USB keyboard | USB pad | USB mouse |
|---|---|---|---|
| Pitch, turn | arrows | right stick, up is nose up | move |
| Forward, back | W, S | left stick up, down | |
| Slide left, right | A, D, or right space bar with the arrows | left stick, d-pad | |
| Slide up, down | C, X | d-pad | |
| Bank | Q, E | shoulders | |
| Primary, secondary weapon | left, middle space bar | A or right trigger, B or left trigger | left, right |
| Flare, afterburner | F, left Shift | Y, X | middle, - |
| Next primary, secondary weapon | comma, period | stick buttons | wheel |
| Automap, rear view, headlight, countermeasure | Tab, R, H, B | Select | |
| Menu | Esc | Start; in menus d-pad, A and B | |
| Options, save, load, help | F2, Alt+F2, Alt+F3, F1 | | |
| Volume; frame rate; launcher | volume keys; F6 (purple diamond); power button | | |

What it needed beside the input (`port/play/`, `port/plugin/d3_sdl_input.cpp`):

- The menus are made for 640 x 480. They get a picture of that size, one buffer in the memory of the flight's three, in bands of 7 lines.
  Options, help, save, load and the guide-bot menu open at that size in flight too.
- Lines, filled rectangles, clears and small views, which the measuring build leaves out. Where the engine clears the depth (cockpit, small
  view, automap), the next faces get the next range of the same depth buffer (`r_pass()`), so what they hide is still not drawn.
- The scripts of all levels: the measuring build has those of levels 1 and 8 only, and no level can be finished without its script. All in, they
  take 1.8 MB. Loading only the level's own one would give most of that back to level 8.
- 4200 bitmaps instead of 3400: a briefing loads its own while the last level still has its bitmaps.
- Sound: a ring of 8192 frames, filled to 1.5 pictures' time ahead, resampled to the codec's counted rate.

Tests on the PC (`host/play.sh <folder> <scripts>`, scripts in `host/keys/`, `host/ship.py` for the ship's answer): the real `d3_input.c` and
`d3_sound.c` run on `host/play_shim.cpp`, which puts scancodes and navigation events in the BSP's queue. `host/levels.sh` starts every
level of the campaign, 1 to 15 and the two secret ones: each finds its script. The training level starts from the menu. The address sanitizer
(`host/build.sh play-asan`) reports nothing over a flight, menus, options, save, load and the map. The lowest free PSRAM in the
PC's count, with the bigger plugin: 5.3 MB in level 1, 3.2 in level 8, 1.8 in level 7, while a level loads. So the scripts have to go to the level's
own one before the late levels are safe.

The measuring build from the same sources is the frozen one, except that `rend_GetPixel()` ("return 0") stands after two neighbours instead of before
them: same size, 80 words differ (the app's hash, that function, and the addresses that point there). The app differs in its build time and hashes only.
`work/play` has the app and `d3play.plg` of one build, checksums in `work/play.sha256`. The port kit's two USB tasks have priority 2, under the
drawing; `usb_task()` in `d3_input.c` puts them at 6. The effect on a pad or mouse is not measured.

Known: the first press of W or S does nothing in the opening shot of a level; films are
not played; the number of missiles stands over the weapon's name at this size, in the measuring build too.

### First flight by hand, 2026-12-28, 00:43 to 00:49

The owner flew the training mission (105 s) and then level 1 (38 s, its opening shot included) with the build of `work/play`, and left by the menu.
In their words: "that was fun", "mouse, keyboard and controller tested", and of level 1 "it was smooth" and "sounded and looked great".
Not used: saving, loading, any other level. The log is `work/play1/d3-log.txt`.

| Measured in that log | |
|---|---|
| Training mission, ten stretches of 10 s | 25.8 to 27.7 ms a picture (36 to 39 a second), longest 165 |
| Level 1, three stretches of 10 s | 31.0, 37.2 and 37.6 ms (32, 27 and 27 a second), longest 406 |
| Start of the app to the first screen | 134 s |
| Of that: copying script modules out of the library | 59 s, and nobody uses them: the scripts are in the plugin |
| Of that: reading the game's pages | 47 s |
| Loading the training mission; level 1 | 14 s; 22 s |
| Keys | 54 came in, the game took 54 |
| Pictures on the panel | 6334, none replaced, no wait without a signal |
| Gaps in the sound | 34 before the first flight, none in the training mission, 1 in level 1's last 30 s |
| Lowest free PSRAM | 9.7 MB |

The 90 to 105 s that the measuring runs "loaded" are the start and the level together. The warnings on `ret_pr0a.ogf` and `ret_pr0b.ogf`: the
engine makes the names of all sight parts, and the game's data has no part 0 (it has 1 to 5). The PC build says the same; the sight is complete.
The gamepad went at 164 s, the mouse came at 171 s; the mouse went at 246 s, the gamepad came at 253 s and went at 322 s. The log has only the
first arrival of a mouse, so what came after 322 s is not in it; but a device was plugged in at the end, and no key was used in level 1.

## The night of 2026-12-28: shorter start, one script at a time, changes A and B, saving

Slot of 01:27 to 01:57 (revision 2 of the play build, `work/play2`, test pilot in a folder of its own by `D3_USER`):

| Measured on the badge | Level 1 | Level 6 | Level 8 | Level 10 |
| --- | --- | --- | --- | --- |
| ms a picture (pictures) | 41.6 (301) | 53.1 (201) | 48.9 (501) | 54.6 (201) |
| lowest free PSRAM, MB | 8.8 | 7.8 | 5.0 | 5.9 |
| save | ok, 1.8 s | ok | crash, 2 of 2 | crash, 1 of 1 |
| load | after a restart, from level 2, 22 s | ok | - | - |

The 45 game states of the level 1 run are the simulator's. Level 8 was 54.2 ms before: 20.4 pictures a second now, over the bar of 20.
The pilot menu comes at about 79 s after the start, before at 134 s (from the log of a scripted start).

- **One level's script in memory** (`plugin/link_plugin.py --overlay`): the 18 level scripts are overlays of the plugin, all linked to
  one address in the last 96 kB of its area; `d3_host_overlay()` reads one from the plugin file (32 to 36 ms). A script is a namespace of
  its own, so its sections are known by name; shared templates stay with the engine. `tools/overlayrefs.py` proves that nothing but the
  script itself refers into the slot. The area went from 8704 to 7616 kB (7680 since 2026-12-28).
- **A**: arrays that are written before they are read are not cleared: 2.5 ms a picture in level 8 by the simulator, states and 144 pictures
  equal. **B**: a sound out of earshot is looked at every fourth frame: 0.9 ms, states equal; such a sound can start up to three pictures later.
- **The crash** was a failed check in malloc(). picolibc's fwrite() (releases up to 1.8.11, so ESP-IDF 6.0.2; repaired in its main branch,
  pull request 1375) leaves a buffer full that it fills exactly, and the next fputc() writes one byte behind it, into the head of the next
  heap block. A save mixes both, and its lengths decide. `tools/rv/putc.sh` shows it without the game. The engine's file layer
  (`cfile.cpp`) uses fwrite() only now. The build of the first flight has the same calls, so the same fault (from the code, not run).
- **A save cannot cost the older one**: written as `NAME.new` with a mark at its end, then copied to `NAME`; `RecoverSaves()` ends or
  removes a cut-off one at the next start. `host/savecut.sh` cuts it at four places (PC).
- **To a later level by the game's own means**: the code word `moreclang`, typed in flight, opens the list of all levels. `host/keys/morning.txt`
  does it by keys on the PC, then saves and loads through the menus.

### Second slot, 02:23 to 02:34: the save repaired (revision 3, `work/play3`)

One script of six minutes at volume 0, no crash: level 8 save, load, flight, save; level 10 save, load, flight; level 7 flight, save, load.

| Measured on the badge | Level 8 | Level 10 | Level 7 |
| --- | --- | --- | --- |
| ms a picture, median (pictures) | 51.3, 46.6 (101) | 70.6, 58.3 (51) | 41.7, 39.1 (201) |
| free PSRAM at the end of the flight, MB | 5.8 | 7.9 | 8.4 |
| saves | 2 of 2 | 1 of 1 | 1 of 1 |
| from the save to play again by a load | 37 s | 42 s | 28 s |

- The first 53 game states of the run (all of level 8 and the start of level 10, saves and loads included) are the simulator's; it reached its time
  limit there, so the other 48 are not compared.
- Lowest free PSRAM of the whole run: 5.2 MB, at the second save in level 8.
- Below the bar of 20 pictures a second in these short flights: level 8 with 19.5 (20.4 over 501 pictures in the slot before) and level 10
  with 14.2 (18.3 over 201 pictures before). A short flight right after a load has more reads from the card in it.
- A start without a script: the main menu is there at 87 s. (Corrected on 2026-12-28: this note said that the game takes a single pilot by
  itself. In 0.1.0 it does not. The first picture is the PILOTS page, and Enter takes the pilot. From 0.1.1 on the note is true.)
- The log of the run (`d3-log.txt`) has the phases; `D3SCOUT_LOG` has only the states and frames.
- Not tested on the badge: saving through the menus by hand, the sound of this build, a power loss in a save.

### Slot of 2026-12-28, about 13:05: the release files, played by keys with nobody at the badge

Written before the run. The files of c190843 (`work/play5`) and a variant of them (`work/play6`).

**The variant** is the release configuration with `KEYS_TEST=1`: `port/play/d3_keys.c` plays `/sd/descent3/keytest/keys.txt` (made by
`tools/mkkeys.py 120 60 8`) into the BSP's input queue, the same events as the badge's keys give. Pilot and saves are in `keytest/user`, and
the engine writes a line with the ship's speed and energy four times a second. The engine's library is the one of the release; its plugin is
linked against the variant's app, so the file is another one. The script types two of the game's own code words: `burgergod`, because a ship
that flies blind is shot down in 20 s, and `moreclang` for the level list. It is not a test of the hands, of USB devices or of the real keys' wiring.

**The bar**

1. The variant: from the start to the power button in one run, with no crash, no "NEVER CAME", "LOST" or "TOO LONG" in `result.txt`.
2. Level 1, two minutes of flight: at least 20 pictures a second on average. Level 8, one minute: at least 18 (19.5 and 20.4 were measured by script).
3. Both saves have the end mark. After each load the energy is what it was before the save, and not what it was after more shots.
4. The lowest free PSRAM stays above 1 MB, also in the change from level 1 to 8 through the game's own list, which no badge has done yet
   (the PC's estimate of that moment is 0.8 MB, with a count that was 1.3 MB too low in level 8 before).
5. The sound runs at the volume of the launcher; no more than 5 gaps in it in the two flights together.
6. The pictures on the card show menu, cockpit, save and load lists as on the PC.
7. The untouched release files: main menu in at most 95 s.
8. Afterwards the owner's pilot and registry are byte for byte as before, and `com.annejan.descent3.play` has its old CRC.

**Result, 13:03 to 13:19** (files in `work/slot-release`)

- **The script stopped before level 8**, so points 1 and 4 failed. It waited for the engine's line `NEW rend_width=640`, and the log keeps the
  first three lines from one place in the engine's code. The game was well and waited for a key at the "Mission Successful" screen.
- **That screen had 2.0 MB of PSRAM free, with level 1 behind it.** This led to a fault in the release: the pictures of all pages of a
  briefing were loaded at once, each twice (whole and in pieces), 9 MB in all, with the finished level still in memory. On the PC the same
  screen after level 8 needed 4.5 MB more than there is, after level 10 3.1 MB more. Nobody had ended a large level on the badge. Patch 0053.
- Level 1: 128 s of flight at 37.2, 27.6, 34.5 and 37.7 pictures a second (34 on average), lowest free PSRAM 5.8 MB. The save has 661,621 bytes and the
  end mark, written in under 4 s; the load took 17 s; energy 88 before the save, 85 after more shots, 88 after the load.
- Sound at volume 100: 8 gaps in the 2.5 minutes of level 1. The bar said 5 for both flights, so it failed. The run of 02:23 had 38 gaps in six minutes, 20 of
  them in the start. The microphone had -39 to -47 dBFS in the flight and -59 to -60 with the app closed; nobody listened.
- The power button ended the variant with code 0. The untouched files of c190843 were at the main menu after 86.8 s, with 16.2 MB free.
- The owner's pilot and registry were the same bytes afterwards; `com.annejan.descent3.play` was back with crc32 0xb2cdb8b7.
- One start had no files, because `badgelink.sh fs upload` takes the badge's path first and the uploads had failed. The app said what was
  missing and left by itself after 13 s.

### The end of a level in memory, 2026-12-28, 13:25 to 14:00, on the PC

**Patch 0053.** The TelCom (briefings, objectives, map) loads the pictures of the page that is shown and drops them with the page, and keeps no
whole picture beside its own pieces. Over a running level it also empties the stores of textures and lightmaps; the next frame of the game sets
their sizes again. The level itself is not freed earlier: nothing that the results or the briefing read has changed.

Free memory by the PC's count, which was 1.1 MB lower than the badge at the one place where both are known (after level 1: PC 0.9, badge 2.0 MB).
Each level was ended as its script does it (`level end` in the key script), then the results, every page, and the next level:

| Moment | Before | With the patch |
|---|---|---|
| The briefing after level 1 | 0.9 MB | 6.3 MB |
| after level 8 | 4.5 MB missing | 4.2 MB |
| after level 10 | 3.1 MB missing | 6.0 MB |
| Briefing by Shift+Tab in level 8, the lowest page | not measured | 2.5 MB |
| the same in level 10 | 1.3 MB with the pages alone | not measured |
| the same in level 13 | not measured | 2.1 MB, the least of all that was measured |

Lowest at the results or the briefing after each level (MB): 1: 6.3, 2: 5.4, 3: 6.6, 4: 5.3, 5: 5.6, 6: 6.9, 7: 6.0, 8: 4.2, 9: 5.6, 10: 5.7, 11: 6.7, 12: 5.6,
**13: 3.9**, 14: 7.0, 15: 4.5, 16: 7.9, 17: 6.5. The first load of level 8 goes down to 3.8. All were done before the stores were emptied too, except 8.

Also run on the PC: the page back and forth, objectives, automap (levels 8 and 13), death and restart, save and load in levels 8 and 10. After level 15
the game shows no film (there is none in the port) and comes back to the main menu. A save cannot be made at the results or in the TelCom.
Levels 5 and 12 have no briefing, so nothing comes between the results and the load there.

**Not explained:** once in about 47 starts on the PC the briefing of level 1 closed at once, and the level started. The Enter key that ends the
training mission was still down then. 28 more starts, 18 of them with three programs on each core, did not show it again. A player loses that
briefing only, and Shift+Tab shows it. The key script now goes on in that case (`leave`). Read again for 15 minutes: Enter clicks only a
focused button, the time of a mouse button starts at zero, and nothing in the key list sends "next" except Space and Right. No cause found.

**The gaps in the sound.** The ring holds what the longest recent picture took, times 1.5, and 20 ms; that is 80 ms when pictures are
short. A picture that reads the card takes 100 to 390 ms. Measured frames of the badge (`work/slot5`) played through that rule
(`tools/soundgaps.py`) give the gaps, and each one belongs to a long picture: textures and models that come into sight, or a sound that
starts and is read whole (624 kB for one in level 1). It is no tick of the game and not the speech stream. The largest silence in
that replay was 378 ms, but the longest ones there are the measuring build's own pictures on the card.
Now the mixer also runs inside the picture: after each texture that is read again and between pieces of 64 kB of a long sample
(patch 0054, `d3_mix_more()`). On the PC with a card made slow (`D3_SLOW_US=4000`), the same flight went from 5 gaps with about 500 ms
of silence to none or one of 11 ms. With fixed steps the sound in levels 1 and 8 is the same, number for number. The
variant logs `gap at … for …` and `long: …`; the badge's result is below. A level's load and the start of the app keep their silence.

### Plan of the next slot: a large level ends on the badge

Written before the run. The release files of the last commit, and the variant with `KEYS_TEST=1` and the keys of `tools/mkkeys.py 15 60 8`. The variant has one
more difference now: at `level end` its engine sets the game state that a level's script sets after the last goal (`port/plugin/d3_main.cpp`).

1. One run from the start to the power button with no crash and no "NEVER CAME", "LOST" or "TOO LONG".
2. Level 8 by the level list; 60 s of flight at 18 pictures a second or more; the save has the end mark; the energy after the load is the saved one.
3. Level 8 ends: results, the first page and eight steps further, then level 9 loads and flies 30 s.
4. The lowest free PSRAM stays above 2 MB in all of this, and every page's pictures are there.
5. At most 5 gaps in the sound for both flights together. The run at 13:08 had 8 in level 1 alone, so it missed this. The bar
   stays. Gaps at the test's own pictures (`keys: pic`, one read or write of the card each) are counted apart.
6. The untouched release files come to the main menu in at most 95 s; the owner's files and the play build are as before.

**Result, 14:55 to 15:14** (commit 8d08dc3, files in `work/slot6`; `play10` is the variant, `play9` the release)

- **Point 2 failed on speed: level 8 ran at 12.5 pictures a second in the first 33 s and 16.1 in the next 32 s**, where 18 were asked. The game's
  objects took 26 to 38 ms of each picture there, against 7 in level 1. Flights in level 8 by the measuring build gave 20, in another
  place and without the snow outside. The cause in the objects part is not looked into. Level 9 ran at 17.4.
- Points 1, 3, 4 and 6 are met. One run of 553 s with no crash and no missed step. Level 8 was ended by the test's game state, not by playing
  its goals: results, the page and eight steps further, then level 9. The energy after the load was the saved 93. The pictures of the pages
  that were fetched (0 to 5 and 8) are complete.
- **Memory:** the lowest PSRAM of the run was 3.9 MB, while the saved game of level 8 loaded. Lowest at the results 4.7 MB, at the pages 5.7 MB
  or more, on the way to level 9 5.9 MB, in level 9 7.8 MB.
- **Sound, point 5 is met:** none in the two scripted flights themselves (17 s in level 1, 62 s in level 8). Counted from each level's first
  picture there are 4: 337 ms in level 1, and 299, 70 and 255 ms in the first 10 s of level 8. All four are pictures of 130 to 570 ms with 68 to
  221 ms of card reads. In three of them 149 to 281 ms went to other work, where no top-up comes. Two more (397 and 163 ms) are
  the test's own pictures on the card. Level 9, outside the bar, had 326 ms before its flight, and 185 and 163 ms in it: there the
  objects part took 195 ms in one go beside 720 and 864 kB of reads. Opening the save or the load menu gives one of 150 to 190 ms.
  This flight of level 1 is shorter than that of 13:08, so the two counts do not compare.
- **Times:** main menu 94.3 s after the start (release); level 1 24 s; level 8 from the page about 36 s; the saved game of level 8 46 s; level 9
  27 s; saving in level 8 about 7 s, without sound.
- The release `play9` is installed as `com.annejan.descent3.play`, revision 4, with its two files in `/sd/apps/com.annejan.descent3`. It takes its
  engine from there; the older `d3.plg` and `d3play.plg` in `/sd/descent3` are not used by it.

### Why the objects take 26 to 38 ms in level 8, and 195 ms in one go in level 9, 2026-12-28, on the PC

Patches 0055 to 0057. No badge run yet; `work/play9` does not have them, `work/play13` does.

**Level 9, the 195 ms.** The kind: 24 pieces of scenery with a lamp that turns ("Rotatinglight1" and "2"). The code: `DoObjectLight()`,
`ApplyLightingToRooms()`. A face keeps the number of the picture that drew it in 8 bits, and faces that were never drawn have 0. In one
picture of 256 all of those near the lamps passed for drawn, so their lightmaps were read from the card and lit. The badge's two gaps of the last slot
were 14.4 s apart, which is about 250 pictures at 17.4 a second. Patch 0055 gives each room the whole number, and a lamp that reaches no room of the
last picture does not search for faces. In 583 pictures of level 9 the highest objects part falls from 20.4 to 8.5 million PC instructions, and
the mean from 1.42 to 1.33 million (at the start of the level from 1.04 to 0.70).

**Level 8.** Measured with the slot's own keys on the PC, 80 ms a picture, in millions of PC instructions a picture:

| Kind | How many | Each | Together |
|---|---|---|---|
| Robots on legs that walk | 24 | 0.040 to 0.052 | 0.96 to 1.25 |
| Flying robots (AI, path search, flight) | 144 | 0.003 to 0.005 | 0.5 to 0.7 |
| Effects (smoke, sparks) | | | 0.4 |
| Shots in the air | about 30 | 0.011 to 0.018 | 0.35 to 0.5 |
| The player, 173 sound sources, buildings | | | 0.3 to 0.45 |

The robots on legs are the difference to the measuring build's flights: they stand there and cost 0.003 each. Once they walk, each casts up to 13 rays
a picture to find the ground under three feet, and `do_fvi_terrain()` was half of all the objects' time. A ray asked every large object of
the level for its box (one call and one line of memory each), and looked at 25 cells one call at a time. Patch 0056 keeps the boxes side
by side, passes over cells without objects, makes the box around the path once, and sets a model's pose once for its three feet.

**Gain, with all 24 walking** (`D3SCOUT_WALK=8`), on the simulator with the badge's own object files, pictures 20 to 80: objects from 20.1 to 17.7 ms, rooms from
4.2 to 3.3 (their glows ask the same rays), the engine's side of a picture from 48.8 to 45.6 ms. On the PC the objects fall by 15% in level 8, 14 in level 10,
19 in level 3, 10 in level 15, and by little where nobody walks.

**The game does the same.** With fixed steps all state hashes are equal in levels 1 to 15 with the robots walking, and in level 8 over a save, a load and a change to
level 9. For the lights the pictures count too: levels 1, 3, 8, 9, 11 and 15, no pixel differs in 1,100 pictures. (Draw on one core for that, `D3_DRAW=6`:
with two, a program differs from itself, because the game changes lightmaps while the other core still reads them. That is an old
fault of single pixels to 600 pixels in some pictures.) The check build found no wrong shortcut in levels 4, 8, 9 and 15. One flight
with the address sanitizer in level 9: nothing.

**The sound.** Patch 0057 gives the mixer its turn after each lightmap and each model that is read, not only in the drawing. Level 9 on the PC with a slow card
(`D3_SLOW_US=1500`, keys `host/keys/levelfly.txt`), 60 s: three long pictures by the lamps and two gaps (147 and 45 ms) before; none of either after.

**What cannot be won without changing the game:** about 18 ms remain in level 8 while all walk. They are spread over 144 robots,
effects and shots, and no function has more than 2 ms. The five changes of play (`tools/try-play-changes.patch`) would save about half, and stay off. By this
the bar of 18 pictures a second in level 8's first half minute (12.5 measured) is out of reach: 3 ms of 80 give about 13. Estimated.
The other peaks of 7 million instructions are the model of the player's ship as it dies, read once for each death. A "Manta Ray" robot cost 1.1 to 1.8 million a picture for
30 pictures in one run; a second run with the profiler did not show it, so its cause is not known.

The larger code needed a larger area: 7680 kB in place of 7616, so 64 kB less memory is free.

### Light-blue flashes in play9: the largest free block, 2026-12-28

The owner played `work/play9` by hand on 2026-12-28: "yes . . plays, saves, loads . . all good, did see some bright blue flashes (video RAM underruns?)".

**Cause, found by reading and confirmed on the badge (result below).** `d3_host_memory()` asked for the largest free block of PSRAM and of internal RAM.
`heap_caps_get_largest_free_block()` walks every block of the heap with interrupts off; tanmatsu-fallout measured 15 to 27 ms for that. The panel's
DMA starts again from an interrupt for every refresh, 60 times a second, with 0.9 ms to spare. When that interrupt is late, the panel shows light blue.

Who called it in the release: the heartbeat every 10 s, the engine's report "10 s: PSRAM free" every 10 s of play, once at a level's first picture, and once
before the engine starts. So 12 walks of the PSRAM heap a minute in play. The report of a failed allocation did it too, but no allocation failed in the
logs of the slots. **The test with keys was far worse:** `pause_ms()` in `d3_keys.c` asked for the memory every 20 ms, so each slot with keys had up to 50 walks a second
beside the game. Its pictures a second are too low by an amount that is not known; play9 itself had 0.2 PSRAM walks a second.

**What else can hold interrupts for long, looked for in the linked app and in the code:**

- `heap_caps_get_minimum_free_size()` and `heap_caps_get_free_size()` read a number for each heap and walk nothing.
- `heap_caps_get_info()`, `heap_caps_walk()` and the heap checks have no other caller in play. ESP-IDF's flash driver asks for the largest *internal* block when it
  reads flash into PSRAM; the game reads and writes no flash after its start.
- `calloc()` clears outside the lock. `realloc()` copies inside it: the engine's four users do that at the start or make a block smaller, which copies nothing.
- The critical sections of the port kit are a few assignments each.
- `esp_cache_msync()` writes back the picture of 188 kB in one critical section for each picture. It cannot be avoided and its time is not measured. If refreshes stay
  late without heap walks, this is the first suspect (`CONFIG_ESP_MM_CACHE_MSYNC_C2M_CHUNKED_OPS`, which did not help Fallout).

**Repair:** `d3_host_memory()` and the report of a failed allocation give free sizes only, in every build.

**Proof in the test with keys:** `port/play/d3_refresh.c`, after tanmatsu-unreal's `refresh_watch.c`, times every refresh. A late one (over 17.6 ms) goes into the log with
its time, what both cores were doing, and which picture was shown when. Every `note` in `result.txt` has the count. `walk on` in `keys.txt` brings play9's
walks back, at the same places as in play9 and with their times in the log.

### Plan of the next slot: no late refresh, and patches 0055 to 0057, at most 16 minutes

Written before the run. Both builds are of commit 8c71154; the sums are in `work/play1314.sha256`, `descent3.bin` of the release begins with 52c4e567 and
its `d3.plg` with 06e3bf4a. On the PC the keys ran from start to end in 342 s without a missed step (`run/kw2`). `work/play13` is the release, `work/play14` its variant with `KEYS_TEST=1` and the keys of `tools/mkkeys.py 30 60 8 --walk`. Both go to
`com.annejan.descent3.play`, one after the other; play13 stays there when the bars are met, else play9 goes back.

1. **Flashes.** With play9's walks (main menu to the end of level 1, about 2.5 minutes with 34 s of flight): late refreshes are expected, about one for each PSRAM walk. If there are
   none, the cause is another one and the repair proves nothing. After `walk off`: **0 late refreshes in play**, that is from "before level 8" to "level 8 at 33 s",
   to "before the save", and in level 9's flight. Late ones while a level loads or a game is saved are counted apart and named.
2. Level 8, the same keys as in the last slot: 12.5 and 16.1 pictures a second there. The bar is 18 or more in both stretches. The last slot had the test's own heap walks,
   so a gain is that of the walks and of patches 0055 to 0057 together; this slot cannot separate them.
3. Level 9: 33 s of flight, so more than 256 pictures, and no picture whose objects part takes 100 ms or more.
4. Sound: at most 5 gaps in the flights of levels 1 and 8 together, as before; in level 9 fewer than the last slot's 2. Gaps at the test's own pictures are counted apart.
5. Lowest free PSRAM above 2 MB; about 3.8 MB is expected (64 kB less than the last slot, for the engine's larger area).
6. One run with no crash and no "NEVER CAME", "LOST" or "TOO LONG"; the save has the end mark and the load gives its energy back.
7. play13, untouched, comes to the main menu in at most 95 s. The owner's `lol.plt`, `.Descent3Registry` and saved games are as before, byte for byte.

**Result, 16:46 to 17:03** (commit 8c71154, files in `work/slot7`)

1. **Flashes: met, and the cause is proven.** The walks of the engine's own report did it, not those of the heartbeat.

   | Stretch | Refreshes | Late | Longest |
   |---|---|---|---|
   | Start to the main menu, no walks | 5717 | 0 | 16.7 ms |
   | Main menu to level 1's flight, walks on | 5210 | 4 | 31.3 ms |
   | Level 1, 33.6 s of flight, walks on | 2013 | 6 | 29.8 ms |
   | Level 8, 65.9 s of flight, walks off | 3954 | 0 | 16.8 ms |
   | Level 9, 33.6 s of flight, walks off | 2017 | 0 | 16.8 ms |
   | Everything after "walk off" (296 s: loading, a save, a load, results and page too) | 17778 | 0 | 16.8 ms |

   A PSRAM walk took 7 to 10 ms in level 1 on core 0, up to 16.4 ms on core 1. Of the eight walks by the engine's task five were followed at once by two late refreshes, one of
   19 to 25 ms and one of 25 to 31 ms: 66 ms or less without a picture. The twelve walks of the heartbeat gave none: that task is on core 1, and the refresh
   interrupt is served by core 0. So play9 could blink about once every 10 s of play, and at a level's first picture.

   **A person saw it at the same time.** During the slot the owner watched the panel and wrote "yep some blinkies at the first bit of flying now". That message arrived at 16:51:54, which is
   about 209 s in the badge's log. The walks were on (until 217 s), the flight of level 1 had begun at 183 s, and the late refreshes 5 to 8 are at 195.1 and 205.1 s, inside
   that flight. No word of a blink after "walk off" came during the slot.
2. **Level 8: MISSED.** 14.6 pictures a second in the first 33 s and 16.2 in the next 32 s, where 18 were asked; the last slot had 12.5 and 16.1. The objects still take
   21 to 30 ms of each picture, models 10 to 21. Blind flights do not take the same way twice, so the gain of the first stretch is not exact.
3. Level 9: met. 648 pictures in 33.6 s, 19.3 a second (17.4 before); the objects took 13 to 14 ms on average, and no picture of the flight took 90 ms or more.
4. Sound: met. Flights of levels 1 and 8: one gap, 43 ms in level 1. Level 9: none. Two more in level 8 are the test's own picture (185 ms) and the save menu (277 ms).
   Counted from each level's first picture there is one more in level 1 (315 ms), three in level 8 (108, 43 and 195 ms) and four in level 9 (up to 304 ms).
5. Lowest free PSRAM 3.7 MB, while the saved game of level 8 loaded: met. In the flights 5.5 MB in level 8 and 8.0 in level 9.
6. One run of 513 s, no crash, no missed step: met but for one check. The test looked at the save 8 s after the key, while it was still being written, and said "0 bytes". Later the
   file had 1,336,412 bytes, and it loaded with the saved energy 93. Its end mark was not read. The sound stopped for 9.5 s at that save.
7. play13 came to the main menu 82 s after the start: met. The owner's pilot, settings and saved game were byte for byte the same.

play13 stays as `com.annejan.descent3.play`, revision 6. The missed bar of level 8 is no reason to go back: play9 is not faster there and blinks. In the test's
picture of level 1 the top 70 lines are of another picture: the test writes the picture to the card while the engine draws the next one into it.

Level 1 ran at 28.4 pictures a second with play9's walks on. The owner's own flight with play9 in level 1 gave 24.7 to 35.0 ms a picture in its log (29 to 40 a second).

### Known: a lit face can show the light of the next picture, 2026-12-28, on the PC

With both cores drawing, the second core draws picture N while the engine works on N + 1. The engine changes lightmaps in place, so a face of picture N can
get the light of N + 1. It is left as it is: the pixels are wrong for one picture, by one step of the light, and nothing outside a buffer is read.

- **The writes**, caught by making the pixels of the running list read-only (`tools/pixel-watch.patch`, PC only): `ClearDynamicLightmaps()` most of all, then
  `BlendLightingEdges()`, `ApplyLightingToRooms()`, `ApplyLightingToObjects()`. In level 8 also a fire texture, `EvaluateFireProcedural()`. The read is always
  the drawing of a face (`port/plugin/d3_raster.cpp`).
- **How often:** 300 pictures of flight, every fourth compared with the drawing on one core. Level 9, with its turning lamps: 24 of 163 pictures differ, by 1 to 3547 of 96,000
  pixels and at most 80 of 255 in a colour. Levels 1 and 8: none of 179 and 186. With the second core 8 ms late (`D3_OTHER_LATE_US`, the worst case) it is 25 in level 9 and none in the other two.
- **Can it read memory that is gone? Not in any run.** The address-checked builds looked up every texture and lightmap of each list, when it was handed over and when it was done, with the
  second core 3 to 8 ms late and mostly with stores of 100 to 300 kB: levels 1 to 5, 7 to 9, 12 and 14, saves and loads there, and the whole key script of the slot with its menus, results and
  briefing. No fault. Each free waits for the second core first (`Bitmap_before_free`), and the sizes in the list are copies, so changed pixels cannot lead a read outside a buffer.
- **One gap by reading, never reached:** `PageInVClip()` calls `bm_StoreFrame()`. While a picture is being collected that could free a texture which the unfinished list
  already names. All 698 clips that ten levels paged in came before the first picture, with an empty list. If clips are ever read later, take that call out first.

## Release, begun on 2026-12-28

`tools/getengine.sh` and `make release` make the three files of a release from a fresh clone; `.github/workflows/build.yml` does the same.
No release goes out before a person has saved, loaded and played a later level on the badge.

- **The engine's library is `d3-tanmatsu.hog`, 1.3 MB** (`tools/mkhog.py`), in place of upstream's `d3-linux.hog` of 20.7 MB: the same
  texts and pictures, and the script modules as names without content, because their code is in the plugin. The name differs from the
  one in the Steam folder, so a player cannot copy the wrong one. Builds made before this (`work/play3`, on the badge now) still
  need `d3-linux.hog`; a newer play build needs `d3-tanmatsu.hog` on the card before it starts.
- **`RELEASE=1`** is the play build with its own name (`com.annejan.descent3`), `d3.plg`, and without the tests' settings (`d3play.txt`). It
  looks for its files in the app's folder on the card or in the internal memory first, then in `/sd/descent3`.
- The app says which file of the game is missing (`files_there()`).
- Three headers that upstream's CMake writes are kept in `components/descent3/port/generated/`; SDL's headers come at a fixed commit, no
  longer from the PC's `/usr/include`.
- Checked on the PC: the owner's steps by keys with the new library give the same warnings and pictures as with the old one; the release engine
  comes to its menu on the simulator; `tools/reuse-check.sh` passes.
- **On the badge, 03:29 to 03:36** (commit e4f21df with `TEST_VOLUME=0`, which adds one call for the volume): with its three files in
  `/sd/apps/com.annejan.descent3` and nothing of the release in `/sd/descent3`, the app loads `d3.plg` from its own folder (346 ms) and comes
  to the main menu at 86.6 s, with 16.2 MB of PSRAM free there and 14.6 MB at the lowest point of the start. Without `d3-tanmatsu.hog` it says "A file
  of the app is missing: d3-tanmatsu.hog", and leaves for the launcher after 10 s (two of two). The text is from the log: the room was dark
  and the camera saw nothing. No level was flown with this build.
- **The same files from everywhere**: with `CONFIG_APP_REPRODUCIBLE_BUILD`, commit dfd1c5b built in the project folder and by the workflow's
  own steps in its container (`espressif/idf:v6.0.2`, a fresh clone) gave the same three files, byte for byte. The commit's name is in the
  app, so another commit, or a tag on this one, gives other files.
- The build of the first two slots (`work/play3`) has the same engine source but for a comment.
- To do before a release: the owner's play test (save, load, a later level), the message and the menu seen by eye, an install by the
  launcher from the app repository, the GOG edition, the repository on GitHub with one run of the workflow. The texts for the store are in
  `~/Projects/store-releases/descent3`.

### Menus without a mouse, 2026-12-28, for 0.1.1 (PC only)

The fault in 0.1.0, repeated on the PC with exactly one pilot and no mouse:

- The first page is PILOTS, with a list of one line. Arrows moved only within that list, so nothing changed. No button was lit. Only Tab went
  to the buttons, letters did nothing, and Esc said that a pilot must be created and selected. Enter did take the pilot.
- In the main menu arrows and letters worked, but nothing showed where the focus was. The engine shows it by adding the text to the picture
  twice, and the port's renderer has no adding mode.

What changed (patches 58 and 59; the code for the mouse is as it was):

- One pilot: it is taken, and the main menu is the first page. Two or more: the page, at the last used one, whose name is in
  `user/lastpilot.txt`. The engine's own setting for that is never written to the card by this port, as all other settings of that kind.
- An arrow that a list, slider or edit box has no use for goes to the nearest control in that direction. A held arrow repeats.
- The focus can be seen in the main menu, lists, sliders, edit boxes and the control slots. Enter on the second slot of a control now changes
  the second slot; before it was always the first.
- Esc on the PILOTS page takes the chosen pilot. An empty name for a pilot or a saved game gets one, so a pad alone can do both.

Walked by script, each picture looked at, with zero, one and two pilots: all pages of the options, both control pages, message boxes, new
game, load, save, abort, quit. Keys alone reach every control. A pad alone does not reach: the save, load and options windows in flight
(Alt+F2, Alt+F3, F2), Ctrl+C (clear a control) and the "?" help on the control pages, and names of one's own.

`host/keys/one-pilot.txt` is the script for the badge: menu, pad, PILOTS, level 1, back, Quit. 69 s on the PC without the badge's start.

Enter: the log of 0.1.0 with the fault has no Enter from the badge's keyboard. An older log of a session by hand has two, with the same task
priority, so the key does arrive in menus. Whether one was lost is open. The input line in the log now counts the events of the badge's own
driver by kind before any filter, and Enter apart.

Pad: in an older log the same pad, in from the start, counted as "there" from its first report at 73 s and worked. So "no pad" in the log of
0.1.0 fits a pad that nobody touched. The first report marks the pad as there and gives its buttons in the same step, so the first press counts:
read in the code, not seen on the badge.

### The menus of 0.1.1 on the badge, 2026-12-28, by script (test build of a3bad78)

- One pilot on the card: the log says that it was taken, and the main menu was there 90 s after the start, with NEW GAME lit.
- The script went through the menu by keys and by the pad's buttons, PILOTS, level 1, "Abort mission", back, and Quit to the launcher. The 11
  pictures show the pages and the lit controls of the PC run. No refresh of the panel was late (0 of 10531). Lowest free PSRAM: 10.2 MB.
- 30 keys came in and the game took 30. Enter was counted right (2 of 2 at the last count). The key task had priority 7 in every line.
- A Stadia pad was plugged in from the start: the USB host named it at 6.4 s. Nobody pressed it.
- The player's pilot, settings file and save, and the released plugin in the app's folder, are the same bytes as before the run.
- Two differences from the PC. The NEW GAME list shows each mission twice, because `/sd/descent3` is in the list of base folders twice, as
  additional folder and as the program's own. 0.1.0 has the same list of folders. The shield number has a percent sign behind it on the badge
  and not on the PC; the cause is not looked for.
- Not tested by this run: a press of the badge's own keys and a press on a real pad.

### Repairs for 0.1.2, night of 2026-12-29

1. **Settings were lost at each start.** Leaving the options wrote them into the engine's settings store in memory, and that store wrote its
   file only in its destructor, at a normal end of the program. The badge leaves by a restart. The file on the card held only the version and
   two empty folder records. Shown on the PC with the code of 0.1.1: after a change on each page and a new start, 3 of 5 pages differed. Now
   leaving the options writes the whole file beside the old one, and the start takes the new one only when its last line is there.
   `tools/settings.sh`: 0 of 5 pages differ, and the file is the same.
2. **Each mission twice.** `/sd/descent3` was in the list of base folders as `-additionaldir` and as the program's own folder. A folder that
   comes again now moves to the end of the list, and the list of missions leaves out a file name that it has.
3. **Windows of the flight.** Esc, and a pad's Start, open a menu with resume, save, load, options, mission log, guide-bot, keys and abort. By
   script on the PC each window was opened, used and left by the pad alone and by keys alone. Three faults came up on the way: B did not close
   the automap (it reads the stick itself, so the pad gave no keys), Esc held in a screen of the mission log also left the log's menu, and the
   window with the keys did not close by Esc.
   Random walks (`tools/flightwalk.py`): see the table below.
4. **Blinks.** `CONFIG_ESP_MM_CACHE_MSYNC_C2M_CHUNKED_OPS` with 16 kB, from tanmatsu-descent (25 of 4319 refreshes late before, 0 of 6146
   after, in Descent 1). In Descent 3 not measured. The script run of 0.1.1 had no late refresh, so another one with none proves no repair.

   | Walks of 160 steps | Seeds | Outcome |
   |---|---|---|
   | Pad alone, normal build | 1, 2, 3, 4 | four of four back by B alone, left by the power button |
   | Keys alone, normal build | 1, 2, 3, 4 | four of four |
   | Pad alone, address checks | 11, 12, 21, 22 | 11, 21 and 22 complete; 12 aborted the mission early and quit the game in the main menu |
   | Keys alone, address checks | 11, 12, 21, 22 | 12, 21 and 22 complete; 11 quit the game after step 150 |

   No walk had a crash, a report of the address checks or 25 steps without a picture. The normal walks 1 and 2 ran partly on code just before
   the last changes (Esc in the log's menu and in the window with the keys).

Older saves load on the PC with this code, and the flight goes on (`tools/oldsave.sh`). Made on the badge: level 1 from the run of the release
files of 0.1.0, level 1 found on the card before the run of 0.1.1, level 8 from a test build before 0.1.0. Made on the PC with the code of
0.1.1: level 1, with the same energy (98) after the load.

**On the badge**, 2026-12-29, test build of c0c4354 (`host/keys/night`, two starts, 13 minutes, nobody at the keys, by the badge's keys through
the BSP's queue): it came to its end, no step was missed, no crash. The settings after the new start were those before it (effects 0.70, music
0.30, gamma 1.44, view 74, depth 84, detail level 4). Each mission was in the list once. The pictures show the mission log, automap, objectives,
guide-bot, keys, save, load and abort. The save has its end mark, and the energy after the load was that before the save (97; 94 after more
shots). Flights in level 1: 29.6 to 33.3 pictures a second. 0 late refreshes in every part. Lowest free PSRAM 9.9 MB. The main menu came after
82 and 87 s, level 1 loaded in 48 s. Not on the badge: a real gamepad, a mouse, and a hand.

The test build writes only to `/sd/descent3-test` now, and can start itself again (`again` in the key file). `host/keys/night` is the test for
the badge, `tools/again.sh` plays it on the PC: the settings after the new start were those before it (effects 0.70, music 0.30, gamma 1.44,
view 74, depth 84, own detail level; at the first start 1.00, 0.50, 1.50, 72, 90 and the medium one).

Not done: the branch `save-blocks` (saves in blocks of 64 kB, with sound going on). Missing: the simulator over a save, the whole key script,
the patch on top of this branch, a run on the badge.

### 0.1.3: port kit v0.3.0, 2026-12-30

State before: 0.1.2 (tag v0.1.2, 64be52a) is released and in the app repository (pull request 420, merged on 2026-12-29; its `d3.plg` is
the one of the release). This work is on the branch `port-kit-0.3.0`, three commits and these notes on top of `fixes-0.1.2`.

1. **The start** (`main/main.c`, `port/app/d3_app.c`): steps app_main, nvs, badge, card (again for each try), log, report, screen, sound,
   controls, engine task with 20 s each; "engine file" 60 s; "game files" without a limit, because unpacking takes minutes and tells the
   stall detector about each file; a message on the screen 30 s, because it stays for 10 s. `tpk_start_done()` comes just before the engine
   runs. From there the stall detector looks.
2. **The report** of a crash, a stall or a hang goes to `/sd/descent3/crash.txt` too (a test build: `/sd/descent3-test/crash.txt`).
3. **picolibc**: the kit's `tpk_picolibc_fix` in the app's link in place of our fwrite() in `cf_WriteByte()` and `cfprintf()` (patch 0063 takes
   those two back). `tools/rv/putc.sh` on the simulator: one write outside the block without the repair, none with it.
4. **The stall detector left games that only waited.** `CONFIG_FREERTOS_USE_TRACE_FACILITY` was on in 0.1.0 to 0.1.2 already, with a limit of
   240 s, and only a card read and a picture of the flight counted as signs of life. Menus gave one only by the music that they read.

   | Quiet for, on the PC (`tools/watch.sh`) | 0.1.2 | now |
   |---|---|---|
   | main menu 75 s, options, missions, with music | under 1 s | 0.1 s |
   | main menu 40 s, music off | 42.1 s, all of it | 0.1 s |
   | briefing, 15 s there | 15.5 s, all of it | 0.1 s |
   | window to save, window to load, 10 s each | 10.3 s, all of it | 0.1 s |
   | Esc menu, mission log and map in flight, with music | under 1 s | 0.1 s |
   | loading screen of a saved game | 7.8 s | 0.1 s |

   So 0.1.2 goes back to the launcher after four minutes in a briefing, and what was not saved is lost. From the code and these figures; on
   the badge nobody waited that long. Now the look at the keys (`pump()`) and each picture (`soft_show()`) count too, and the limit is
   120 s. The longest load that was measured on the badge took 48 s in all.
5. `host/keys/kit/keys.txt` is the script for the badge. Each note names the longest quiet stretch since the note before.

Checks on the PC: saves of 0.1.0, 0.1.1 (level 1 and level 8, made on the badge or with its code) and 0.1.2 (made on the PC) load and the flight goes on;
the settings are the same after a new start (0 of 5 pages differ); the script for the badge ends in 147 s, also with address checks (no
report); two random walks of 160 steps, one by pad and one by keys, come to their end. In the build: `sdkconfig.h` has the trace facility,
the entry point is `tpk_start_entry`, `fdopen()` names `__wrap___bufio_put`, the page check of the app is silent. `d3.plg` is no image
of the bootloader (the app reads it into PSRAM), so that check does not apply to it.

Not tested: everything of this version on the badge. The kit's own example made a hang, a crash and a stall there, this app did not.

### 0.1.4: port kit v0.4.2 and ESP-IDF v6.1.1, 2027-01-01

From the tag v0.1.3 (fecf873), on the branch `update-kit-0.4.2`.

- **The volume at the start** is the launcher's (`tpk_audio_launcher_volume()`, read in `app_main()`: the game's task has its stack in PSRAM). Before, it was the
  kit's 100. The game never stored the speaker's volume, so there is no old value to sort out; the volumes of effects and music are the engine's own.
  Loudness in 90 s of a run by script on the PC: 54 s have sound (it stops while a level loads), with a median of -23 dBFS for a second, the loudest tenth from -18.5,
  a peak of -3.6 and no sample at the limit. The launcher at 70 is about 27 dB below the 100 of before. How that sounds has to be heard on the badge.
- **A tap of the pad and a click of the mouse**: nothing to change. `sample_pad()` collects the buttons every 10 ms in a task of its own, and
  `badge_hid_take_state()` gives each press and release since the last look.
- **ESP-IDF v6.1.1** needed no change of the code. The log's least free memory now counts from the start of `app_main()`, because v6.1's own value is 64 KB too low.

  | Release build | v6.0.2 | v6.1.1 |
  |---|---|---|
  | `descent3.bin`, bytes | 899,568 | 925,568 |
  | `d3.plg`, bytes | 3,486,208 | 3,486,208 |
  | Internal RAM of the app's sections, bytes | 103,128 | 104,080 |

  Other ports lost about 11 KB of free internal RAM by it. 0.1.3 had 152,495 bytes free at the least (on the badge, with a USB mouse), so there is room.
- **Run on the PC by script** (90 s, the play build of this version, Steam's files): main menu, briefing, level 1, a short flight, saved and loaded
  ("Game restored."), the power button. 17 pictures a second as set, the longest stretch without a sign of life 0.083 s. The script fired no shot.
- **`mkdir("/sd")` fails with EINVAL in v6.1.1** (EEXIST before), and that stopped the port of Elite Force. Not this game: the port's own `mkdir()` calls start at `/sd/descent3`, and `create_directories()` asks for the state
  first. The script above ran on the PC with a `mkdir()` that answers as the card does: saved and loaded, and the root was never asked for.
- Not run on the badge yet.

**0.1.4 on the badge, 2027-01-01, by script** (key test build of 4cb1db7, `keys.txt`; its folder is `/sd/descent3-test`, for its `d3.plg`
too): main menu at 49.0 s, level 1 at 95 s, flight 40.6 pictures a second over 16.1 s, `saveg000` of 654,022 bytes with the end mark,
loaded, end at 147 s. Volume 97 from the launcher. 35 gaps in the sound in the whole run; logs of the build before had 37 and 23. Least free
internal RAM 120,399 bytes, PSRAM 10.6 MB. No late refresh. The release build draws its main menu at 19 pictures a second. At 45 s it still
loads and shows no new picture for seconds: a look at that moment says nothing.

## Decisions for a port, if one starts

- Start from the branch `memory-cuts`: `patches/` on upstream `f139fdd`. The engine is changed inside, so this is a
  fork, not an unmodified submodule.
- 32-bit from the first day: `tools/build32.sh` builds the PC program with `-m32`, so struct sizes and the heap are
  close to the badge's.
- Check a change with `tools/check.sh` (levels 1, 4 and 8) and then with `tools/all.sh` (all 17 levels). Two of the
  crashes of this round showed only in the second.
- The script modules are built with the engine. A change to the size of `object` or of another struct in
  `Osiris_CreateGameChecksum()` needs a new `CHECKSUM` in `CMakeLists.txt`, or no script loads and the game goes on
  without them.

## Lessons for the skill

- **A stall detector that hears only card reads and game frames ends a game that waits for the player.** Descent 3's briefings, its windows to
  save and to load, and its main menu with the music off gave no sign of life; music that is read from the card hid it in the other menus.
  Call `tpk_crashlog_progress()` in the look at the keys, and measure it: print each stretch over a second without a call on the PC while a
  script leaves every window open, once with the music off. Source: tools/watch.sh, host/keys/waits.txt. Badge: no. Belongs: diagnostics.md.
- A new port kit changes `dependencies.lock` (the hash of its manifests) in the first build. Commit it with the
  update. Source: the commit "Component lock". Badge: no. Belongs: scaffold/build.md.

- **Test the end of a large level, not only its flight.** Screens between levels may load everything at once while the old level is still in
  memory: in Descent 3 a briefing took 9 MB, and no flight, save or load by script had shown it. End each level by the state that its
  script sets, and note the lowest free memory at each screen (measured on the PC; on the badge 2.0 MB free after the small level 1).
- **A test script must not wait for a line of the engine's log if the log thins out repeats.** On the PC it came, on the badge not.
  Wait for lines that the port writes itself, and from a mark set just before the key.

- "No-go on memory" from a first scout is a question, not an answer, when the memory is tables and copies: Descent 3 went from 71 to 100 MB (levels 1 and 8, 32-bit, static data included) to 17 to 22 MB with the same game play in a scripted tour, in one day on the PC. Judge by what the memory is (sort the heap by call stack), not by its size. Source: SCOUT.md "Second scout", results/cuts.tsv. Badge: no. Belongs: choosing.md.
- Untouched pages hide memory in an RSS figure: the first scout read 64 MB of anonymous RSS where the 32-bit heap plus .bss is 71 to 79 MB. A badge has no lazy pages. Count the heap and the static data, not RSS. Source: results/cuts.tsv, row base. Badge: no. Belongs: choosing.md.
- Build the scout with `-m32` and count the engine's own blocks by replacing malloc in the program and leaving out callers in SDL and libdbus; `__builtin_return_address` chains give the heap by call stack. Struct sizes, alignment and block sizes are then close to the P4's. Source: upstream renderer/scout_heap.cpp (patches/), tools/build32.sh. Badge: no. Belongs: choosing.md.
- A scripted tour with fixed time steps, a hash of all objects each frame, a hash of all polygons and a picture at some views tells for each cut whether it changed the game. It found every error of this round but one kind: a refused sound or a script module that does not load leaves state and pictures equal or merely shorter. Compare the kinds of warnings in the log as well. Source: tools/cmprun.py, tools/cmplog.sh. Badge: no. Belongs: diagnostics.md.
- Zero the heap before you compare runs. Descent 3's Thief script reads fields that it never set (`thief_data`, scripts/AIGame.cpp), so the state changed with every change of the heap layout. On the badge give such an engine zeroed memory too. Source: the patch "Scout: heap memory starts as zeros" in patches/. Badge: no. Belongs: diagnostics.md.
- A static table "with the maximum of the campaign" needs a page table, not a smaller maximum, when the count is not known: `PagedTable<T,N>` keeps `table[i]` in the code and allocates pages of 64 to 256 entries on first touch. A loop over all entries must ask `has(i)` first, or it allocates everything. Source: upstream lib/pagedtable.h. Badge: no. Belongs: storage-memory.md.
- A guessed lower maximum breaks things quietly: 512 sound objects instead of 3000 refused 1,775 sounds in level 1, seen only in the log. Source: tools/cmplog.sh on the runs `base` and `statics`. Badge: no. Belongs: storage-memory.md.
- One store with "least recently used goes first, only between frames" served textures, lightmaps, samples and models. Data used in this frame stays, so pointers from one frame are safe. Give the store a hash for data that the game may write into (HUD pictures, lightmaps): a changed one must not go. Source: upstream bitmap/bitmain.cpp, bitmap/lightmap.cpp, model/polymodel.cpp. Badge: no. Belongs: storage-memory.md.
- When models are paged, code that asks every robot for a gun count each frame brings all of them back each frame. Keep the small lists (guns, attach points, counts) in memory and drop the geometry only. Source: upstream model/polymodel.cpp, FreePolymodelParts(). Badge: no. Belongs: storage-memory.md.
- libacm (Interplay ACM music) keeps a table of 256 kB for each open stream that is only a multiplication: `sample = index * step`. Output identical on 47 streams of Descent 3. Its 64 kB read buffer can be 4 kB. Source: upstream third_party/libacm/decode.c. Badge: no. Belongs: audio.md.
- Collision or visibility lists that are computed for all rooms at once need their work memory for all rooms at once. One room at a time took the peak of the load from 118.5 to 101.5 MB without a change in the result. Source: results/cuts.tsv, row aabb. Badge: no. Belongs: storage-memory.md.
- Rounding a bounding box to 16 bits is safe for the test, not for what is derived from it: sort order, room centres and path points changed the game state until they were computed from the exact vertices again. Round only what is stored. Source: upstream Descent3/BOA.cpp, ComputeFaceBoxes(). Badge: no. Belongs: storage-memory.md.
- Measure instructions a frame on the largest level as well, not only on the first: Descent 3's level 8 costs 3.6 times level 1 (19.0 against 5.2 million, median), and the first scout called the CPU side "not a problem" from level 1 alone. Source: SCOUT.md, "Speed". Badge: no. Belongs: choosing.md.
- `perf_event_open` for the thread's own user instructions, read around the game frame, gives instructions a frame in a 32-bit build where valgrind has no 32-bit tool. The kernel setting `perf_event_paranoid` 2 allows it. Source: upstream renderer/scout.cpp, scout_instructions(). Badge: no. Belongs: diagnostics.md.
- A rate in ms per million PC instructions belongs to a kind of code. PicoDrive's 4.0 is a loop in internal RAM; Grim Fandango's 12.2 was a debug build with `sqrt` in double and heap locks, and the same engine worked out at 5.5 to 6.8 after those were fixed. Say which one an estimate uses. Source: tanmatsu-picodrive NOTES.md, tanmatsu-grim NOTES.md; the second rate is a division of their figures. Badge: yes (theirs). Belongs: choosing.md.
- A program and its script modules must come from the same build in a comparison: with modules of another build this engine starts, plays and reports fewer instructions and less memory. The run script must fail on "Unable to load module". Source: tools/run32.sh. Badge: no. Belongs: diagnostics.md.
- An engine with its own signal handler can leave a crash with exit code 0. A check script must look for the last line of the plan, not for the code. Source: tools/run32.sh. Badge: no. Belongs: diagnostics.md.
- When data is paged, search for every `&table[i]` in the engine, also in the module that owns the table: each one is a pointer to data that may be gone. Three crashes of this kind passed the check on three levels and showed on others, so run all levels. Source: tools/all.sh, results/campaign.tsv. Badge: no. Belongs: storage-memory.md.
- An app that is linked with `--wrap=exit` for its plugin loses `__wrap_exit` when no code of the app itself calls exit(): the linker drops it, and the plugin then gets the C library's exit(). Add `-Wl,--undefined=__wrap_exit`, and look in the plugin's disassembly for calls to `<exit>`. Source: components/descent3/CMakeLists.txt. Badge: no. Belongs: scaffold/build.md.
- `errno` is thread-local in the app, so a separately linked plugin cannot name it, and every C++ file that reads it has a weak reference `_ZTH5errno` that must not become `--undefined`. Force-include a header that makes `errno` a call to the app. Source: components/descent3/port/plugin/d3_prefix.h, plugin/plugin_externs.py. Badge: no. Belongs: scaffold/build.md.
- Search an engine for tmpfile() before its first badge run: ESP-IDF has the function but no folder for it. Source: upstream lib/packedblock.h. Badge: no. Belongs: storage-memory.md.
- Descent 3 reads its data a byte at a time: 12.4 million reads in the load of level 1. Four aligned 16 kB buffers in the engine's own file layer, with read() below them, make 16,000 to 27,000 card reads of it. Source: upstream cfile/cfile.cpp. Badge: no. Belongs: storage-memory.md.
- A card folder for a speed test can be small: record how far each file in the libraries is read (`D3_FILES`), cut each after that byte, write zeros for sound samples and pack it. 194 to 203 MB opened by the two levels became 65 MB, 18.2 MB packed, with equal state hashes. Record a run that pages in everything the level names as well, or another route through the level finds cut files. Source: tools/cardfolder.py, tools/slot.sh. Badge: no. Belongs: storage-memory.md.
- A 32-bit PC program from the badge's own source list, null renderer and settings file finds most errors before the first upload, and its state hashes prove that the badge edits changed nothing. Source: host/. Badge: no. Belongs: diagnostics.md.
- Without `perf` a sampler is short: a perf event that signals every million user instructions, frame pointers, and `addr2line`. Descent 3's level 8 spends 65% in object movement (41% in ray tests), 21% in the picture's front end. Source: host/host_main.cpp, tools/hostprofile.py. Badge: no. Belongs: diagnostics.md.
- Profile an engine before you judge it by its first badge run: `sqrt()` of a float in C++ is the C library's double when the file has not the `std::` overloads in the global namespace. Single precision and -O3 in the busy files only took Descent 3's level 8 from 179 to 109 ms a frame (mean), in 20 lines of CMake and one header. Source: components/descent3/engine.cmake, port/plugin/d3_float.h; run/badge8p and run/badge8f. Badge: yes. Belongs: symptoms/6-slow.md.
- The engine's stack in internal RAM instead of PSRAM gave 1% (178.9 against 177.3 ms, and the first run had the profiler on). It costs 100 kB: do not spend it for an engine whose data is in PSRAM. Source: NOTES.md, badge results. Badge: yes. Belongs: symptoms/6-slow.md.
- A test folder with cut files can cost time that the real one does not: a stream that fails to open was tried again each frame, 110 ms each time. Grep the log of the PC run on that folder for warnings, not only for errors, and compare hashes AND warnings. Source: tools/cardfolder.py. Badge: yes. Belongs: diagnostics.md.
- The rate of Descent 3 (float game code, collision, data in PSRAM) was 9.6 to 11.5 ms for a million PC instructions as built from upstream and 7.0 (level 8) with both sides in single precision and -O3. Source: tools/badgerate.py. Badge: yes. Belongs: choosing.md.
- `addr2line -f` names the inlined function, so a profile of template code falls apart into one-line helpers. Sum by symbol from `nm` for the plugin and the app together. Source: tools/badgeprofile.py. Badge: yes. Belongs: diagnostics.md.
- `-ftrivial-auto-var-init=zero` is not free in a hot function: a list of 64 pointers on the stack is cleared on each call. 8% of Descent 3's level 8 was memset() in ROM for that. Mark arrays that are written first with `__attribute__((uninitialized))`. Source: lib/noinit.h, tools/romcallers.py. Badge: the cost yes, the gain not yet. Belongs: symptoms/6-slow.md.
- Time in the ROM has no reliable name: the badge's ROM is a later revision than the ELF of the toolchain. Use the absolute symbols of application.elf, and find the caller by the return address in the profile's stack words. The first guess here (soft double) was wrong for more than half. Source: tools/romcallers.py. Badge: yes. Belongs: diagnostics.md.
- Prove a shortcut in a game's code twice: a hash of all objects per frame over all levels, and a build that does the full work beside the shortcut and counts differences. Source: host/build.sh check. Badge: no. Belongs: symptoms/6-slow.md.
- When rounding changes on purpose, compare against chaos, not against zero: run the old build once more with every robot moved by 0.0001 units and see how far that grows. Source: tools/floatcheck.sh. Badge: no. Belongs: diagnostics.md.
- Give stores of paged data what the level leaves over at its first frame, and shrink them before a load of a level or a saved game, which is the peak. Rank the stores by time saved per MB: here models and sounds, not textures. Source: d3_share_memory(). Badge: no. Belongs: memory.
- A sound that starts out of earshot was read from the card only to learn its length. Look at what a sound engine loads before it asks whether the sound is heard. Source: sndlib/hlsoundlib.cpp. Badge: no. Belongs: symptoms/6-slow.md.
- A drawing test before a renderer: the null renderer keeps the polygons of a frame and draws the same list in several ways, each timed, so one run gives the engine and the price of flat, textured and lit pixels. It took 400 lines, and the PC's pictures show whether it is honest. Source: port/plugin/d3_draw.cpp. Badge: not yet. Belongs: choosing.md.
- Descent 3's real polygons at 400x240 cost 81 to 86 ns a tested pixel flat, 180 to 194 textured with perspective every 16 pixels, 270 to 305 with coloured light from a lightmap (bands in internal RAM, 32-bit depth, textures in PSRAM), and 20% more while the engine runs on the other core. A level draws 2 to 2.8 screens of pixels a frame. Source: port/plugin/d3_draw.cpp, tools/badgedraw.py. Badge: yes. Belongs: choosing.md.
- State hashes prove equality only within one processor: the badge's run of a float game differed from the PC's in the first frame, while two badge runs were equal in all 934. Compare badge with badge. Source: work/slot4/badge. Badge: yes. Belongs: diagnostics.md.
- An engine that sorts from far to near for a graphics chip draws each pixel 2 to 3 times in software. Keep the polygons of a picture in a list, draw the solid ones from last to first with a depth test, then the others in their order: hidden pixels cost a compare and no texel. Many "transparent" faces are not: scan the texture for holes once. Source: port/plugin/d3_raster.cpp, d3_null_gl.cpp has_holes(). Badge: not yet. Belongs: symptoms/6-slow.md.
- Replay captured frames through the badge's compiler in an instruction simulator, and fit the cycles on code that was timed on the badge before. x86 instructions said the first version of the new renderer was 4 times cheaper; the simulator said 1.2 times, because the time was in setup for each 16 pixels. Then `addr2line` per source line showed what to change: 56 to 32 ms. Source: tools/rv/. Badge: not yet. Belongs: choosing.md, "An estimate from PC instructions is a floor".
- Price a cheaper look in that simulator before you build it: no lightmaps gave 0 ms and no faces under 16 pixels gave 1 ms, 320x192 gave 9 ms. Source: NOTES.md, DEFS of tools/rv/all.sh. Badge: no. Belongs: symptoms/6-slow.md.
- Light in unsigned 16-bit steps between corners must not reach zero: rounding goes a little below and that is the brightest value. A few dozen coloured pixels in dark places passed a PSNR check of 30 dB; a count of "far brighter than every neighbour in the old picture" found them, and so did a look at the sheet. Source: tools/specks.py. Badge: no. Belongs: symptoms (wrong colours).
- Rounding down in each blended layer turns smoke yellow in RGB565, since blue loses most. Add a half before the cut. Source: d3_raster.cpp over_c(). Badge: no. Belongs: symptoms (wrong colours).
- A renderer on the other core reads textures one picture longer than the engine thinks. One hook before pixels are freed, which ends the picture, is enough; test it with stores that are far too small under the address sanitizer. Source: patch 43. Badge: no. Belongs: symptoms/6-slow.md.
- To move a mixer to the other core without a race, split it: the game thread advances every sound and notes the pieces (pointer, start, length, volumes), and the other core only adds them. Copy the pieces of streams, and finish before samples are freed. State and sound were equal bit for bit, where a mixer thread as on a PC makes "is it still playing" depend on timing. Source: patch 45, port/plugin/d3_mix.cpp. Badge: not yet. Belongs: audio.md.
- A silent test folder (samples are zeros) proves nothing about sound: compare the sound's hash with the real samples. Source: tools/cardfolder.py --silent. Badge: no. Belongs: diagnostics.md.
- exit() of a C++ game runs its atexit handlers, which may play the game's scripts on half-freed objects. On the badge go straight to the launcher. Source: upstream Descent3/object.cpp FreeAllObjects(). Badge: no. Belongs: diagnostics.md.
- Two cores in one PSRAM cost more than the usual 20%. Descent 3 at 400x240 with the panel on: the drawing took 1.46 times as long beside the engine, and the engine 1.14 times. With 1.2 and 1.04 level 8 was estimated at 44.9 ms and measured at 54.2; level 1 at 43.0 and 46.0. So estimate with 1.45 and 1.15, or let the test build do the same scene in turns (50 pictures with both cores, 50 with one) and take the factors from it. After that, estimate from times that were measured with both cores busy. Source: NOTES.md "Badge results, 23:47", tools/twocores5.py. Badge: yes. Belongs: choosing.md, symptoms/6-slow.md.
- Set the bar in writing before the measurement, with the action for each outcome. Here 18.4 pictures a second fell between "worth playing" (20) and "stop" (15), and the next step was already decided. Source: NOTES.md "The bar". Badge: yes. Belongs: choosing.md.
- A build that measures two levels is not a build that plays: the play build needed the scripts of all levels, menus at 640 x 480, lines and rectangles, and full game files instead of cut ones. List what the measuring build leaves out when you make it. Source: NOTES.md "The play build". Badge: no. Belongs: choosing.md.
- An engine that clears the depth buffer between two worlds (cockpit over the level, small view, automap) needs no second pass in a renderer that draws the solid faces from last to first: give each pass the next range of the same depth buffer. It costs nothing, and what the cockpit hides is still not drawn. Source: d3_raster.cpp r_pass(). Badge: no. Belongs: symptoms/6-slow.md.
- Play a port on the PC through the badge's own input code: stand-ins for FreeRTOS queues, the BSP queue and the HID state take 300 lines, a text file plays the person ("tap 1c", "until Game paused"), and a line with the ship's speed each quarter second shows what every key does. It found a menu cut off at 400 x 240 and a pad that could not leave the map. Source: host/play_shim.cpp, host/keys/. Badge: no. Belongs: diagnostics.md.
- The port kit's USB tasks ("usb_events", "hid_events") have priority 2 on core 1. A renderer that fills core 1 at priority 4 leaves them the gaps between two pictures only. Raise them with the key task, above the drawing. Source: d3_input.c usb_task(). Badge: no, found by reading. Belongs: symptoms (stuck or late keys).
- To prove that a second variant leaves the first alone, build the first again and compare the files with `cmp -l`: with the build time and hashes aside, every other word must have a reason. It takes a minute to read and is stronger than a run. Source: NOTES.md "The play build". Badge: no. Belongs: diagnostics.md.
- A wait loop with `pgrep -f name` in a shell command finds its own command line and never ends. Wait for the task's end or for a line in its output. Source: this session. Badge: no. Belongs: SKILL.md, working method.
- The badge build's own object files can run on the PC in a small RISC-V simulator with the P4's caches: a bare main with file calls (200 lines) links with them, and a level loads in a minute. Level 8's state hashes equal the badge's, which no PC build managed, and its parts of a picture were within 5 to 11% of the badge's without fitting (instruction 1.3 cycles, first cache 10, PSRAM 187). It gives cost by function, with cache misses, without the badge. Source: tools/rv/engine.sh, tools/rv/enginecost.py. Badge: compared with slots 4 and 5. Belongs: diagnostics.md, symptoms/6-slow.md.
- `-ftrivial-auto-var-init=zero` clears every local array at each call. A 4,000-byte array in the function that hands over one polygon was 2.7 MB of clearing a picture, about 4 ms with the other arrays. An x86 profile hides it (memset is one fast instruction there). Mark such arrays as uninitialised, and count the bytes that memset() gets by caller. Source: d3_null_gl.cpp hand_over(), RVSIM_WATCH in tools/rv/rvsim.c. Badge: no, simulator. Belongs: symptoms/6-slow.md.
- Look at what a start does with files that the port no longer needs: script modules were still copied out of the library to the card, 59 of 134 s, although they are linked in. Source: work/play1/d3-log.txt. Badge: yes. Belongs: symptoms (slow start).
- Log each arrival of a USB device, not only the first: a later "who was plugged in" cannot be answered otherwise. Source: d3_input.c d3_host_mouse(). Badge: yes. Belongs: diagnostics.md.
- picolibc up to 1.8.11 (ESP-IDF 6.0.2) writes one byte behind a file's buffer when fwrite() has filled it exactly and fputc(), fputs() or fprintf() follows. It breaks the heap's next block, and the crash comes at a later malloc(). Use fwrite() only on a file that is written with both. Source: tools/rv/putc.sh, upstream cfile/cfile.cpp cf_WriteByte(). Badge: yes (the crash). Belongs: storage-memory.md.
- A heap that checks every access costs little in an instruction simulator: blocks are never given out twice, a byte of state for each byte, and each write outside a block is printed with its callers. It found in one run what the address sanitizer on the PC cannot see, because the fault was in the badge's C library. Source: tools/rv/rvsim.c heap_malloc(), CHECK=1 tools/rv/play.sh. Badge: no. Belongs: diagnostics.md.
- Test saving on the badge in the largest levels and more than one, not only in level 1: two of four levels crashed, always the same two, because the lengths of the written pieces decided it. Source: NOTES.md, the night of 2026-12-28. Badge: yes. Belongs: SKILL.md, play test.
- Code of which only one part is needed at a time (a level's script) can be an overlay of a plugin: same address for all, `--no-check-sections`, the sections chosen by the namespace in their names, constructors run at each load, and a check that no relocation from outside names it. 1.1 MB of PSRAM in every level. Source: plugin/link_plugin.py, tools/overlayrefs.py. Badge: yes. Belongs: storage-memory.md.
- Give a test its own folder for pilots and saves by a setting (D3_USER), so a scripted run on the badge cannot touch the player's. Source: d3_stubs.cpp SDL_GetPrefPath(). Badge: yes. Belongs: diagnostics.md.
- After a crash the app starts again and a scripted run opens its log file anew, so the frames of the crash are gone. Fetch the system log, which rotates, and give a run's log a name that the next start does not reuse. Source: work/play2. Badge: yes. Belongs: diagnostics.md.
- When an engine finds its script modules through a library file made for the PC, look at what is in it before you ask the player to copy it. Descent 3's `d3-linux.hog` was 20.7 MB, 19.4 MB of it x86 modules that a plugin with the scripts inside never loads: the same list with empty modules is 1.3 MB, small enough to ship with the app. Give it a name of its own, so the file in the player's game folder cannot take its place. Source: tools/mkhog.py. Badge: no, PC only. Belongs: releasing.
- A port whose engine is a patched clone in an ignored folder does not build for anyone else. Fetch it with a script at one commit and apply `patches/` there (`git fetch --depth 1 origin <commit>`), and test it with a fresh clone of the repository: that found headers taken from an old CMake folder and from the PC's `/usr/include`. Source: tools/getengine.sh. Badge: no. Belongs: scaffold/build.md.
- A peak that comes back every 256 pictures is a picture number kept in 8 bits. Things that were never drawn hold 0, and pass for "drawn last time" once in 256. Look at the distance between two gaps in the sound, times the rate: 14.4 s at 17.4 a second gave it away. Source: patches/0055. Badge: the peaks yes (work/slot6), the repair no, PC only. Belongs: symptoms/6-slow.md.
- Give the mixer a turn at every read of the card within a picture: after each texture, and between pieces of 64 kB of a long sample. The scripted flights of levels 1 and 8 had no gap (the longer flight of level 1 before that had 8). Put the hook where the data is read, not where it is drawn: the reads that still made gaps were lightmaps read by moving lights. Source: patches/0054, 0057, work/slot6. Badge: yes for 0054, no for 0057. Belongs: sound.
- Log each gap in the sound with its time and length, and each picture over 90 ms with its parts and the kB read. One slot then names the cause of every gap without a second run. Source: d3_main.cpp, work/slot6/log10.txt. Badge: yes. Belongs: diagnostics.md.
- A flight by script measures sleeping robots. In the slot the same level ran at 12.5 pictures a second in place of 20, because shots woke 24 walkers that cost 15 times as much awake. Measure a fight, or force the state (a setting that keeps them walking) so that it repeats. Source: D3SCOUT_WALK, work/slot6. Badge: yes. Belongs: diagnostics.md, choosing.md.
- Load a briefing's pictures with the page that shows them: after the largest level 5.7 MB stayed free at the pages, where 4.5 MB had been missing by the PC's count. Source: patches/0053, work/slot6. Badge: yes. Belongs: storage-memory.md.
- An engine's log may drop a line that repeats. A script that waits for a line must wait for one that is never dropped, or it waits for ever. Source: the badge test's keys, work/slot6. Badge: yes. Belongs: diagnostics.md.
- Claim the badge for the run and for the clean-up: the claim ran out while the release stood in its menu, and the files of the test were still to be removed. Source: the slot of 14:55. Badge: yes. Belongs: diagnostics.md.
- Before you compare pictures of two programs, compare one program with itself. With two cores drawing, seven of 87 pictures differed without any change. Source: D3_DRAW=6 against 5. Badge: no. Belongs: diagnostics.md.
- A helper that fills a struct with "all memory numbers" hides a heap walk from every caller: here the heartbeat, a report every 10 s, and a test that asked 50 times a second for the free size alone. Keep the largest free block out of it, and grep the linked app for callers of `heap_caps_get_info`, not only the source. Source: port/app/d3_app.c, `d3_host_memory()`, 2026-12-28. Badge: yes, 10 late refreshes in 7223 with the walks and 0 in 17778 without. Belongs: symptoms/5-picture.md.
- Only the core that serves the panel's interrupt matters: 12 heap walks by a task on core 1 made no refresh late, five of eight on core 0 made two late each. A heartbeat pinned to the other core can hide the fault that a report in the game's own task has. Source: port/play/d3_refresh.c, work/slot7. Badge: yes. Belongs: symptoms/5-picture.md.
- Put the old behaviour behind a switch and count in one run: ten late refreshes with it, none after it, and a person at the panel who saw the same ones. Source: `walk on` in tools/mkkeys.py, work/slot7. Badge: yes. Belongs: diagnostics.md.
- A test build can be slower than the release for a reason of its own. The key test polled the free memory with interrupts off, so its pictures a second cannot be given as the release's. Source: port/play/d3_keys.c, `pause_ms()`. Badge: level 8 went from 12.5 to 14.6 and level 9 from 17.4 to 19.3 pictures a second, with other repairs in the same build. Belongs: diagnostics.md.
- To name the writes that race with a second reader, make the shared pages read-only while it reads and print the call chain in the SIGSEGV handler: it named five functions in a minute, where the thread checker had no 32-bit version. A system call that reads into such a page fails with EFAULT, and two of three runs hung after they had found enough. Source: tools/pixel-watch.patch. Badge: no. Belongs: diagnostics.md.
- To find the worst case of a race between cores, start the second one late (`D3_OTHER_LATE_US`) under the address sanitizer. Source: host/host_main.cpp. Badge: no. Belongs: diagnostics.md.
- Test every menu with keys alone and with a pad alone, from an empty card folder and from one with exactly one profile. A list of one line swallows the arrows, and a game made for a mouse can look dead although it works. Take a picture after each key: "the key arrived" in a log does not show that a person can see it. Source: patches/0058, 0059. Badge: the fault yes, the repair no. Belongs: SKILL.md, play test.
- A menu that shows its focus by additive drawing shows nothing in a renderer without that mode. Look for each blend mode that the menus use. Source: Descent3/mmItem.cpp. Badge: yes. Belongs: symptoms (menus).
- A pad has no letters: every name box needs a default when it is left empty. Source: patches/0059. Badge: no. Belongs: SKILL.md, play test.
- Log the input driver's events by kind before any filter. A log that says "0 keys taken" cannot tell a key that was lost from one that was not pressed. Source: port/play/d3_input.c. Badge: no. Belongs: diagnostics.md.
- Settings that an engine writes when it exits may never reach the card when the app leaves by another way. Check by a second start which choices it still knows. Source: Descent3/init.cpp SaveGameSettings(). Badge: no. Belongs: symptoms.
- **A program that never ends normally never saves what it saves at its end.** A port leaves by a restart, so settings that the engine writes to its file only in an exit path are lost, and nobody sees it in a test of one start. Test: change a setting on each page, start again, compare the pages and the file. Source: tools/settings.sh, 2026-12-29. Badge: not yet. Belongs: conventions of releases, checklist.
- **A window that reads the stick itself needs its own "back".** A pad that gives keys only while nobody reads the stick goes silent on such a screen (the automap): the way in works, the way out does not. Let the engine tell the port that the screen is open, and keep the button's key down until it is up, or one press leaves two windows. Source: port/plugin/d3_sdl_input.cpp `D3_map_open`, 2026-12-29. Badge: not yet. Belongs: input.
- **"Is Esc down" in a parent window closes it with the press that closed the child.** At 100 ms a tap it depends on the frame. Wait until the key was up once. Source: Descent3/TelCom.cpp, 2026-12-29. Badge: not yet. Belongs: input.
- **Windows with a key of their own have no pad button.** Give Esc and Start one small menu that leads to all of them, instead of more button combinations; the old keys stay. Source: `FlightMenu()` in Descent3/gamesequence.cpp. Badge: not yet. Belongs: input.
- **`pgrep -f` in a wait loop finds the shell that runs the loop**, because the pattern is in its own command line: the loop never ends. Wait for a process number. Source: 2026-12-29. Badge: no. Belongs: working notes.
