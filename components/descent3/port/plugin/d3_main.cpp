// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The engine's start on the badge (Descent3/sdlmain.cpp on a PC) and the
// measurements of this build (renderer/scout.cpp on a PC): d3run.txt in the
// game's folder says what to run, frames.txt gets a line for every frame,
// the log a summary every ten seconds and one for each step of the run.
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>
#include <vector>

#include "appdatabase.h"
#include "application.h"
#include "args.h"
#include "bitmap.h"
#include "ddio.h"
#include "dedicated_server.h"
#include "descent.h"
#include "d3_draw.h"
#include "d3_mix.h"
#include "ssl_lib.h"
#include "d3_host.h"
#include "d3_parts.h"
#include "init.h"
#include "lightmap.h"
#include "linux/lnxdatabase.h"
#include "log.h"
#include "lnxapp.h"
#include "polymodel.h"
#include "program.h"
#include "scout.h"
#ifdef D3_PLAY
#include "config.h"
#include "d3music.h"
#include "game.h"
#include "gameloop.h"
#include "gamesequence.h"
#include "hlsoundlib.h"
#include "object.h"
#include "player.h"
#include "weapon.h"
#endif

// ---- the log ----
static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...) {
  char line[300];
  va_list a;
  va_start(a, fmt);
  vsnprintf(line, sizeof line, fmt, a);
  va_end(a);
  d3_host_log(line);
}

void d3_log_line(char level, const void *site, const char *text) {
  static struct {
    const void *site;
    unsigned n;
  } seen[64];
  auto &s = seen[((std::uintptr_t)site >> 2) % 64];
  if (s.site != site)
    s = {site, 0};
  s.n++;
  // From one place: the first 8 lines, then only at 100, 1000, 10000...
  if (s.n > 8 && s.n != 100 && s.n != 1000 && s.n != 10000 && s.n != 100000)
    return;
  if (level == 'I' && s.n > 3)
    return;
  if (s.n >= 100)
    say("%c (%u times) %s", level, s.n, text);
  else
    say("%c %s", level, text);
}

// ---- the parts of a frame ----
#ifdef __riscv
static inline uint32_t ticks() {
  uint32_t c;
  __asm__ volatile("csrr %0, mcycle" : "=r"(c));
  return c;
}
#else
#include <time.h>
#include <linux/perf_event.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
// User instructions of this thread so far: tools/badgerate.py divides the badge's time by them.
static long long instructions() {
  static int fd = -2;
  if (fd == -2) {
    perf_event_attr a{};
    a.size = sizeof a;
    a.type = PERF_TYPE_HARDWARE;
    a.config = PERF_COUNT_HW_INSTRUCTIONS;
    a.exclude_kernel = a.exclude_hv = 1;
    fd = (int)syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
  }
  long long n = 0;
  return fd >= 0 && read(fd, &n, sizeof n) == sizeof n ? n : 0;
}
// The parts of a frame count instructions on the PC, read in the program itself (rdpmc) because parts change often.
// "a tick" is an instruction then, and the milliseconds of the log are millions of them.
static uint32_t ticks() {
  static perf_event_mmap_page *page;
  if (!page) {
    perf_event_attr a{};
    a.size = sizeof a;
    a.type = PERF_TYPE_HARDWARE;
    a.config = PERF_COUNT_HW_INSTRUCTIONS;
    a.exclude_kernel = a.exclude_hv = 1;
    a.config1 = 3; // user access
    const int fd = (int)syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
    page = (perf_event_mmap_page *)mmap(nullptr, 4096, PROT_READ, MAP_SHARED, fd, 0);
  }
  if (page == MAP_FAILED)
    return (uint32_t)instructions();
  uint32_t seq, lo = 0;
  int64_t n;
  do {
    seq = page->lock;
    __asm__ volatile("" ::: "memory");
    n = page->offset;
    if (page->cap_user_rdpmc && page->index) {
      uint32_t hi;
      __asm__ volatile("rdpmc" : "=a"(lo), "=d"(hi) : "c"(page->index - 1));
      int64_t v = (int64_t)((uint64_t)hi << 32 | lo) << (64 - page->pmc_width) >> (64 - page->pmc_width);
      n += v;
    }
    __asm__ volatile("" ::: "memory");
  } while (page->lock != seq);
  return (uint32_t)n;
}
#endif
static float ticks_per_us = 1000;
static const char *const part_names[P_COUNT] = {"other",   "ai",    "objects", "music",  "mixer", "render",
                                                "visible", "rooms", "terrain", "models", "hud",   "card"};
uint32_t d3_ticks() { return ticks(); }
float d3_ticks_per_us() { return ticks_per_us; }
static int part_now;
static uint32_t part_since;
static uint64_t part_ticks[P_COUNT];
static struct {
  uint32_t opens, seeks, reads, bytes;
} card;

int d3_part(int part) {
  const uint32_t t = ticks();
  part_ticks[part_now] += (uint32_t)(t - part_since);
  part_since = t;
  const int old = part_now;
  part_now = part;
  return old;
}
static int io_old;
extern "C" void d3_io_begin(char mark) {
  io_old = d3_part(P_CARD);
  if (mark == 'O')
    card.opens++;
  else if (mark == 'S')
    card.seeks++;
  else
    card.reads++;
  d3_host_io(mark);
}
extern "C" void d3_io_end(uint32_t bytes) {
  card.bytes += bytes;
  d3_host_io(0);
  d3_host_progress(); // a level's load is minutes without a frame
  d3_part(io_old);
}

// D3_FILES=<path>: the files that the run took from the libraries, how many bytes of each and its length, for
// tools/cardfolder.py
void d3_file_used(const char *library, const char *name, unsigned read, unsigned length) {
  static const char *to = getenv("D3_FILES");
  static FILE *f = to ? fopen(to, "w") : nullptr;
  if (f)
    fprintf(f, "%u %u %s %s\n", read, length, library, name), fflush(f);
}

// ---- one line a frame, and the sums ----
struct Sums {
  int64_t us;
  uint32_t frames, longest;
  uint64_t parts[P_COUNT];
  D3NullStats gl;
  decltype(card) io;
  int tex, lm, models; // read in again from the card
};
static Sums total, ten_start, phase_start;
static long game_frames;
long d3_game_frame() { return game_frames; }
static FILE *frames_file;
static long frames_mark;
static std::vector<uint32_t> frame_us; // since the last phase
extern unsigned long scout_views;      // tour: view points so far
static std::vector<uint32_t> still_us; // tour: the frames that are not
static int64_t ten_at;
void (*scout_tour_hook)(long);
void (*scout_audio_hook)();
unsigned scout_heap_calls;

static Sums now_sums() {
  Sums s = total;
  memcpy(s.parts, part_ticks, sizeof s.parts);
  s.gl = d3_null;
  s.io = card;
  s.tex = Bitmap_store_pageins;
  s.lm = Lightmap_store_pageins;
  s.models = Model_store_pageins;
  return s;
}

static void report(const char *what, const Sums &a, const Sums &b) {
  const uint32_t n = std::max<uint32_t>(1, b.frames - a.frames);
  char line[300];
  int k = snprintf(line, sizeof line, "%s: %u frames, %.1f ms a frame, longest %.1f;", what, (unsigned)(b.frames - a.frames),
                   (b.us - a.us) / 1000.0 / n, b.longest / 1000.0);
  for (int i = 0; i < P_COUNT && k < (int)sizeof line; i++)
    k += snprintf(line + k, sizeof line - k, " %s %.1f", part_names[i],
                  (double)(b.parts[i] - a.parts[i]) / ticks_per_us / 1000.0 / n);
  d3_host_log(line);
  say("%s: a frame: %.0f polygons (%.0f in sight), %.0f corners, %.0f binds; from the card in all: %d textures, %d "
      "lightmaps, %d models, %u opens, %u seeks, %u reads, %u kB",
      what, (double)(b.gl.polys - a.gl.polys) / n, (double)(b.gl.drawn - a.gl.drawn) / n,
      (double)(b.gl.verts - a.gl.verts) / n, (double)(b.gl.binds - a.gl.binds) / n, b.tex - a.tex, b.lm - a.lm,
      b.models - a.models, (unsigned)(b.io.opens - a.io.opens), (unsigned)(b.io.seeks - a.io.seeks),
      (unsigned)(b.io.reads - a.io.reads), (unsigned)((b.io.bytes - a.io.bytes) / 1024));
  d3_host_memory_t m;
  d3_host_memory(&m);
  say("%s: PSRAM free %u (lowest %u), internal free %u (lowest %u), stack left %u; stores: textures "
      "%d, lightmaps %d, models %d",
      what, (unsigned)m.psram_free, (unsigned)m.psram_lowest, (unsigned)m.internal_free,
      (unsigned)m.internal_lowest, (unsigned)m.stack_left, Bitmap_store_bytes,
      Lightmap_store_bytes, Model_store_bytes);
}

static double at(std::vector<uint32_t> &v, double q) {
  if (v.empty())
    return 0;
  size_t i = std::min(v.size() - 1, (size_t)(q * v.size()));
  std::nth_element(v.begin(), v.begin() + i, v.end());
  return v[i] / 1000.0;
}

FILE *scout_log_file() { return frames_file; }
bool scout_on() { return true; }
bool scout_nullgl() { return true; }
bool scout_pic_on() { return false; }
void scout_pic_begin() {}
unsigned scout_pic_end(const char *) { return 0; }
unsigned scout_poly_hash(bool) { return 0; }
ScoutHostScope::ScoutHostScope() {}
ScoutHostScope::~ScoutHostScope() {}

void scout_phase(const char *name) {
  Sums s = now_sums();
  char what[60];
  snprintf(what, sizeof what, "phase %s", name);
  report(what, phase_start, s);
  say("%s: median %.1f ms, 90%% under %.1f; frames at a view point that is not new: %zu, median %.1f, 90%% under %.1f", what,
      at(frame_us, .5), at(frame_us, .9), still_us.size(), at(still_us, .5), at(still_us, .9));
  if (frames_file)
    fprintf(frames_file, "P %s gframe %ld\n", name, game_frames);
  frame_us.clear();
  still_us.clear();
  total.longest = 0;
  phase_start = s;
  d3_host_log_sync();
  d3_host_status(what);
  // D3_PROFILE=<phase>: the profiler runs from the end of that phase to the end of the next;
  // "start" is a phase too, it takes the load.
  static const char *prof = getenv("D3_PROFILE");
  static bool on = prof && !strcmp(prof, "start");
  if (on)
    d3_host_profile(on = false);
  else if (prof && !strcmp(prof, name))
    d3_host_profile(on = true);
  d3_part(P_OTHER);
}

void d3_files_open_at_exit(); // cfile.cpp
void scout_exit() {
  d3_mix_finish();
#ifndef __riscv
  say("sound: hash of the run %08x", (unsigned)d3_mix_hash());
#endif
  d3_files_open_at_exit();
  scout_phase("exit");
  if (frames_file)
    fclose(frames_file);
  frames_file = nullptr;
  d3_host_log_sync();
  d3_host_exit(0);
}

// ---- the stores ----
// Textures, lightmaps, models and sounds are read from the card when they are used and dropped when their store is full.
// While a level loads the stores have the sizes of the engine. At its first frame they get what the level leaves over.
extern int Bitmap_store_limit, Lightmap_store_limit, Model_store_limit, Sound_store_limit;
static bool share_due;
void d3_share_memory(bool level_loads) {
  extern int Sound_store_bytes();
  extern void Sound_store_trim();
  static const int start[4] = {Model_store_limit, Sound_store_limit, Lightmap_store_limit, Bitmap_store_limit};
  static const bool fixed = getenv("D3_KEEP_FREE") && atoi(getenv("D3_KEEP_FREE")) < 0; // the sizes given are to stay
  if (fixed)
    return;
  int size[4] = {start[0], start[1], start[2], start[3]};
  if (level_loads) {
    share_due = true;
  } else {
    share_due = false;
    d3_draw_prepare();
    // free at all times, and what play itself takes on top of the level: 1.3 MB in level 8
    static const int keep = (getenv("D3_KEEP_FREE") ? atoi(getenv("D3_KEEP_FREE")) : 4000) * 1000 + 1300000;
    d3_host_memory_t m;
    d3_host_memory(&m);
    // After a load of a game the stores still hold the most of before
    int extra = (int)m.psram_free - keep + Model_store_bytes + Lightmap_store_bytes + Bitmap_store_bytes +
                Sound_store_bytes();
    for (int s : start)
      extra -= s;
    // By the time that a MB saves: all models of a level are 2.7 MB, and few sounds come back above 2 MB.
    const int most[4] = {2700000, 2000000, 5000000, 5000000};
    for (int i = 0; i < 4 && extra > 0; i++) {
      const int part = std::max(0, std::min(i == 2 ? extra / 2 : extra, most[i] - size[i]));
      size[i] += part;
      extra -= part;
    }
    say("stores: models %d kB, sounds %d kB, lightmaps %d kB, textures %d kB of %u kB free", size[0] / 1000,
        size[1] / 1000, size[2] / 1000, size[3] / 1000, (unsigned)m.psram_free / 1000);
  }
  Model_store_limit = size[0], Sound_store_limit = size[1], Lightmap_store_limit = size[2], Bitmap_store_limit = size[3];
  if (level_loads) { // the load itself takes the most memory of all
    Sound_store_trim();
    ModelStoreTrim();
  }
}

// The TelCom over a level takes 3 to 5 MB, more than a large level leaves. The next frame of the game sets the sizes again.
void d3_stores_small() {
  Bitmap_store_limit = Lightmap_store_limit = 100000;
  for (int i = 0; i < 2; i++) // what the last frame used is kept for one more
    bm_StoreFrame(), lm_StoreFrame();
  share_due = true;
}

#ifdef D3_PLAY
// Every quarter of a second: the ship's own speed (right, up, forward) and turn (pitch, heading, bank), and what it fires
#ifdef D3_KEYS_TEST
extern "C" bool d3_keys_level_ends(void);
#endif
static void say_ship() {
  static int64_t last;
  if (d3_host_us() - last < 250000 || !Player_object)
    return;
  last = d3_host_us();
  const object &o = *Player_object;
  const player &p = Players[Player_num];
  const vector &v = o.mtype.phys_info.velocity, &r = o.mtype.phys_info.rotvel;
  int shots = 0, flares = 0;
  for (int i = 0; i <= Highest_object_index; i++)
    if (Objects[i].type == OBJ_WEAPON && Objects[i].parent_handle == o.handle)
      strcasestr(Weapons[Objects[i].id].name, "flare") ? flares++ : shots++;
  say("ship: right %.0f up %.0f forward %.0f pitch %.0f heading %.0f bank %.0f weapon %d missile %d energy %.0f burn %.1f shots %d "
      "flares %d view %d state %d", vm_Dot3Product(v, o.orient.rvec), vm_Dot3Product(v, o.orient.uvec), vm_Dot3Product(v, o.orient.fvec), r.x(), r.y(), r.z(),
      p.weapon[PW_PRIMARY].index, p.weapon[PW_SECONDARY].index, p.energy, p.afterburn_time_left, shots, flares,
      Viewer_object == Player_object, Game_interface_mode);
#ifdef D3_KEYS_TEST
  static std::string settings;
  char now[160];
  snprintf(now, sizeof now, "settings: effects %.2f, music %.2f, gamma %.2f, view %.0f, depth %.0f, detail level %d",
           Sound_system.GetMasterVolume(), D3MusicGetVolume(), Render_preferred_state.gamma, Render_FOV_setting,
           Detail_settings.Terrain_render_distance / 16, Default_detail_level);
  if (settings != now)
    say("%s", (settings = now).c_str());
#endif
}
#endif

void scout_game_frame(void (*frame)()) {
  if (share_due)
    d3_share_memory(false);
  static long limit = getenv("D3SCOUT_FRAMES") ? atol(getenv("D3SCOUT_FRAMES")) : -1;
  static int step = getenv("D3_STEP_MS") ? atoi(getenv("D3_STEP_MS")) : 16;
#ifdef D3_KEYS_TEST
  if (d3_keys_level_ends())
    SetGameState(GAMESTATE_LVLEND); // as the level's script does after its last goal
#endif
#ifdef D3_PLAY
  static const bool plan = getenv("D3SCOUT_PLAN"); // a flight by script, for a test
#else
  constexpr bool plan = true;
#endif
#ifdef D3_PLAY
  static const bool ship = getenv("D3_SHIP"); // what the ship does, for a test of the controls
  if (ship)
    say_ship();
#endif
  if (scout_tour_hook && plan)
    scout_tour_hook(game_frames);
  if (frames_file && ftell(frames_file) - frames_mark > 24 * 1024) {
    fflush(frames_file); // outside the frame that is timed
    frames_mark = ftell(frames_file);
  }
  d3_host_progress();
  if (ten_at == 0)
    ten_at = d3_host_us(), ten_start = now_sums();

  const Sums a = now_sums();
  d3_part(P_OTHER);
  uint64_t p0[P_COUNT];
  memcpy(p0, part_ticks, sizeof p0);
#ifndef __riscv
  const long long i0 = instructions();
#endif
#ifndef __riscv
  // D3_PROFILE_FRAMES=<from>-<to>: the PC's profiler over those game frames
  static int from = -1, to = -1;
  static const bool some = getenv("D3_PROFILE_FRAMES") && sscanf(getenv("D3_PROFILE_FRAMES"), "%d-%d", &from, &to) == 2;
  if (some && (game_frames == from || game_frames == to))
    d3_host_profile(game_frames == from);
#endif
  const int64_t t0 = d3_host_us();
#ifdef D3_PLAY
  if (!step)
    d3_mix_frame(d3_mix_blocks());
  else
#endif
  {
    // Sound for as much time as the frame stands for
    static int owed;
    owed += step ? step : 16;
    d3_mix_frame(owed / 16);
    owed %= 16;
  }
#ifdef D3_PLAY
  Store_after_pagein = Sound_in_read = d3_mix_more;
  frame();
  Store_after_pagein = Sound_in_read = nullptr; // not in a level's load
#else
  frame();
#endif
  const int64_t t1 = d3_host_us();
#ifndef __riscv
  const long long i1 = instructions();
#endif
  d3_part(P_OTHER);
  const uint32_t us = (uint32_t)(t1 - t0);
  total.us += us;
  total.frames++;
  total.longest = std::max(total.longest, us);
  frame_us.push_back(us);
  static unsigned long views;
  if (views == scout_views)
    still_us.push_back(us);
  if (frames_file) {
    const Sums b = now_sums();
    fprintf(frames_file, "G %ld %u%s", game_frames, (unsigned)us, views == scout_views ? "" : " new");
    for (int i = 0; i < P_COUNT; i++)
      fprintf(frames_file, " %u", (unsigned)((part_ticks[i] - p0[i]) / ticks_per_us));
#ifndef __riscv
    fprintf(frames_file, " i%lld", i1 - i0);
#endif
    fprintf(frames_file, " | %u %u %u %u\n", b.gl.polys - a.gl.polys, b.gl.drawn - a.gl.drawn, b.gl.binds - a.gl.binds,
            (unsigned)((b.io.bytes - a.io.bytes) / 1024));
  }
#if defined(D3_PLAY) && (defined(D3_KEYS_TEST) || !defined(__riscv))
  if (us > 90000) { // beside the speaker's gaps (play/d3_sound.c)
    const Sums b = now_sums();
    const int now = b.tex + b.lm + b.models;
    char what[160];
    int n = 0;
    for (int i = 0; i < P_COUNT; i++)
      n += snprintf(what + n, sizeof what - n, " %u", (unsigned)((part_ticks[i] - p0[i]) / ticks_per_us / 1000));
    say("long: %u ms up to %u; parts%s; %u kB, read again so far %d", (unsigned)(us / 1000), (unsigned)(t1 / 1000), what,
        (unsigned)((b.io.bytes - a.io.bytes) / 1024), now);
  }
#endif
  views = scout_views;
  game_frames++;
  if (d3_host_us() - ten_at >= 10000000) {
    const Sums s = now_sums();
    report("10 s", ten_start, s);
    d3_host_log_sync();
    ten_start = s;
    ten_at = d3_host_us();
  }
  d3_part(P_OTHER);
  if (limit >= 0 && game_frames >= limit)
    scout_exit();
}

// ---- the start ----
class D3App final : public oeLnxApplication {
public:
  D3App() : oeLnxApplication(APPFLAG_WINDOWEDMODE | APPFLAG_NOMOUSECAPTURE | APPFLAG_NOSHAREDMEMORY) { Descent = this; }
};
class D3Database final : public oeLnxAppDatabase {
public:
  D3Database() {
    create_record("Descent3");
    write("local directory", "", 1);
    write("net directory", "", 1);
    Database = this;
  }
};

// d3run.txt: lines of game arguments (they start with a minus sign) and of NAME=value. $D is the game's folder.
static std::vector<std::string> args;
static void read_settings() {
  const std::string dir = d3_host_dir();
  args = {"descent3"};
#ifdef D3_PLAY
  // d3play.txt is for tests: it can add to these and change them
  const std::string own = d3_host_own_dir(), tmp = own + "/tmp";
  for (const char *a : {"-additionaldir", dir.c_str(), "-tempdir", tmp.c_str(), "-nointro", "-nonetwork",
                        "-nomousegrab", "-windowed", "-Width", "400", "-Height", "240"})
    args.push_back(a);
  // The engine's own library: beside the game's files, or where the app repository puts it
  for (const char *a : {"/sd/apps/com.annejan.descent3", "/int/apps/com.annejan.descent3"})
    if (access((std::string(a) + "/" PRIMARY_HOG).c_str(), R_OK) == 0)
      args.push_back("-additionaldir"), args.push_back(a);
  if (own != dir)
    args.push_back("-additionaldir"), args.push_back(own);
  for (const auto &[name, value] : {std::pair{"D3_STEP_MS", "0"}, {"D3_DRAW", "5"}, {"D3_SHOW", "1"}, {"D3_MIX", "1"}})
    setenv(name, value, 1);
#ifdef D3_RELEASE
  FILE *f = nullptr;
#else
  FILE *f = fopen((dir + "/d3play.txt").c_str(), "r");
#endif
  if (!f)
    return;
#else
  FILE *f = fopen((dir + "/d3run.txt").c_str(), "r");
  if (!f) {
    say("No d3run.txt in %s", dir.c_str());
    d3_host_exit(1);
  }
#endif
  char line[256];
  while (fgets(line, sizeof line, f)) {
    std::string s = line;
    while (!s.empty() && (unsigned char)s.back() <= ' ')
      s.pop_back();
    for (size_t i; (i = s.find("$D")) != std::string::npos;)
      s.replace(i, 2, dir);
    if (s.empty() || s[0] == '#')
      continue;
    say("d3run: %s", s.c_str());
    if (s[0] == '-') {
      for (size_t b = 0; b < s.size();) {
        size_t e = std::min(s.find(' ', b), s.size());
        if (e > b)
          args.push_back(s.substr(b, e - b));
        b = e + 1;
      }
    } else if (size_t i = s.find('='); i != std::string::npos)
      setenv(s.substr(0, i).c_str(), s.c_str() + i + 1, 1);
  }
  fclose(f);
}

static void engine();
int d3_engine_main(void) {
  try {
    engine();
  } catch (const std::exception &e) {
    say("An exception came out of the engine: %s", e.what());
  } catch (...) {
    say("An exception came out of the engine");
  }
  d3_host_exit(1);
}

static void engine() {
  {
    const uint32_t c0 = ticks();
    const int64_t t0 = d3_host_us();
    while (d3_host_us() - t0 < 20000)
      ;
#ifdef __riscv
    ticks_per_us = (float)(uint32_t)(ticks() - c0) / (float)(d3_host_us() - t0);
#else
    (void)c0;
#endif
    say("%.1f clock ticks a microsecond", (double)ticks_per_us);
  }
  part_since = ticks();
  read_settings();
  std::vector<char *> argv;
  for (auto &a : args)
    argv.push_back(&a[0]);
  argv.push_back(nullptr);
  GatherArgs(argv.data());
  const std::string dir = d3_host_dir();
  if (const char *name = getenv("D3SCOUT_LOG"))
    if ((frames_file = fopen(name, "w")))
      setvbuf(frames_file, nullptr, _IOFBF, 32 * 1024);
  frame_us.reserve(2048);
  still_us.reserve(2048);

  if (const char *p = getenv("D3_PROFILE"); p && !strcmp(p, "start"))
    d3_host_profile(true);
  static D3App app;
  static D3Database database;
  ddio_MouseSetGrab(false);
  StartDedicatedServer();
  PreInitD3Systems();
  app.init();
  Descent3();
  say("Descent3() came back");
  d3_host_exit(0);
}
