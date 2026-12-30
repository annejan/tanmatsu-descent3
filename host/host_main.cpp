// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The badge's engine as a 32-bit PC program: the same sources, with this in
// place of the app. host/run.sh runs it on a card folder.
#include <pthread.h>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>
#include <vector>
#include <fcntl.h>
#include <linux/perf_event.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <ucontext.h>
#include <unistd.h>

#include "d3_host.h"

static const char *dir;
static timespec start;
static char *stack_low;
#ifdef D3_PLAY // play_shim.cpp
void shim_start();
void shim_log_line(const char *line);
#endif

extern "C" {
const char *d3_host_dir(void) { return dir; }
const char *d3_host_own_dir(void) { return dir; }
int64_t d3_host_us(void) {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (t.tv_sec - start.tv_sec) * 1000000ll + (t.tv_nsec - start.tv_nsec) / 1000;
}
void d3_host_sleep_ms(int ms) { usleep(ms * 1000); }
#ifdef D3_PLAY
void d3_keys_log(const char *line);
void d3_host_log(const char *line) { shim_log_line(line), d3_keys_log(line); }
#else
void d3_host_log(const char *line) { printf("%9.3f %s\n", d3_host_us() / 1e6, line); }
#endif
void d3_host_log_sync(void) { fflush(stdout); }
// What the heap holds, for the memory lines of the log: "PSRAM free" is what would be left of HEAP_ROOM, the
// badge's 32 MB less the plugin's area, the engine's stack, the frame buffer and the app's own static data.
#include <malloc.h>
#ifdef D3_PLAY
#define HEAP_ROOM ((23600u - 128) * 1024) // its plugin is a little larger (Makefile, D3_PLUGIN_AREA_KB)
#else
#define HEAP_ROOM (23600u * 1024)
#endif
static unsigned heap_most;
static unsigned heap_now() {
  const struct mallinfo2 m = mallinfo2();
  const unsigned n = m.uordblks + m.hblkhd;
  if (n > heap_most)
    heap_most = n;
  return n;
}
// D3_WATCH=<ms>: each stretch longer than that without a sign of life, with the time of its end, and the longest one at the
// end. On the badge the stall detector restarts the app after CONFIG_TPK_CRASHLOG_STALL_SECONDS of it.
static int64_t alive_at, alive_longest, quiet_longest;
static void alive(const char *what) {
  static const int limit = getenv("D3_WATCH") ? atoi(getenv("D3_WATCH")) : 0;
  const int64_t now = d3_host_us(), gap = now - alive_at;
  alive_at = now;
  if (gap > alive_longest)
    alive_longest = gap;
  if (gap > quiet_longest)
    quiet_longest = gap;
  if (limit && gap > limit * 1000ll)
    printf("%9.3f watch: nothing for %.3f s%s\n", now / 1e6, gap / 1e6, what);
}
void d3_host_progress(void) {
  heap_now();
  alive("");
}
// D3_PROFILE in d3run.txt works here too: one sample every million instructions, <folder>/samples.txt has
// the return addresses' chain by frame pointer. tools/hostprofile.py names them.
static int prof_fd = -1;
static uint32_t *prof_mem;
static volatile unsigned prof_n;
#define PROF_MAX (1u << 20)
static void prof_hit(int, siginfo_t *, void *c) {
  ucontext_t *u = (ucontext_t *)c;
  uint32_t *bp = (uint32_t *)u->uc_mcontext.gregs[REG_EBP], *sp = (uint32_t *)u->uc_mcontext.gregs[REG_ESP];
  if (prof_n + 20 < PROF_MAX) {
    prof_mem[prof_n++] = u->uc_mcontext.gregs[REG_EIP];
    for (int i = 0; i < 16 && bp > sp && bp < sp + 60000; i++) {
      prof_mem[prof_n++] = bp[1];
      if ((uint32_t *)bp[0] <= bp)
        break;
      bp = (uint32_t *)bp[0];
    }
    prof_mem[prof_n++] = 0;
  }
  ioctl(prof_fd, PERF_EVENT_IOC_REFRESH, 1);
}
void d3_host_profile(bool on) {
  if (on) {
    prof_mem = (uint32_t *)calloc(PROF_MAX, 4);
    perf_event_attr a{};
    a.size = sizeof a;
    a.type = PERF_TYPE_HARDWARE;
    a.config = PERF_COUNT_HW_INSTRUCTIONS;
    a.sample_period = 1000003;
    a.exclude_kernel = a.exclude_hv = a.disabled = 1;
    a.wakeup_events = 1;
    prof_fd = (int)syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
    struct sigaction sa{};
    sa.sa_sigaction = prof_hit;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigaction(SIGIO, &sa, nullptr);
    fcntl(prof_fd, F_SETFL, O_RDWR | O_NONBLOCK | O_ASYNC);
    fcntl(prof_fd, F_SETSIG, SIGIO);
    fcntl(prof_fd, F_SETOWN, getpid());
    ioctl(prof_fd, PERF_EVENT_IOC_REFRESH, 1);
  } else {
    ioctl(prof_fd, PERF_EVENT_IOC_DISABLE, 0);
    char name[300];
    snprintf(name, sizeof name, "%s/samples.txt", dir);
    FILE *f = fopen(name, "w");
    for (unsigned i = 0; i < prof_n; i++)
      prof_mem[i] ? fprintf(f, "%x ", prof_mem[i]) : fprintf(f, "\n");
    fclose(f);
  }
}
void d3_host_io(char mark) { // D3_SLOW_US: a read, seek or open takes so much longer, as on a card
  static const int us = getenv("D3_SLOW_US") ? atoi(getenv("D3_SLOW_US")) : 0;
  static const int from = getenv("D3_SLOW_FROM") ? atoi(getenv("D3_SLOW_FROM")) : 0; // seconds after the start
  if (us && mark && d3_host_us() >= from * 1000000ll)
    usleep(us);
}
void d3_host_status(const char *) {}
void *d3_host_fast_memory(size_t n) { return calloc(1, n); }
static pthread_t other_core;
static struct {
  void (*work)(void *);
  void *arg;
} other_work;
static void *other_main(void *) {
  // D3_OTHER_LATE_US: the other core begins later, so the engine is far in the next picture while this one is drawn
  static const int late = getenv("D3_OTHER_LATE_US") ? atoi(getenv("D3_OTHER_LATE_US")) : 0;
  if (late)
    usleep(late);
  other_work.work(other_work.arg);
  return nullptr;
}
void d3_host_other_core_start(void (*work)(void *), void *arg) {
  other_work = {work, arg};
  pthread_create(&other_core, nullptr, other_main, nullptr);
}
void d3_host_other_core_wait(void) { pthread_join(other_core, nullptr); }
static int panel_w, panel_h;
static const uint16_t *volatile shown;
bool d3_host_panel(uint16_t **buffers, int n, int w, int h, bool) {
  panel_w = w, panel_h = h;
  for (int i = 0; i < n; i++)
    if (!(buffers[i] = (uint16_t *)calloc(w * h, 2)))
      return false;
  return true;
}
static unsigned pictures;
void d3_host_show(const uint16_t *p) { shown = p, pictures++; }
unsigned d3_keys_pictures(void) { return pictures; }
int64_t d3_keys_quiet_us(void) { // the test's thread asks for it
  const int64_t longest = std::max<int64_t>(quiet_longest, d3_host_us() - alive_at);
  quiet_longest = 0;
  return longest;
}
bool d3_host_picture_busy(const uint16_t *) {
  return false;
}
static void save_picture(const uint16_t *p, int w, int h, const char *name) {
  FILE *f = fopen(name, "wb");
  fprintf(f, "P6 %d %d 255\n", w, h);
  for (int i = 0; i < w * h; i++) {
    const uint8_t c[3] = {(uint8_t)(p[i] >> 11 << 3), (uint8_t)((p[i] >> 5 & 63) << 2), (uint8_t)((p[i] & 31) << 3)};
    fwrite(c, 1, 3, f);
  }
  fclose(f);
}
void d3_host_picture(const uint16_t *p, int w, int h, int number) {
  char name[300];
  snprintf(name, sizeof name, "%s/pic%05d.ppm", dir, number);
  save_picture(p, w, h, name);
}
bool d3_host_overlay(const char *name, void **at) { // the PC program has all scripts in it
  printf("script %s\n", name);
  *at = nullptr;
  return true;
}
void d3_host_exit(int code) {
  if (getenv("D3_WATCH")) {
    alive(", then the end");
    printf("watch: the longest stretch was %.3f s\n", alive_longest / 1e6);
  }
  fflush(nullptr);
  if (getenv("D3_ATEXIT")) // the engine's own exit handlers too, which the badge does not run
    exit(code);
  _exit(code);
}
void d3_host_memory(d3_host_memory_t *m) {
  memset(m, 0, sizeof *m);
  m->psram_free = HEAP_ROOM - heap_now();
  m->psram_lowest = HEAP_ROOM - heap_most;
  // The part of the stack that was painted and is still so
  char *p = stack_low;
  while (*p == 0x5a)
    p++;
  m->stack_left = p - stack_low;
}
}

#ifdef D3_PLAY
extern "C" bool d3_host_panel_sizes(uint16_t **buffers, int n, int w, int h, int big_w, int big_h, bool) {
  uint16_t *p = (uint16_t *)calloc(1, 2 * (n * w * h > big_w * big_h ? n * w * h : big_w * big_h));
  for (int i = 0; i < n; i++)
    buffers[i] = p + i * w * h;
  return true;
}
extern "C" void d3_host_show_sized(const uint16_t *p, int w, int h) { // the panel has it at the next picture
  static const int ms = getenv("D3_PICTURE_MS") ? atoi(getenv("D3_PICTURE_MS")) : 0; // a picture takes at least that long
  static int64_t last;
  if (const int64_t left = last + ms * 1000 - d3_host_us(); ms && left > 0)
    usleep(left);
  last = d3_host_us();
  static std::vector<uint16_t> copy[2];
  static int now;
  copy[now ^= 1].assign(p, p + w * h);
  panel_w = w, panel_h = h, shown = copy[now].data(), pictures++;
}
extern "C" void d3_keys_picture(const char *path) {
  if (const uint16_t *p = shown)
    save_picture(p, panel_w, panel_h, path);
}
extern "C" void d3_keys_again(void) { // tools/again.sh starts the program again while keytest/next.txt is there
  d3_host_log("this start ends");
  fflush(nullptr);
  _exit(0);
}
void shim_show_picture(const char *name) {
  char path[300];
  snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  if (const uint16_t *p = shown)
    save_picture(p, panel_w, panel_h, path);
}
#endif

// As on the badge (port/app/d3_app.c): new blocks are zero. The engine counts on it in places.
extern "C" void *__wrap_malloc(size_t n) { return calloc(1, n ? n : 1); }
void *operator new(size_t n) { return calloc(1, n ? n : 1); }
void *operator new[](size_t n) { return calloc(1, n ? n : 1); }
void operator delete(void *p) noexcept { free(p); }
void operator delete[](void *p) noexcept { free(p); }
void operator delete(void *p, size_t) noexcept { free(p); }
void operator delete[](void *p, size_t) noexcept { free(p); }

#define STACK (1024 * 1024)
static __attribute__((noinline)) void paint() {
  char area[STACK];
  memset(area, 0x5a, sizeof area);
  stack_low = area;
  __asm__ volatile("" : : "r"(area) : "memory");
}

int main(int argc, char **argv) {
  if (argc != 2)
    return fprintf(stderr, "usage: d3host <folder with d3run.txt>\n"), 2;
  dir = realpath(argv[1], nullptr);
  clock_gettime(CLOCK_MONOTONIC, &start);
  paint();
#ifdef D3_PLAY
  shim_start();
#endif
  return d3_engine_main();
}
