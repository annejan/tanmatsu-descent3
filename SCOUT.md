# Scout: Descent 3 on the Tanmatsu

**Verdict: no-go as a port now. Memory decides it, and only memory.**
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
