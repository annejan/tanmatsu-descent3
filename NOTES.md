# Notes: Descent 3 on the Tanmatsu

State on 2026-12-26: two scouts, both on the PC only. No port layer exists. `SCOUT.md` has the numbers; its section
"Second scout" replaces the first verdict on memory.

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
