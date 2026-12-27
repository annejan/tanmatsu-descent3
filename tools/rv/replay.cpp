// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Draws one captured frame (D3_DRAW_CAPTURE) with port/plugin/d3_draw.cpp and d3_raster.cpp as the badge's compiler
// makes them, in the simulator: tools/rv/run.sh. Each way of drawing has its own line of counts.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "d3_draw.cpp"

extern "C" char _end[];
static uint32_t call(uint32_t number, uint32_t a, uint32_t b = 0) {
  register uint32_t a0 __asm__("a0") = a;
  register uint32_t a1 __asm__("a1") = b;
  register uint32_t a7 __asm__("a7") = number;
  __asm__ volatile("ecall" : "+r"(a0) : "r"(a1), "r"(a7) : "memory");
  return a0;
}
alignas(128) static char inner[400 * R_BAND * 7 * 2 + 1088 + 400 * 24 * 6]; // band buffers
static size_t inner_at;
extern "C" {
void *malloc(size_t n) { // never freed
  static char *top = _end;
  top = (char *)(((uintptr_t)top + 127) & ~(uintptr_t)127);
  char *p = top;
  top += n;
  return p;
}
void free(void *) {}
void abort() { call(2, (uint32_t) "abort"); call(0, 0); for (;;) {} }
void *d3_host_fast_memory(size_t n) {
  void *p = inner + inner_at;
  inner_at += (n + 63) & ~63;
  return p;
}
int64_t d3_host_us() { return 0; }
void d3_host_log(const char *s) { call(2, (uint32_t)s); }
void d3_host_other_core_start(void (*)(void *), void *) {}
void d3_host_other_core_wait() {}
void d3_host_picture(const uint16_t *, int, int, int) {}
bool d3_host_panel(uint16_t **b, int n, int w, int h, bool) { while (n--) b[n] = (uint16_t *)malloc(w * h * 2); return true; }
void d3_host_show(const uint16_t *) {}
bool d3_host_picture_busy(const uint16_t *) { return false; }
char *getenv(const char *) { return nullptr; }
int snprintf(char *b, size_t, const char *, ...) { b[0] = 0; return 0; }
int fprintf(FILE *, const char *, ...) { return 0; }
int atoi(const char *) { return 0; }
}
void *operator new(size_t n) { return malloc(n); }
void operator delete(void *) noexcept {}
void operator delete(void *, size_t) noexcept {}
void d3_mix_help() {}
uint32_t d3_mix_us() { return 0; }
FILE *scout_log_file() { return nullptr; }
uint32_t d3_ticks() { return 0; }
float d3_ticks_per_us() { return 1; }
long d3_game_frame() { return 0; }
int d3_part(int) { return 0; }

static void feed(uint8_t *image) {
  const uint32_t *head = (const uint32_t *)image;
  const uint8_t *at = image + 16 + head[1];
  for (uint32_t i = 0; i < head[0]; i++) {
    int nv;
    memcpy(&nv, at, 4), at += 4;
    D3DrawFace f;
    memcpy(&f, at, sizeof f), at += sizeof f;
    if (f.tex)
      f.tex = (const uint16_t *)(image + (uintptr_t)f.tex);
#ifdef RV_NO_LIGHTMAP
    f.lm = nullptr;
#endif
    if (f.lm)
      f.lm = (const uint16_t *)(image + (uintptr_t)f.lm);
    d3_draw_polygon((const D3DrawVert *)at, nv, f);
    at += nv * sizeof(D3DrawVert);
  }
}
extern "C" void begin(uint8_t *image) {
  call(7, (uint32_t)inner, (uint32_t)(inner + sizeof inner));
  picture = (uint16_t *)malloc(W * H * 2);
#ifndef NO_OLD
  way = 1;
  lists[0] = {(Poly *)malloc(MAX_POLYS * sizeof(Poly)), (D3DrawVert *)malloc(MAX_VERTS * sizeof(D3DrawVert)), 0, 0, 0};
  band_color = (uint16_t *)d3_host_fast_memory(W * BAND * 2);
  band_depth = (float *)d3_host_fast_memory(W * BAND * 4);
  Counts n;
  int64_t c;
  feed(image);
  call(3, 0);
  draw<FLAT>(lists[0], n, c), call(6, (uint32_t) "old-flat");
  draw<TEX>(lists[0], n, c), call(6, (uint32_t) "old-tex");
  draw<MONO>(lists[0], n, c), call(6, (uint32_t) "old-mono");
  draw<RGB>(lists[0], n, c), call(6, (uint32_t) "old-rgb");
  call(4, 0);
#endif
  way = 6;
  if (!soft_start())
    abort();
#ifdef RV_W // what-ifs: a smaller picture, no lightmaps, no small faces (R_SMALL in d3_raster.cpp)
  soft_w = RV_W, soft_h = RV_H;
#endif
  call(1, r_test_vectors(image));
  call(3, 0);
  call(6, (uint32_t) "skip");
  feed(image), call(6, (uint32_t) "new-add");
  soft_job = &soft[0];
  *soft_next = 0;
  soft_bands(0);
  call(6, (uint32_t) "new-draw");
  call(4, 0);
  call(5, (uint32_t)picture);
  call(0, 0);
}
extern "C" __attribute__((naked, section(".text.start"))) void _start() {
  __asm__(".option push\n.option norelax\nla gp, __global_pointer$\n.option pop\nj begin");
}
