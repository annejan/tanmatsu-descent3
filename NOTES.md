# Notes: Descent 3 on the Tanmatsu

State on 2026-12-26: two scouts on the PC (`SCOUT.md`), and a badge build of the engine without a picture, for
levels 1 and 8. It ran on the badge on 2026-12-27: results below.

## The engine test on the badge (branch `badge-null`)

The question: how long does a game frame take without a renderer? Stop rule: level 8 under about 80 ms a frame, or a
profile that shows a way there.

- App: `components/descent3/port/app` (loader, heartbeat, time limit, unpacker), 0.77 MB. Engine: `d3.plg`, 2.3 MB of
  code and data, 7.46 MB in PSRAM with its .bss, in an area of 7.6 MB (`D3_PLUGIN_AREA_KB`). App and plugin belong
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

Slot, with `B=/home/annejan/Projects/tanmatsu-homm2/badgelink/tools/badgelink.sh` and
`S=/home/annejan/Projects/tanmatsu-descent3/work/slot` (the tanmatsu MCP tools do the same):

1. `$B appfs upload com.annejan.descent3 "Descent 3 engine test" 1 /home/annejan/Projects/tanmatsu-descent3/build/tanmatsu/application.bin`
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
- Profile of level 8 in single precision (last minute of the tour): 13% waits in the card driver, 14% in the chip's ROM
  (most likely soft double: exp() in PhysicsApplyConstantForce() is still double, the names there are of another ROM
  revision), fvi_room() 6%. Before: sqrt 16%, ROM 20%.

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
