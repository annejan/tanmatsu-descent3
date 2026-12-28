// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The badge build's own object files of the engine, as a program for tools/rv/rvsim.c: this has what the app gives
// (d3_host.h) and the calls of the C library, both by way of ecall (rvsim.c, "engine"). tools/rv/engine.sh builds and runs it.
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include "d3_host.h"

#undef errno
extern "C" int *d3_errno(void) { return &errno; }

static long call(int n, long a = 0, long b = 0, long c = 0) {
  register long a0 asm("a0") = a, a1 asm("a1") = b, a2 asm("a2") = c, a7 asm("a7") = n;
  asm volatile("ecall" : "+r"(a0), "+r"(a1) : "r"(a2), "r"(a7) : "memory");
  return a0;
}
static uint32_t ticks() {
  uint32_t t;
  asm volatile("csrr %0, mcycle" : "=r"(t));
  return t;
}
static long bad(long r) {
  if (r < 0)
    errno = ENOENT;
  return r;
}
extern "C" {
int open(const char *p, int flags, ...) { return bad(call(100, (long)p, flags)); }
int close(int f) { return call(101, f); }
ssize_t read(int f, void *p, size_t n) { return call(102, f, (long)p, n); }
ssize_t write(int f, const void *p, size_t n) { return call(103, f, (long)p, n); }
off_t lseek(int f, off_t o, int from) { return bad(call(104, f, (long)o, from)); }
int stat(const char *p, struct stat *s) {
  memset(s, 0, sizeof *s);
  long size[2];
  if (bad(call(105, (long)p, (long)size)) < 0)
    return -1;
  s->st_mode = size[0], s->st_size = size[1];
  return 0;
}
int lstat(const char *p, struct stat *s) { return stat(p, s); }
int fstat(int f, struct stat *s) {
  memset(s, 0, sizeof *s);
  const off_t now = lseek(f, 0, SEEK_CUR);
  s->st_mode = S_IFREG | 0644, s->st_size = lseek(f, 0, SEEK_END);
  lseek(f, now, SEEK_SET);
  return 0;
}
int access(const char *p, int) {
  struct stat s;
  return stat(p, &s);
}
int unlink(const char *p) { return bad(call(106, (long)p)); }
int rmdir(const char *p) { return bad(call(106, (long)p)); }
int mkdir(const char *p, mode_t) { return bad(call(107, (long)p)); }
int rename(const char *p, const char *q) { return bad(call(115, (long)p, (long)q)); }
int chdir(const char *) { return 0; }
char *getcwd(char *p, size_t) { return strcpy(p, "/"); }
int isatty(int f) { return f < 3; }
struct Dir {
  long h;
  struct dirent e;
  char room[256];
};
DIR *opendir(const char *p) {
  const long h = bad(call(108, (long)p));
  if (h < 0)
    return nullptr;
  Dir *d = (Dir *)calloc(1, sizeof(Dir));
  d->h = h;
  return (DIR *)d;
}
struct dirent *readdir(DIR *p) {
  Dir *d = (Dir *)p;
  return call(109, d->h, (long)d->e.d_name) ? &d->e : nullptr;
}
int closedir(DIR *p) {
  call(110, ((Dir *)p)->h);
  free(p);
  return 0;
}
// One thread
int pthread_mutex_init(pthread_mutex_t *, const pthread_mutexattr_t *) { return 0; }
int pthread_mutex_destroy(pthread_mutex_t *) { return 0; }
int pthread_mutex_lock(pthread_mutex_t *) { return 0; }
int pthread_mutex_trylock(pthread_mutex_t *) { return 0; }
int pthread_mutex_unlock(pthread_mutex_t *) { return 0; }
int pthread_mutexattr_init(pthread_mutexattr_t *) { return 0; }
int pthread_mutexattr_settype(pthread_mutexattr_t *, int) { return 0; }
int pthread_mutexattr_destroy(pthread_mutexattr_t *) { return 0; }
int pthread_cond_broadcast(pthread_cond_t *) { return 0; }
int pthread_cond_signal(pthread_cond_t *) { return 0; }
int pthread_cond_wait(pthread_cond_t *, pthread_mutex_t *) { return 0; }
int pthread_cond_destroy(pthread_cond_t *) { return 0; }
int pthread_once(pthread_once_t *once, void (*f)(void)) {
  static void *done[64];
  for (void *&d : done) {
    if (d == once)
      return 0;
    if (!d) {
      d = once;
      break;
    }
  }
  f();
  return 0;
}
static const void *values[32];
static unsigned keys = 1;
int pthread_key_create(pthread_key_t *k, void (*)(void *)) {
  *k = keys++;
  return 0;
}
int pthread_key_delete(pthread_key_t) { return 0; }
void *pthread_getspecific(pthread_key_t k) { return (void *)values[k]; }
int pthread_setspecific(pthread_key_t k, const void *v) {
  values[k] = v;
  return 0;
}
pthread_t pthread_self(void) { return (pthread_t)1; }
// The C library's clears byte by byte, the chip's ROM by words
__attribute__((optimize("no-tree-loop-distribute-patterns"))) void *memset(void *to, int c, size_t n) {
  uint8_t *p = (uint8_t *)to;
  const uint32_t v = (uint8_t)c * 0x01010101u;
  for (; n && ((uintptr_t)p & 3); n--)
    *p++ = c;
  uint32_t *w = (uint32_t *)p;
  for (; n >= 32; n -= 32, w += 8)
    w[0] = v, w[1] = v, w[2] = v, w[3] = v, w[4] = v, w[5] = v, w[6] = v, w[7] = v;
  for (; n >= 4; n -= 4)
    *w++ = v;
  for (p = (uint8_t *)w; n; n--)
    *p++ = c;
  return to;
}
extern char bare_heap[];
static char *heap = bare_heap;
void *sbrk(ptrdiff_t n) {
  char *p = heap;
  heap += n;
  return p;
}
int64_t d3_host_us(void) {
  static uint32_t last;
  static uint64_t all;
  const uint32_t t = ticks();
  all += (uint32_t)(t - last), last = t;
  return all / 360;
}
int gettimeofday(struct timeval *t, void *) {
  const int64_t us = d3_host_us();
  t->tv_sec = 1766800000 + us / 1000000, t->tv_usec = us % 1000000;
  return 0;
}
int clock_gettime(clockid_t, struct timespec *t) {
  const int64_t us = d3_host_us();
  t->tv_sec = 1766800000 + us / 1000000, t->tv_nsec = us % 1000000 * 1000;
  return 0;
}
void _exit(int code) {
  call(0, code);
  __builtin_unreachable();
}
#ifdef BARE_CHECK // the simulator's own heap, which checks every access (rvsim.c)
void *malloc(size_t n) { return (void *)call(117, n, 16); }
void free(void *p) { call(118, (long)p); }
void *calloc(size_t a, size_t b) { return memset(malloc(a * b), 0, a * b); }
void *aligned_alloc(size_t align, size_t n) { return (void *)call(117, n, align); }
void *memalign(size_t align, size_t n) { return aligned_alloc(align, n); }
int posix_memalign(void **p, size_t align, size_t n) { return *p = aligned_alloc(align, n), 0; }
void *realloc(void *p, size_t n) {
  void *q = malloc(n);
  if (p) {
    const size_t old = call(119, (long)p);
    memcpy(q, p, old < n ? old : n);
    free(p);
  }
  return q;
}
#endif
void *__real_malloc(size_t);
void *__wrap_malloc(size_t n) {
  void *p = __real_malloc(n ? n : 1);
  return p ? memset(p, 0, n) : p;
}

const char *d3_host_dir(void) {
  static char dir[256];
  if (!*dir)
    call(111, (long)dir);
  return dir;
}
const char *d3_host_own_dir(void) { return d3_host_dir(); }
void d3_host_sleep_ms(int) {}
void d3_host_log(const char *line) { call(2, (long)line); }
void d3_host_log_sync(void) {}
void d3_host_progress(void) {}
void d3_host_memory(d3_host_memory_t *m) {
  memset(m, 0, sizeof *m);
  m->psram_free = m->psram_lowest = 6000000; // the stores take what the badge's level 8 leaves them, about
}
void d3_host_profile(bool on) { call(on ? 3 : 114); }
void d3_host_io(char) {}
void d3_host_status(const char *) {}
void *d3_host_fast_memory(size_t n) { // internal memory: a miss of the first cache ends there
  void *p = aligned_alloc(128, (n + 127) & ~127u);
  call(7, (long)p, (long)p + n);
  return p;
}
void d3_host_other_core_start(void (*work)(void *), void *arg) { // done at once, and not counted
  const long was = call(116, 0);
  work(arg);
  call(116, was);
}
void d3_host_other_core_wait(void) {}
bool d3_host_panel(uint16_t **buffers, int n, int w, int h, bool) {
  for (int i = 0; i < n; i++)
    buffers[i] = (uint16_t *)aligned_alloc(128, w * h * 2);
  return true;
}
void d3_host_show(const uint16_t *) {}
bool d3_host_picture_busy(const uint16_t *) { return false; }
void d3_host_picture(const uint16_t *, int, int, int) {}
void d3_host_exit(int code) { _exit(code); }

#ifdef BARE_PLUGIN // the engine is d3play.plg, linked against this program by plugin/link_plugin.py as against the app
#include "d3_plugin_head.h"
__attribute__((aligned(128), section(".bss.plugin_area"))) uint8_t d3_plugin_area[BARE_PLUGIN * 1024];
static const d3_plugin_head_t &head = *(const d3_plugin_head_t *)d3_plugin_area;
static bool load(uint32_t from, void *to, uint32_t size) {
  const int f = open("d3play.plg", 0);
  const bool ok = lseek(f, from, SEEK_SET) == (off_t)from && read(f, to, size) == (ssize_t)size;
  close(f);
  return ok;
}
#define d3_engine_main bare_plugin // the engine's own name is the plugin's
int bare_plugin(void) {
  d3_plugin_head_t h;
  if (!load(0, &h, sizeof h) || h.magic != D3_PLUGIN_MAGIC || h.link_address != (uint32_t)d3_plugin_area)
    return call(2, (long)"no plugin of this program"), 1;
  extern char bare_guard[], bare_guard_end[];
  call(120, (long)bare_guard, (long)bare_guard_end);
  if (!load(0, d3_plugin_area, h.file_end - h.link_address))
    return 1;
  for (const d3_plugin_func_t *c = head.ctors; c < head.ctors_end; c++)
    (*c)();
  return head.entry();
}
bool d3_host_overlay(const char *name, void **at) {
  for (uint32_t i = 0; i < head.overlay_count; i++) {
    d3_plugin_overlay_t o;
    load(head.overlay_table + i * sizeof o, &o, sizeof o);
    if (!strcasecmp(o.name, name)) {
      // What a script that is gone leaves behind must not work by luck
      memset((void *)head.overlay_at, 0, d3_plugin_area + sizeof d3_plugin_area - (uint8_t *)head.overlay_at);
      call(2, (long)"overlay"), call(2, (long)name);
      *at = (void *)head.overlay_at;
      return load(o.offset, *at, o.size);
    }
  }
  return false;
}
// The play build's keys, pad, mouse and speaker: nobody there
bool d3_host_key(d3_key_t *) { return false; }
void d3_host_key_done(void) {}
bool d3_host_mouse(d3_mouse_t *m) { return memset(m, 0, sizeof *m), false; }
void d3_host_pad(d3_pad_t *p) { memset(p, 0, sizeof *p); }
bool d3_host_leaving(void) { return false; }
void d3_host_sound(const int16_t *, int) {}
int d3_host_sound_waiting(void) { return 4000; }
bool d3_host_panel_sizes(uint16_t **b, int n, int w, int h, int big_w, int big_h, bool) {
  uint16_t *p = (uint16_t *)aligned_alloc(128, 2 * (n * w * h > big_w * big_h ? n * w * h : big_w * big_h));
  for (int i = 0; i < n; i++)
    b[i] = p + i * w * h;
  return true;
}
void d3_host_show_sized(const uint16_t *p, int w, int h) { // one number for each picture: two builds must draw the same
  uint32_t sum = 0;
  for (int i = 0; i < w * h; i++)
    sum = sum * 31 + p[i];
  printf("shown %d x %d %08x\n", w, h, (unsigned)sum);
}
#else
bool d3_host_overlay(const char *, void **at) { return *at = nullptr, true; }
#endif

typedef void (*Init)(void);
extern Init __init_array_start[], __init_array_end[];
extern char **environ;
__attribute__((used)) void bare_main(void) {
  static char *none[1];
  environ = none;
  for (Init *f = __init_array_start; f < __init_array_end; f++)
    (*f)();
  _exit(d3_engine_main());
}
__attribute__((naked, used, section(".text._start"))) void _start(void) {
  asm(".option push\n.option norelax\nla gp, __global_pointer$\n.option pop\ntail bare_main");
}
}
