# Second scout, 2026-12-26: can the memory be cut enough?

**Verdict: yes on the PC, for the whole campaign. All 15 campaign levels and both secret levels fit in the budget of 23.5 MB, with a save, a
load and the tour in each. Level 1 needs at most 17.6 MB, the largest (level 8) 22.7 MB.** The first verdict (no-go on
memory, below) is replaced by this section. **Speed is now the open question: a frame of level 8
costs 3.6 times the instructions of level 1, an estimate of 105 to 232 ms on the badge before any pixel.** Nothing ran on a badge.

MB is 10^6 bytes. **Measured** = counted in a run on the PC in 32 bits. **Estimate** = worked out from other figures.


2026-12-27, measured on the badge without a renderer: a frame of level 8 takes 93 ms (median; 166 before single precision)
and of level 1 31 ms. Level 8 leaves 7.8 MB of PSRAM free, level 1 13.4 MB. See `NOTES.md`, "Badge results".

## The budget

| Item | MB | From |
|---|---|---|
| PSRAM free at the engine's first turn, engine as a plugin in PSRAM | 27.07 | measured on the badge by tanmatsu-grim (NOTES.md) |
| Two colour buffers 400x240, 16 bits | -0.38 | size |
| Depth buffer, 16 bits | -0.19 | size |
| Lists of triangles for a renderer on two cores | -0.5 | estimate |
| Code of the scripts (all campaign modules are 1.0 MB, one level needs a part) | -0.4 | estimate |
| Spare | -2.0 | the task |
| **Left for the engine: heap, .data and .bss** | **23.5** | |

The pixels of the textures are inside the engine's figure: the bitmap store of the engine is the texture cache.
Grim's plugin area held an engine of about the size of this one (2.55 MB of RV32 text). The PC heap is an upper bound:
Grim measured 19.15 MB on the badge where the PC counted 22.24.

## The first figures, again in 32 bits

`tools/build32.sh` builds upstream with `-m32`; `renderer/scout_heap.cpp` counts the engine's own blocks (not SDL's, not
those of the GL driver's upload buffers). With 12.11 MB of static data, before any cut:

| Level | First scout, RSS in 64 bits | Heap + static, highest in play | While loading | After a save and a load |
|---|---|---|---|---|
| 1 | 64.2 | 71.5 | 76.7 | 79.4 |
| 4 | 90.3 | 101.8 | 118.5 (change from level 1) | not run |
| 8 | 92.9 | 100.1 | 115.2 | 116.9 |

The first figures were too low, not too high: RSS leaves out pages that were never touched, and a badge has no such pages.

## The cuts

One commit each in `patches/`, measured by `tools/check.sh` with fixed steps of 16 ms and one random seed: level 1 with
tour, save, load, tour, change to level 4, tour; level 8 with tour, save, load, tour. Highest heap + static data, MB
(`results/cuts.tsv`):

| Cut | What | Static | 1 play | 1 load | 1 after save, load | 4 play | 8 play | 8 load | 8 after save, load |
|---|---|---|---|---|---|---|---|---|---|
| `base` | before the cuts | 12.11 | 71.49 | 76.68 | 79.37 | 101.82 | 100.09 | 115.21 | 116.88 |
| `aabb` | Collision lists: computed for one room at a time, kept in one exact block per room | 12.11 | 71.46 | 70.18 | 71.62 | 101.75 | 100.00 | 98.02 | 99.24 |
| `rooms` | Rooms: exact pool size, 16-bit texture coordinates | 12.11 | 61.84 | 60.39 | 61.83 | 78.01 | 77.22 | 75.23 | 76.46 |
| `texpage` | Textures: read on first use, dropped by least recent use above 3 MB; vclip frames as well | 12.17 | 51.29 | 49.86 | 51.20 | 63.10 | 64.10 | 62.15 | 63.23 |
| `sound` | Sound: samples read on first play, 1 MB kept; stream buffers of 0.19 s | 12.17 | 45.52 | 45.04 | 46.21 | 55.98 | 57.43 | 56.58 | 57.57 |
| `terrain` | Terrain: normals computed from the heights, rotated points only for the cells and rooms of a frame | 10.71 | 38.43 | 37.54 | 39.12 | 48.91 | 50.12 | 49.07 | 50.31 |
| `tables` | Lightmap, lightmap info and special face tables: memory for the entries in use; dynamic lightmaps in 256 kB | 8.96 | 35.23 | 34.34 | 35.96 | 46.47 | 48.01 | 46.97 | 48.20 |
| `objtypes` | Object types: AI, weapon and animation data packed until the type is used | 8.97 | 35.24 | 34.35 | 35.97 | 43.50 | 48.02 | 46.98 | 48.21 |
| `stat` | Scout: what a level holds | 8.97 | 35.24 | 34.35 | 35.97 | 43.50 | 48.02 | 46.98 | 48.21 |
| `statics` | Static tables: sized to the level or allocated by need; network buffers for one player | 6.69 | 32.93 | 32.12 | 33.76 | 41.39 | 46.08 | 45.02 | 46.26 |
| `halftex` | Textures: half as wide and high in memory | 6.69 | 32.95 | 31.32 | 33.78 | 41.43 | 46.12 | 44.22 | 46.39 |
| `facebox` | Rooms: bounding boxes of faces in 16 bits | 6.69 | 32.73 | 31.10 | 33.56 | 40.91 | 45.60 | 43.70 | 45.87 |
| `models` | Polygon models: 16-bit texture coordinates and vertex normals, alpha only where used, no stored face boxes | 6.69 | 32.24 | 30.61 | 33.07 | 40.13 | 44.65 | 42.75 | 44.92 |
| `bsp` | BSP tree: nodes of a level in blocks, leaves shared | 6.69 | 32.24 | 30.61 | 33.07 | 40.13 | 43.83 | 41.92 | 44.10 |
| `terrain2` | Terrain: 14 bytes a cell instead of 20 | 6.29 | 31.84 | 30.21 | 32.67 | 39.73 | 43.43 | 41.53 | 43.70 |
| `lightmaps` | Lightmaps: read again from the level file, dropped by least recent use above 1 MB | 6.29 | 32.01 | 30.38 | 32.84 | 35.67 | 40.32 | 38.41 | 40.59 |
| `tracklocks` | Track locks by need; scout: handles in use | 6.07 | 31.79 | 30.16 | 32.62 | 35.45 | 40.10 | 38.19 | 40.37 |
| `objpack` | Object types: packed again after the tables are read and at level start | 6.07 | 28.36 | 26.68 | 29.14 | 35.02 | 36.78 | 34.75 | 37.06 |
| `procs` | Procedural textures: bitmaps allocated on first use, freed with the level | 6.07 | 26.39 | 24.65 | 27.17 | 32.96 | 34.85 | 32.72 | 35.12 |
| `hudbitmaps` | Bitmaps of their own files (HUD, icons) in the bitmap store; TelCom background only while it is open | 6.09 | 25.05 | 24.01 | 25.75 | 31.88 | 33.43 | 32.08 | 33.71 |
| `vertalpha` | Rooms: no vertex alpha, which nothing draws; lightmap info: normal in 48 bits | 6.09 | 24.77 | 23.73 | 25.47 | 31.27 | 32.75 | 31.39 | 33.02 |
| `lmtable` | Lightmap table: resetting the renderer no longer touches all entries; scout: tables of the OpenGL driver not counted | 6.09 | 22.46 | 21.42 | 23.15 | 28.96 | 30.44 | 29.08 | 30.71 |
| `keyframes` | Model keyframes: matrices in 9 x 16 bits, axes of the first two only | 6.09 | 22.36 | 21.25 | 22.99 | 28.20 | 29.55 | 28.21 | 29.84 |
| `modelstore` | Polygon models: dropped by least recent use above 1 MB, read again on the next use | 6.10 | 22.37 | 21.26 | 23.01 | 26.81 | 27.75 | 26.86 | 28.03 |
| `hogindex` | Hog index: 12 bytes and the name for each file; read buffer of a music stream 4 kB | 6.10 | 22.02 | 21.03 | 22.71 | 26.45 | 27.38 | 26.57 | 27.73 |
| `handles` | Handle tables: as many entries as the campaign uses; 1000 objects, 1500 visual effects | 5.34 | 20.87 | 19.89 | 21.57 | 25.31 | 26.24 | 25.42 | 26.55 |
| `uvls` | Rooms: texture coordinates right after the vertex list of a face, no pointer to them | 5.34 | 20.80 | 19.81 | 21.49 | 25.14 | 26.06 | 25.25 | 26.37 |
| `limits` | Stores: 1.5 MB of textures, 0.6 MB of lightmaps, 0.6 MB of samples | 5.34 | 18.95 | 18.16 | 19.19 | 22.86 | 24.00 | 23.37 | 23.97 |
| `soundobjs` | Sound objects: memory for the most that were in use at once, up to the 3000 of the original | 5.28 | 18.97 | 18.12 | 19.20 | 22.98 | 24.17 | 23.54 | 24.15 |
| `modeluv` | Models: a face with texture coordinates beyond 32 moves by whole textures | 5.28 | 18.97 | 18.12 | 19.21 | 22.98 | 24.17 | 23.54 | 24.15 |
| `typefile` | Object types: put away in a work file, not in packed heap blocks | 5.30 | 17.66 | 16.80 | 17.88 | 21.69 | 22.92 | 22.25 | 22.91 |
| `music` | Music streams: samples multiplied, no table of 256 kB for each stream | 5.30 | 17.13 | 16.80 | 17.62 | 21.17 | 22.39 | 21.99 | 22.65 |

Which step of the task each row belongs to:
1. Static tables, textures, sound: `texpage`, `sound`, `tables`, `statics`, `halftex`, `lightmaps`, `tracklocks`, `procs`,
   `hudbitmaps`, `lmtable`, `hogindex`, `handles`, `limits`, `soundobjs`, `music`.
2. Collision lists: `aabb` (one room at a time, one exact block a room) and `bsp`.
3. Room geometry: `rooms`, `facebox`, `vertalpha`, `uvls`.
4. Terrain: `terrain`, `terrain2`. The 256x256 cells stay, at 14 bytes a cell; normals are computed, rotated points
   exist only for the cells in view.
5. Object types: `objtypes`, `objpack`, `typefile`: the AI, weapon and animation data of a type is in a work file until a
   level uses the type. Models: `models`, `keyframes`, `modelstore`, `modeluv`.

Steps 1 to 5 were enough, so step 6 (rooms streamed from the card) is not needed.

## All levels with every cut

Load, tour (every 16th view, shots at every 5th), save, load the save, 30 frames (`tools/all.sh`, `results/campaign.tsv`).
Highest heap + static data, MB:

| Level | Play | Load | Save | After load | Highest | Model reads a frame | Texture reads a frame |
|---|---|---|---|---|---|---|---|
| 1 | 16.92 | 16.80 | 16.71 | 17.63 | **17.63** | 0.00 in 0% of frames | 0.29 (1.9 kB, worst 317 kB) |
| 2 | 18.95 | 18.42 | 19.03 | 19.62 | **19.62** | 0.78 in 3% of frames | 0.44 (2.9 kB, worst 295 kB) |
| 3 | 19.69 | 19.31 | 19.55 | 20.45 | **20.45** | 0.78 in 4% of frames | 0.40 (3.1 kB, worst 278 kB) |
| 4 | 20.68 | 20.41 | 20.75 | 21.62 | **21.62** | 1.34 in 6% of frames | 0.57 (4.0 kB, worst 180 kB) |
| 5 | 16.65 | 16.72 | 16.49 | 17.07 | **17.07** | 0.09 in 1% of frames | 0.32 (2.0 kB, worst 249 kB) |
| 6 | 16.54 | 16.64 | 16.40 | 17.20 | **17.20** | 0.73 in 5% of frames | 0.31 (1.8 kB, worst 205 kB) |
| 7 | 17.44 | 17.28 | 17.56 | 18.15 | **18.15** | 0.76 in 5% of frames | 0.36 (2.3 kB, worst 339 kB) |
| 8 | 21.85 | 21.98 | 21.98 | 22.68 | **22.68** | 1.63 in 14% of frames | 0.66 (3.8 kB, worst 199 kB) |
| 9 | 17.92 | 17.50 | 17.93 | 18.50 | **18.50** | 0.71 in 2% of frames | 0.38 (1.9 kB, worst 287 kB) |
| 10 | 17.45 | 17.35 | 17.74 | 18.06 | **18.06** | 1.44 in 9% of frames | 0.55 (3.2 kB, worst 331 kB) |
| 11 | 18.49 | 18.34 | 18.56 | 19.21 | **19.21** | 0.48 in 2% of frames | 0.26 (1.4 kB, worst 316 kB) |
| 12 | 19.59 | 19.09 | 19.54 | 20.10 | **20.10** | 1.27 in 8% of frames | 0.46 (2.2 kB, worst 240 kB) |
| 13 | 21.49 | 21.48 | 22.05 | 22.34 | **22.34** | 1.41 in 10% of frames | 0.31 (1.8 kB, worst 549 kB) |
| 14 | 17.63 | 16.72 | 17.22 | 17.75 | **17.75** | 0.63 in 4% of frames | 0.35 (2.0 kB, worst 604 kB) |
| 15 | 22.00 | 21.05 | 21.90 | 22.49 | **22.49** | 1.68 in 16% of frames | 0.81 (4.6 kB, worst 231 kB) |
| 16 | 13.73 | 14.06 | 14.14 | 14.69 | **14.69** | 0.88 in 6% of frames | 0.54 (2.9 kB, worst 153 kB) |
| 17 | 16.56 | 15.73 | 16.51 | 17.09 | **17.09** | 0.00 in 0% of frames | 0.33 (1.7 kB, worst 180 kB) |

**All 17 levels (15 of 15 in the campaign, and the two extra ones) fit in 23.5 MB.** The numbers 16 and 17 are the two extra levels of the mission file, taken to be the secret ones.

Changes between large levels: 13 to 8 to 15 and 4 to 13 to 4, each with a save and a load in the middle, reach **22.90 MB**. That is the
highest figure of the round: level 8 after a load, when level 13 was played before it. It leaves 0.6 MB of the budget and the 2 MB spare.

## What differs in the game

Compared frame by frame (hash of all objects, the clock and the random numbers; hash of all polygons; pictures):

- State equal in every frame for the cuts up to `halftex`, and again for all cuts after `keyframes` on all 17 levels
  (against the state at `keyframes`, `tools/all.sh`).
- `facebox`: state differs in 246 of 2,176 frames, all in level 4, from frame 1,930; no polygon and no picture differs there.
  In level 8 three of 70 pictures differ in 0.003% of the pixels. Boxes are rounded outwards by up to 1/8 unit, so a light or a
  collision test can take one face more.
- `keyframes` (angles of the model parts in 16 bits): state differs from frame 397 in level 1 and from frame 57 in level 8: after
  that the robots' game runs another way. The likely cause is a gun or part position that is rounded (not traced). 1.9% and 0.8% of the pixels differ, 0.3% and 0.5% by more than 16.
  So for this one cut the comparison shows no crash and like pictures, not an equal game.
- `rooms` (texture coordinates in 16 bits): 0.75% (level 1) and 0.94% (level 8) of the pixels differ, 0.1% by more than 16.
- `halftex` (textures at half size in memory): 40 to 45% of the pixels differ, 2 to 5% by more than 16. This is the one a player can
  see. `-fulltex` keeps full size at 4 times the bytes.
- Limits that a fight could meet, not met in the tours: 1,000 objects (highest seen 841), 1,500 visual effects (highest seen 873),
  3,400 bitmaps (3,086), 1,000 models (987), 2,600 textures (2,556).
- Saves of the changed engine are not saves of the original.

Errors found and fixed on the way, for the reader who continues: the Thief robot's script reads fields that nobody set (an error of
the original; the heap now starts as zeros); 512 sound objects refused 1,775 sounds; script modules refused to load after the size
of an object changed (`CHECKSUM` in `CMakeLists.txt`); a model that was dropped and read again changed the size of its objects.

## The price: reads from the card

The stores hold 1.5 MB of textures, 0.6 MB of lightmaps, 0.6 MB of samples and 1 MB of models. In the tour, which jumps
between views and so is worse than flying:

the two last columns of the table above. The worst single frame reads 150 to 600 kB of textures. A model that comes back is also read whole.

On the badge each read is a wait in the frame, unless a second task reads ahead. Not measured there. In level 1 no
model comes back during play; levels 8 and 15 read 1.6 a frame, in 15% of the frames, so there the model store wants more of the spare memory.

## Speed

How the two rates were made (checked in both projects):

- **4.0 ms for a million PC instructions** is PicoDrive: an emulator core in integer C, its hot data in internal RAM, 1.04 M
  instructions and 4.0 ms (tanmatsu-picodrive NOTES.md).
- **12.2 ms** is Grim Fandango's casino, build 1: 21.07 M instructions, 256 ms a turn, one core, debug build; 21% of it was `sqrt` in
  double, 12% heap locks, 11% waiting. After those were fixed the docks ran 27.4 M instructions in 151 ms (5.5 ms a million)
  standing and 185 ms (6.8) turning, from the turns a second in its NOTES.md; the division is mine.

Instructions a frame of the game, measured with the processor's counter around the game frame, 32-bit build, the scout's own counting
off, level started, 200 frames still, tour with every 8th view (`D3SCOUT_LIGHT=1 tools/run32.sh`, `G` lines):

| Level | Before the cuts: median / mean / 90% | After the cuts: median / mean / 90% | Heap blocks asked for a frame, median |
|---|---|---|---|
| 1 | 4.96 / 6.13 / 10.1 M | 5.22 / 7.32 / 11.4 M | 553 |
| 8 | 16.4 / 15.3 / 22.2 M | 19.0 / 18.4 / 30.5 M | 1,139 |

- The first scout's 3.43 M was level 1 only. **Level 8 costs 3.6 times as much as level 1**, before and after the cuts. The profile is flat
  (collision, model positions, vectors, strings), so no single fix takes it away.
- The cuts cost 5% (level 1) and 16% (level 8) of the median, 20% of the mean, because pages come back.
- The figures hold the GL front end and its strings, about a third in level 1 (first scout), which a software renderer does not do.

Estimate for this CPU side on one core of the badge, before any pixel:

| Level | 4.0 ms/M (PicoDrive) | 5.5 to 6.8 (Grim after its fixes) | 12.2 (Grim, first build) |
|---|---|---|---|
| 1, 5.2 M | 21 ms | 29 to 35 ms | 64 ms |
| 8, 19.0 M | 76 ms | 105 to 129 ms | 232 ms |

4.0 is not a rate for this code: it is a small loop from internal RAM. The middle column is the one to plan with. With the pixels on the
second core, that gives at most about 28 to 34 frames a second in level 1 for the game side, so the first scout's 12 to 20 for the whole can
still hold there, and **8 to 9 frames a second in level 8, 4 to 5 at the first build's rate**. The first scout's "not a problem" is wrong for the
large levels.

## Rooms from the card: not needed, what it would take

Read in the code, not built. All faces of all rooms are used through `Rooms[i].faces` in about 30 files (render, BOA, bsp, room,
findintersection, LoadLevel, lighting, collide, scripts). Physics needs the rooms that a ray crosses (61 calls of
`fvi_FindIntersection`), so a robot far away brings its room in. AI paths need only portals and path points, visibility only the
BOA tables: those would stay. Saves write changed textures of faces (`gamesave.cpp`, `loadstate.cpp`), which would need a list of
changes for each room. The gain is at most 3 to 3.5 MB of the 4 MB of rooms in the largest levels, for two to four weeks of work
(estimate). It is the reserve if the badge shows less free memory than 27 MB.

## Measured, estimated, not tested

- Measured on the PC: every heap figure, the comparisons, the reads, the instruction counts.
- Estimated: the budget lines marked so, all times on the badge.
- Not tested: anything on a badge; play by a person; fights longer than the tour's shots; the opening films, the briefing (TelCom)
  and the menus after the cuts; sound by ear; multiplayer (its buffers were cut to one player); the Mercenary levels; largest free
  block and fragmentation on the badge; a lock between the mixer and the sound store, which a port with a mixer task needs.

## Verdict on a port

Memory: go, for the whole campaign, with 0.6 MB left above the 2 MB spare in the worst case seen. Speed: open. Level 1 should play, the large
levels are slow by the estimate above, and that is now the point that decides. The next step is small and answers it: the engine with the null
renderer on the badge, levels 1 and 8, milliseconds for a game frame and free PSRAM. Write the software renderer only if level 8 is under
about 80 ms there or the profile on the badge shows a way to it.

## New files

- `patches/`: the branch `memory-cuts` of `upstream/`, on `f139fdd`. `results/*.tsv`: the tables.
- `tools/build32.sh`, `run32.sh`, `check.sh`, `all.sh`: build, one run, one cut measured, all levels. `cmprun.py`, `cmplog.sh`: two runs
  compared by game and by log. `pagein.sh`, `levels.py`, `heapsplit.py`: reads, rooms, heap. `try.sh`, `cut.sh`,
  `syntax.sh`: helpers of this round.
- `gamedata/d3-linux.hog` links to the scripts of the 32-bit build.

---

(The first scout, 2026-12-25. Its verdict on memory is out of date.)

# Scout: Descent 3 on the Tanmatsu

**Verdict of 2026-12-25 (out of date, see above): no-go as a port now. Memory decides it, and only memory.**
The engine holds 64 MB with the first level loaded and 77 to 93 MB with levels 2, 3, 4, 8 and 15 (measured, anonymous
RSS on the PC); the badge has about 25 MB. With its smallest level (the training mission) and every low-memory
switch it still holds 34 MB (measured).
Everything else measured is in favour: one frame costs 3.4 million host instructions on the CPU side, a frame
has about 1,000 triangles (90% of the views under 2,200), and the whole executable links to 2.55 MB of RV32 code.
So a go is possible later, as a memory project inside the engine and not as platform glue: see "What a go
would need".

Scouted 2026-12-25 on a PC only. Nothing ran on a badge. Upstream `DescentDevelopers/Descent3` at `f139fdd`
(2026-12-21, on the way to 1.6.0), cloned shallow into `upstream/`. Game data: the owner's Steam install, linked
into `gamedata/` (never committed, nothing from the install was run). Judged by
`tanmatsu-skills/skills/port-game/references/choosing.md`.

Words used below: **ran** = I ran it and give the output; **read** = I read it in the code or the files;
**estimate** = my figure from those, not measured. Every figure for the P4 is an estimate.

## Measured numbers

Host: AMD Ryzen AI 7 PRO 350, GCC 16.2.1, upstream's `RelWithDebInfo` (`-O2 -g`), one core (`taskset -c 5`).
The game ran with a null GL (see section 1), SDL's dummy video and audio drivers, the mock clock (16 ms a
frame), sound on, the game's default detail (its "medium": fog, coronas, halos and scorch marks on; specular,
mirrors, procedural textures and dynamic lighting off), at 1280x720.

Views: the scout's tour puts the player at every portal of every room, looking in, and in every room looking at
each portal (1,700 to 2,700 views a level), two frames each; the second frame is counted. "Views at rooms"
below are those. The tour also puts the player over the terrain on a grid; most of those points are outside
the part of the terrain that the level uses, so they are left out of the table.

| Level (file size) | Peak RSS | Anonymous RSS | Triangles a frame: median / 90% / 99% / max | Overdraw: median / 90% / max | Textures bound a frame: median / max (bytes at 16 bit) | Lightmap pages a frame: median / max | Host CPU ms a frame: median / 99% |
|---|---|---|---|---|---|---|---|
| Training (1.1 MB), no tour | 62.7 MB | 45.5 MB | 632 / 704 / 704 / 704 | 1.9 | not counted | not counted | 0.55 / 1.24 |
| 1 (5.0 MB) | 81.4 MB | 64.2 MB | 937 / 2,156 / 4,288 / 5,752 | 1.96 / 3.31 / 6.0 | 42 / 115 (0.69 / 1.9 MB) | 3 / 17 | 1.11 / 2.54 |
| 2 (7.7 MB) | 94.6 MB | 77.2 MB | 905 / 1,587 / 2,628 / 3,738 | 1.96 / 2.93 / 8.3 | 47 / 103 (0.78 / 1.8 MB) | 3 / 15 | 1.26 / 2.13 |
| 3 (9.3 MB) | 99.1 MB | 81.9 MB | 923 / 1,530 / 1,992 / 2,547 | 2.28 / 3.43 / 5.8 | 41 / 85 (0.64 / 1.6 MB) | 3 / 18 | 1.54 / 2.54 |
| 4 (11.1 MB) | 107.7 MB | 90.3 MB | 1,180 / 2,152 / 3,152 / 4,234 | 1.82 / 2.96 / 5.1 | 44 / 137 (0.77 / 2.6 MB) | 7 / 27 | 1.19 / 2.24 |
| 8 (12.2 MB) | 110.1 MB | 92.9 MB | 1,028 / 1,589 / 2,569 / 3,405 | 1.97 / 3.01 / 8.0 | 44 / 109 (0.71 / 1.7 MB) | 3 / 13 | 2.03 / 2.87 |
| 15 (11.5 MB) | 110.0 MB | 92.7 MB | 863 / 1,572 / 2,516 / 3,152 | 1.77 / 2.77 / 6.6 | 43 / 123 (0.69 / 1.9 MB) | 4 / 21 | 1.82 / 2.86 |

- Triangles are every triangle sent to GL in the frame: world, objects, effects, cockpit and HUD (the HUD and
  text are 118 to 226 of them). Polygons arrive as fans; a polygon of n points counts n - 2.
- Of the triangles in level 1 (median frame): 334 have a lightmap (a second texture), 505 are blended (alpha,
  additive or multiply), 118 are 2D.
- Overdraw is the area of all 3D polygons on screen divided by the view area, before any depth test. The scout
  clips each polygon to the view volume itself, because the engine sends them unclipped. In level 1 the median
  1.96 is 1.40 opaque with a lightmap and 0.52 blended.
- Texture sizes over the whole tour of level 1: 265 different textures were bound: 118 of 128x128, 102 of 64x64,
  45 of 32x32, one 256x256; 2.45 million texels, 4.9 MB at 16 bit without mips. Level 4: 463 textures, 8.1 MB.
  Lightmaps are packed in 128x128 pages: 53 pages in level 1 (1.7 MB), 176 in level 4 (5.8 MB).
- **Instructions a frame, CPU side: 3.43 million** (callgrind, level 1, 428 frames of the tour with every 8th
  view, the scout's own counters taken off; the GL driver is absent, so this is the game, its renderer front
  end and the sound mixer). At low detail: 3.25 million. By folder: C library `memcpy`/`memset` and C++ strings
  1.09 M, `renderer/` 0.63 M, `Descent3/` 0.54 M, physics 0.27 M, the ACM music decoder 0.24 M, models 0.16 M,
  sound 0.10 M.
- Level 1 loads in 1.7 s on the host from a cold start to the first frame.
- Cross-check with a real GL: the same build on an Xvfb display with Mesa llvmpipe (4.6 core) ran level 1 and drew it
  (`run/lp1/shot.png`, not committed: the cockpit and the first room). Its counts were within 15% of the null
  GL's at the same game frames; the window sizes differed (1024x768 against 1280x720).
- Low-memory switches, level 1, anonymous RSS: default 61.9 MB, `-lowmem` 53.0 MB, `-superlowmem` 52.4 MB,
  `-superlowmem -nosound -nomusic` 46.6 MB. Training mission with the last set: 34.0 MB.
- Code size for RV32 (`riscv32-esp-elf-g++` 15.2.0, `-Os`, rv32imafc/ilp32f): trial link of the executable
  without script, multiplayer and connection modules: **text 2,553,003, data 28,204, bss 11,968,268**. The 58
  script objects are 1,698,576 bytes of text more before any link.

## 1. Build and run without a GPU

**It builds on the host and runs headless with a small patch.** (ran)

- Build: `cmake -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_LOGGER=ON -DENABLE_MOCK_CLOCK=ON`, 459 steps,
  9 min 12 s on one core, GCC 16.2.1, warnings only. C++17. Needs SDL3 (3.2.6 or later), zlib, glm, plog and
  cpp-httplib; the last three are header-only and were not installed here, so they are in `build-deps/`
  (glm 1.0.1, plog 1.1.10, httplib 0.23.1). The build also makes `d3-linux.hog` with the 55 script modules.
- There is no null renderer and no software renderer in the tree. `renderer/` is OpenGL 3.2 core only, with one
  shader pair. `legacy/renderer/renderer.cpp` still has `#ifdef USE_SOFTWARE` branches, but the texture mapper
  they call is not in the release.
- The scout's patch (`tools/scout/upstream.patch`, 223 lines, plus three new files) adds a null GL: with
  `D3SCOUT_NULLGL=1` the 71 GL entry points that `renderer/dyna_gl.h` loads by name are stubs, no GL library is
  loaded and no context is made. The game then runs with `SDL_VIDEODRIVER=dummy`. That is all a headless run
  needs, because every GL call goes through that one table.
- Starting a level from the command line exists upstream: `-mission d3 -loadlevel N -pilot NAME -nointro`. The
  patch skips the briefing. `ENABLE_MOCK_CLOCK` gives a fixed 16 ms step, so two runs give the same frames.
- The game writes its temporary files (the unpacked script modules) to `/tmp/Descent3/cache` unless it gets
  `-tempdir`; `tools/run.sh` passes one inside `run/`.

## 2. Memory

Measured peaks are in the table. The split, from heaptrack on level 1 (ran; peak heap 79.3 MB, of which 17.3 MB
are the GL back end's upload buffers that are never touched and never needed by a software renderer):

| What | Level 1, default | Level 1, `-superlowmem -nosound` | Where |
|---|---|---|---|
| Texture bitmaps, 16 bit with 5 mip levels | 18.2 MB | 8.3 MB | `bm_AllocateMemoryForIndex`, `bm_page_in_file`; 1,198 bitmaps allocated for the level, 265 bound in the tour |
| Room geometry, one pool | 9.3 MB | 9.3 MB | `RoomMemInit` (`Descent3/room.cpp:482`): faces, vertices, UVs, portals; sized with 32 bytes of padding for each element on x86-64 |
| Collision lists of the rooms | 8.3 MB | 8.3 MB | `ComputeAABB` (`Descent3/BOA.cpp:2120`), 20,900 allocations |
| Terrain, fixed 256x256 cells | 6.2 MB | 6.2 MB | `InitTerrain`; allocated for every level |
| Object type data | 4.8 MB | 4.8 MB | `AllocObjectID` |
| Sounds, loaded whole | 4.7 MB | 0 | `SoundLoadWaveFile`, 166 files |
| Lightmap table and lightmaps | 2.6 + 1.8 MB | same | `InitLightmapInfo` (a table for the maximum count), `lm_AllocLightmap` |
| Models | about 2 MB | same | `ReadNewModelFile` |
| Dynamic lighting, effects, fonts, the rest | about 4 MB | about 3.5 MB | |
| Static tables (`.bss`), 64 bit | 13.6 MB, partly touched | same | `Objects` 1.5 MB, `GameLightmaps` 2.1 MB, `Terrain_seg` 1.3 MB, `mirror_save_points` 0.7 MB, `Terrain_list` 0.65 MB, ... |

- A 32-bit build changes little (ran, `sizeof` with both compilers): `vector` 12 and 12 bytes, `roomUVL` 20 and
  20, `face` 72 and 56, `room` 272 and 204, `object` 1,000 and 808, `object_info` 488 and 464. The room pool's
  padding goes from 32 to 16 bytes an element. The `.bss` of the RV32 link is 12.0 MB against 13.6 MB.
- Larger levels add 13 to 29 MB over level 1. Level 1 is among the smallest of the campaign: its file is
  5.0 MB, the others are 4.4 to 12.2 MB.
- The original asked for 32 MB of RAM and a 3D card with 4 MB of texture memory (read, `readme.txt` of the
  install, line 422). Both are "hard signs" in `choosing.md`.

**Estimate for the badge, level 1, after the work a port would do first** (half-size textures, only the
textures in use, sound streamed, tables cut to the level's counts, exact pool sizes): static tables 5 to 6 MB,
rooms 5, collision 5, terrain 6, object types 4.5, lightmaps 2, textures 3.5, models 2, sound 2, rest 2:
**about 37 MB, against 25 MB**. Level 4 or 8 would need about 20 MB more. So the smallest campaign level does
not fit after the easy cuts, and the larger ones are a factor of two over.

### Level scripts as shared libraries

(read) Each level has a script module (`level1.so`), and the game adds `generic`, `aigame` and `clutter`
(ran, the log of level 1). Upstream compiles them from `scripts/*.cpp` (55 modules, 348,000 lines with the
shared `DallasFuncs.cpp`) and packs them in `d3-<platform>.hog`. At run time the game copies a module out of
the hog to the temporary directory and calls `dlopen()` (`module/module.cpp:184`, `Descent3/OsirisLoadandBind.cpp:995`,
`:1177`). It then reads nine symbols by name (`InitializeDLL`, `CreateInstance`, `CallInstanceEvent`, ...) and
passes the module a table of engine function pointers. The `.dll` files in the owner's hogs are the 1999
Windows builds and are not used.

Without dynamic loading there are two ways, both seen on the badge before:
- Link the modules into the app. Every module exports the same nine names, so each needs a prefix
  (`-DInitializeDLL=level1_InitializeDLL` or `objcopy --prefix-symbols`) and a table by module name in place of
  `mod_LoadModule()` and `mod_GetSymbol()`. The 17 campaign level modules, the four AI modules, `generic`,
  `clutter` and the shared code are about 0.98 MB of RV32 text before the link (ran, sum of the objects).
- Load one module at a time from the card as an overlay, as tanmatsu-halflife does for the game library. The
  largest campaign module is 78 KB (`Level12`), `AIGame` is 97 KB. The engine side already speaks through a
  function table, which is what an overlay needs.

## 3. One frame

Numbers are in the table. What they mean:

- **Geometry is light.** A median frame is about 600 polygons and 950 triangles, 90% of the views are under
  2,200 triangles, and the heaviest view found in six levels is 5,752. Descent 3 draws rooms through portals
  and sends each polygon with one draw call (`renderer/HardwareOpenGL.cpp`, `gpu_RenderPolygon`).
- **Two texture layers.** World faces are a base texture times a lightmap; the shader does that multiply, a
  distance fog and a gamma curve, and nothing else (`renderer/shaders/fragment.glsl`, 60 lines).
- **Overdraw about 2, at times 3 to 8.** The high values are blended effects close to the eye.
- **Textures in a frame fit easily:** 0.6 to 0.8 MB at full size for the median frame, 1.6 to 2.6 MB at most,
  lightmap pages 0.1 to 0.9 MB. A cache of the textures in view, at half size, would be under 1 MB.
- **CPU side 3.4 million instructions a frame.** Estimate for the P4 at 200 to 360 million instructions a
  second (`choosing.md`: 0.55 to 1.0 instructions a cycle from PSRAM): 10 to 17 ms a frame for the average
  view, 20 to 35 ms for the heaviest 1%. A third of it is `memcpy`, `memset` and `std::string` work in the GL
  front end (uniform names looked up by string for every draw) that a software back end would not do.
- `double` is rare: 24 uses in `Descent3/*.cpp`, 40 in `physics/`, 5 in `renderer/` (ran grep). The maths is
  `float`.
- Threads: none in the game loop. The engine is single-threaded; SDL's audio callback is the other thread.

## 4. Code size

(ran) Every source file of the host build was compiled with the badge's compiler by `tools/rv32.py`, with the
host's SDL3 and zlib headers and stub network headers (`tools/rvstub/`).

- **340 of 355 files compile unchanged with `int32_t` as `long`.** The 15 that fail: 10 mix `int*` and
  `int32_t*` or call `std::max(int, int32_t)` (`AIGoal.cpp:819`, `AImain.cpp:3525`, `loadstate.cpp:1119`,
  `multisafe.cpp:1162`, `multisafe_server.cpp:434`, `ObjInit.cpp:655`, `OsirisLoadandBind.cpp:3774`,
  `procedurals.cpp:1053`, `d3movie.cpp:92`, `streamaudio.cpp:453`); 3 include cpp-httplib, which needs
  `sys/mman.h` (mission download and the online tracker: not for the badge); `lnxapp.cpp` wants `termios`;
  `lnxfile.cpp` wants `utime()`. This is far less than Flametal's 66 files.
- For the size, the 10 were compiled with `int32_t` forced to `int` (a measure, not a port). Trial link with
  `--gc-sections`, entry `main`, unresolved symbols ignored, libstdc++ and libc linked: text 2,553,003.
- By folder, objects before the link: `Descent3/` 2.21 MB, `netgames/` 0.44 MB, `netcon/` 0.27 MB, `manage/`
  0.18 MB, `physics/` 0.10 MB, `ddio/` 0.10 MB, `renderer/` 0.08 MB, `ui/` 0.07 MB.
- Estimate for the app: 2.55 MB, less the GL back end and the network code, plus a software renderer, an SDL3
  layer and ESP-IDF (0.7 to 1.0 MB in sibling ports), plus 1.0 MB if the campaign scripts are linked in:
  **3.3 to 4.5 MB, under the 6 MB limit**.
- Static data: `.data` 28 KB (no problem for internal RAM), `.bss` 12.0 MB (must go to PSRAM and is half of
  the memory there; see section 2).

## 5. What a software renderer would need

The boundary is good: 69 `rend_*` functions in `lib/renderer.h`, and behind them the engine hands over one
polygon at a time with a texture handle, an optional lightmap handle and a small state (read). The GL back end
that would be replaced is 4,373 lines in `renderer/` plus 100 lines of shader; of those, `HardwareOpenGL.cpp`
(1,833), `ShaderProgram.h` (260) and `dyna_gl.h` (207) are GL-specific and the rest (points, clipper,
instances, 2D helpers, 2,073 lines) can stay.

Needed:
1. Transform and projection on the CPU. The GL path sends world coordinates and lets the GPU transform; the
   old CPU clipper is still in the tree (`renderer/HardwareClipper.cpp`, 385 lines) but its call is commented
   out in `HardwareDraw.cpp:150-225`.
2. A perspective-correct textured triangle fan rasteriser with a 16-bit depth buffer, Gouraud colour, and
   wrap and clamp. Textures are 16 bit (1555 and 4444), square, 32 to 256.
3. The lightmap as a second layer: texture times lightmap, both perspective-correct, in one pass (334 of 937
   triangles in a median frame, but 70% of the pixels).
4. Blending: opaque, alpha from the vertex, the texture or a constant, additive ("saturate"), multiply
   (`rend_SetAlphaType`, `HardwareOpenGL.cpp:1624`), and a depth write mask and depth bias.
5. 2D: scaled bitmaps, font glyphs, lines, filled rectangles, and `rend_GetPixel` for the object picker.
6. A texture store keyed by the engine's bitmap handle, refreshed when the engine sets `BF_CHANGED`.

Can be off (read, `Descent3/config.cpp:473-516`, the "low" preset already does it): distance fog, coronas,
powerup halos, scorch marks, mirrors, procedural textures (water and fire made on the CPU,
`Descent3/procedurals.cpp`), dynamic lighting. Specular is off in every preset below "very high". Bump mapping
is already off: `rend_SupportsBumpmapping()` returns 0. Mip mapping and filtering can be off. Low detail
changed the CPU cost by 5% only, so the choice is about pixels, not about instructions.

Size (estimate): 2,000 to 2,500 new lines. For scale, the software GL of tanmatsu-quake3 is 2,424 lines and
does more (a general GL 1.1 with recorded frames), and it replaces a back end here of about 2,400 GL-specific
lines. Its band rasteriser on both cores is the pattern to copy.

Speed (estimate, nothing measured): at 400x240 a median frame is 96,000 pixels times 2.0 = 190,000 pixel
writes, 70% of them with two texture reads, and 950 triangles of setup; 90% of the views are under 320,000
writes. tanmatsu-quake3 runs 16 to 17 frames a second at 400x240 with frames of comparable overdraw and more
triangles (its notes give 8.3 fps for a view of 4,000 triangles). So 12 to 20 frames a second at 400x240 is
the expectation, if the memory problem did not exist.

## 6. Other points

- **Game files** (ran, `tools/hoglist.py`): `d3.hog` 193.8 MB in 3,998 members (2,437 textures 78.8 MB, 587
  sounds 68.4 MB, 850 models 11.7 MB, 15 multiplayer levels, the tables in `Table.gam` 6.0 MB); `extra.hog`
  212.4 MB (Mercenary); `missions/d3.mn3` 77.9 MB (levels 1 to 4, 33.1 MB, and 42.2 MB of streamed music),
  `d3_2.mn3` (levels 5 to 15 and two secret levels, 93.9 MB of levels). Member names fit in 36 bytes. All of
  it goes on a card as it is. The hog format is flat and is read by offset, which suits the SD card.
- **The Steam Linux install** has `d3-linux.hog` with 48 `.so` modules of the 2014 build; the open-source
  engine needs its own, built with it (`USAGE.md`, step 10).
- **Licence** (read, `LICENSE`, `README.md`, `THIRD_PARTY.md`): GPL-3.0. Bundled: libacm (ISC), libmve from
  D2X (GPL-3), stb (MIT). GPL-3.0 does not go with
  GPL-2.0-only code from sibling ports; the port kit's MIT files fit. No game data may be in the app.
- **State** (read, `CHANGELOG.md`, `git log`): 1.5.0 was released in August 2024; `main` is 1.6.0 in progress,
  last commit 2026-12-21. Upstream supports 64-bit Linux, Windows and macOS on SDL3 and says "32-bit support
  has been dropped"; the code still compiled for RV32 here, but nobody runs it on 32 bits, and saved games and
  network packets were made 64-bit clean, not 32-bit clean.
- **Display**: the interface is made for 640x480 and up. Not checked at 400x240.
- **Descent 1 on the badge** (tanmatsu-descent, `README.md`; there is no `NOTES.md` in that folder):
  `choosing.md` records 15 frames a second at 800x480 for it, with an 8-bit software renderer from the
  original. Descent 3's frame is lighter than I expected next to it, but every pixel has two 16-bit texture
  reads in place of one 8-bit read.

## Other code bases (step 1 of the check)

- The 1999 retail source as released in April 2024 is this repository; there is no second engine.
- Piccu Engine (InsanityBringer) is, from memory, a fork of the same release with a GL renderer. Not looked at here.
- No software renderer exists in any of them. The 1999 game needed a 3D card.

## Not verified

- Nothing ran on a badge. Every P4 time and every "fits" is an estimate from host instruction counts, RV32
  object sizes and sibling ports.
- A software rasteriser's speed on these frames. Triangle counts and areas are measured; no pixel was drawn by
  the scout's own code.
- The 32-bit heap. The RV32 figures for memory are the 64-bit heap corrected by struct sizes; the engine was
  not run as a 32-bit program.
- Play. The tour moves a player that does not fight: robots near the view points run their AI, but there is
  no weapon fire, no explosions and few moving objects. Fights cost more triangles, more blended pixels and
  more physics. The opening cinematic of each level is in the logs but not in the table.
- Outdoor views. The grid of terrain view points mostly missed the used part of the terrain (580 triangles a
  frame, the sky and empty ground). Views from the portals of outside rooms are in the table; open terrain as
  the player meets it in levels 2 and 4 is not measured well.
- Levels 5 to 7, 9 to 14, the secret levels and the Mercenary levels were not run.
- Whether the picture of the null-GL run equals the llvmpipe run frame for frame. The two were compared by
  counts only, at different window sizes.
- The `-lowmem` switches were measured for memory only, not looked at.
- Saved games, the briefing screens (TelCom), movies (`.ogv` in the Steam install, which upstream does not
  play) and multiplayer were not touched.
- The original software renderer's fate: the claim that it is not in the release rests on a grep of `legacy/`.

## The numbers that decide

1. **Anonymous RSS with a level loaded: 64 MB (level 1) to 93 MB (levels 8 and 15); 34 MB at the very least**
   (training mission, all switches). The badge has about 25 MB. Redo with
   `/usr/bin/time -v tools/run.sh NAME 450 1` and `heaptrack` through `WRAP`.
2. **CPU side of a frame: 3.4 million instructions**; estimate 10 to 17 ms on the P4. Not a problem.
3. **Triangles a frame: 950 median, 2,200 at 90%, 5,750 at most; overdraw 2.** Not a problem for a software
   renderer of the tanmatsu-quake3 kind at 400x240.
4. **Code: 2.55 MB of RV32 text** for the executable, 15 of 355 files to touch. Not a problem.

## What a go would need

The renderer, the scripts and the code size are ordinary port work (sections 2, 4 and 5). The memory is not:

1. Static tables sized to the level, not to the maximum: 12 MB of `.bss` to about 5 MB.
2. Textures paged by use and kept at half size: 18 MB to 3 or 4 MB. The engine already has the hooks
   (`PageInTexture`, `-lowmem`), but it pages in everything a level names.
3. Sound streamed from the card or capped: 4.7 MB to 1 or 2 MB.
4. Room geometry and collision lists held only for the rooms near the player, read back from the level file
   by offset: this is the part that decides. Rooms and collision are 17.6 MB in level 1 and grow with the
   level; without it level 1 stays near 37 MB (estimate) and the larger levels near 55 MB.
5. The terrain (6.2 MB fixed) cut to the cells a level uses.

Items 1 to 3 and 5 are a few weeks of careful work with a measurable target. Item 4 is a streamer in an engine
that assumes every room is in memory (physics, AI path finding, the BOA visibility table, saved games), which
`choosing.md` calls "an engine change, not platform glue" and gives as the reason OpenRW was turned down.
A cheaper first test of the idea, on the PC: build with the cuts of items 1, 2, 3 and 5 and read level 1's
anonymous RSS. If it is not under 30 MB there, stop.

What can be had without any of that: nothing playable. The multiplayer levels are small (0.2 to 2.1 MB files)
but the engine's floor of 34 MB applies to them too.

## Files in this folder

- `SCOUT.md`: this report.
- `tools/scout/`: the instrumentation. `scout.cpp`, `scout.h` (null GL, counters, frame control),
  `scout_tour.cpp` (the tour), `upstream.patch` (the edits to five upstream files). To apply: copy `scout.cpp`
  to `upstream/renderer/`, `scout.h` to `upstream/lib/`, `scout_tour.cpp` to `upstream/Descent3/`, then
  `git -C upstream apply ../tools/scout/upstream.patch`.
- `tools/run.sh`: one headless run on one core. `tools/frames.py`: the table from a frame log.
  `tools/cgsum.py`: instructions a frame from a callgrind file. `tools/hoglist.py`: what is in a hog.
- `tools/rv32.py`, `tools/rvsize.sh`, `tools/rvstub/`: the RV32 trial compile and link.
- `logs/`: the output of those tools for the runs in this report.
- `upstream/`, `gamedata/`, `run/`, `build-*`: not committed. The build trees were deleted after the scout.
