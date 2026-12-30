// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A test of what drawing costs, not a renderer. With D3_DRAW=1 the null renderer hands every polygon over here. At the
// end of a frame the same list of polygons is drawn once in each way, at 400 x 240, and each way is timed:
//   flat   one colour a polygon: edges, spans, depth
//   tex    textured, perspective corrected every 16 pixels
//   mono   the same with light: one brightness, linear between the 16-pixel points
//   rgb    the same with coloured light, as the levels have
// The picture is made in bands of 24 lines in internal memory (colour 16 bits, depth 32) and copied to PSRAM, so a
// polygon that crosses bands is set up in each. Texture filter: nearest. Light of a lightmap: bilinear at the 16-pixel
// points. Blended faces read the picture; glows that add are blended too. Fog and specular light are not drawn.
// D3_DRAW=2: only rgb, on the other core, while the engine goes on with the next frame. D3_DRAW=3: the same, and the
// engine waits for it: the difference is what the two cores cost each other in memory. D3_DRAW=4: 2 and 3 in turns of 50
// frames.
// The new renderer (d3_raster.cpp): D3_DRAW=5: both cores, the second begins at once and the first helps when the engine
// has the next picture's list. 6: this core alone, between two frames of the engine, for a clean count. 7: 5 and 6 in
// turns of 50 frames. D3_DRAW_W and D3_DRAW_H: the size of its picture, 400 and 240 unless given.
// D3_DRAW_FROM=n: only from game frame n, to pass over the opening film. tools/badgedraw.py reads the result.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "bitmap.h"
#include "d3_draw.h"
#include "d3_mix.h"
#include "d3_host.h"
#include "d3_parts.h"
#include "d3_raster.h"
#include "noinit.h"
#include "scout.h"

FILE *scout_log_file();

namespace {
constexpr int W = 400, H = 240, BAND = 24, STEP = 16;
constexpr int MENU_W = 640, MENU_H = 480; // the play build
constexpr int MAX_POLYS = 6000, MAX_VERTS = 26000;
enum { FLAT, TEX, MONO, RGB, WAYS };

struct Poly {
  const uint16_t *tex, *lm;
  uint32_t first;
  uint8_t nv, tw, th, lw; // log2 of the sizes
  uint8_t alpha;          // 255: solid
  bool key, a4444, depth;
  int16_t top, bottom;
};
struct List {
  Poly *poly;
  D3DrawVert *vert;
  int polys, verts, lost;
};
struct Counts {
  uint32_t tested, written, spans;
};

int way = -1; // D3_DRAW
List lists[2];
int filling;
uint16_t *picture, *band_color;
float *band_depth;
uint64_t setup_ticks;
int64_t last_us[WAYS], copy_us, other_us;
Counts counts;
bool other_busy;

int log2of(int n) {
  int k = 0;
  while ((2 << k) <= n)
    k++;
  return k;
}
inline float clamp01(float f) { return f < 0 ? 0 : f > 1 ? 1 : f; }

struct Plane { // value at (x, y) of something that is linear on the screen
  float dx, dy, c;
  float at(float x, float y) const { return c + dx * x + dy * y; }
};

// Light of the lightmap at one point, 0 to 256 a colour
inline void light_at(const Poly &p, float lu, float lv, int out[3]) {
  const int n = 1 << p.lw;
  const int u = std::max(0, std::min((int)(lu * n * 16) - 8, (n - 1) * 16 - 1));
  const int v = std::max(0, std::min((int)(lv * n * 16) - 8, (n - 1) * 16 - 1));
  const uint16_t *t = p.lm + ((v >> 4) << p.lw) + (u >> 4);
  const int fu = u & 15, fv = v & 15;
  const int w[4] = {(16 - fu) * (16 - fv), fu * (16 - fv), (16 - fu) * fv, fu * fv};
  const unsigned c[4] = {t[0], t[1], t[n], t[n + 1]};
  int r = 0, g = 0, b = 0;
  for (int i = 0; i < 4; i++)
    r += (c[i] >> 10 & 31) * w[i], g += (c[i] >> 5 & 31) * w[i], b += (c[i] & 31) * w[i];
  out[0] = r >> 5, out[1] = g >> 5, out[2] = b >> 5; // 31 * 256 >> 5 = 248
}

inline unsigned blend(unsigned c, unsigned d, unsigned a) { // a: 0 to 32
  const uint32_t x = (c | c << 16) & 0x07e0f81f, y = (d | d << 16) & 0x07e0f81f;
  const uint32_t m = ((x * a + y * (32 - a)) >> 5) & 0x07e0f81f;
  return (m | m >> 16) & 0xffff;
}

template <int WAY, bool SOLID>
void span(const Poly &p, const Plane *pl, const Plane *light, unsigned flat, int y, int x0, int x1, uint16_t *color,
          float *depth, Counts &n) {
  const float fy = y + .5f;
  float q = pl[0].at(x0 + .5f, fy);
  const float dq = pl[0].dx;
  if (WAY == FLAT) {
    for (int x = x0; x < x1; x++, q += dq) {
      if (p.depth && q < depth[x])
        continue;
      n.written++;
      if (SOLID) {
        color[x] = flat;
        depth[x] = q;
      } else
        color[x] = blend(flat, color[x], p.alpha >> 3);
    }
    return;
  }
  const unsigned mu = (1u << p.tw) - 1, mv = (1u << p.th) - 1;
  const float su = (float)(1 << p.tw) * 65536, sv = (float)(1 << p.th) * 65536;
  float uq = pl[1].at(x0 + .5f, fy), vq = pl[2].at(x0 + .5f, fy);
  float luq = 0, lvq = 0;
  if (WAY != TEX && p.lm)
    luq = pl[3].at(x0 + .5f, fy), lvq = pl[4].at(x0 + .5f, fy);
  float w = 1 / q;
  // Coordinates wrap at whole textures. A float to 64 bits is a call into the ROM, so only the fraction is converted.
  float fu = uq * w, fv = vq * w;
  int32_t u = (int32_t)((fu - (float)(int)fu) * su), v = (int32_t)((fv - (float)(int)fv) * sv);
  int l[3] = {256 << 8, 256 << 8, 256 << 8}, dl[3] = {0, 0, 0};
  const auto light_here = [&](float x, int out[3]) {
    if (p.lm)
      light_at(p, luq * w, lvq * w, out);
    else
      for (int i = 0; i < 3; i++)
        out[i] = (int)(clamp01(light[i].at(x + .5f, fy)) * 256);
    if (WAY == MONO)
      out[0] = (out[0] + 2 * out[1] + out[2]) >> 2;
  };
  if (WAY >= MONO) {
    light_here(x0, l);
    for (int &c : l)
      c <<= 8;
  }
  for (int x = x0; x < x1;) {
    const int len = std::min(STEP, x1 - x);
    const float q_end = pl[0].at(x + len + .5f, fy);
    w = 1 / (q_end > 1e-7f ? q_end : 1e-7f);
    uq += pl[1].dx * len, vq += pl[2].dx * len;
    const float per = len == STEP ? 1.0f / STEP : 1.0f / len, fu1 = uq * w, fv1 = vq * w;
    const int32_t du = (int32_t)((fu1 - fu) * per * su), dv = (int32_t)((fv1 - fv) * per * sv);
    if (WAY >= MONO) {
      if (p.lm)
        luq += pl[3].dx * len, lvq += pl[4].dx * len;
      int e[3];
      light_here(x + len, e);
      for (int i = 0; i < (WAY == MONO ? 1 : 3); i++)
        dl[i] = len == STEP ? ((e[i] << 8) - l[i]) >> 4 : ((e[i] << 8) - l[i]) / len;
    }
    for (const int end = x + len; x < end; x++, q += dq) {
      if (!p.depth || q >= depth[x]) {
        const unsigned t = p.tex[((unsigned)v >> 16 & mv) << p.tw | ((unsigned)u >> 16 & mu)];
        unsigned r, g, b, a = 32;
        if (p.a4444) {
          r = t >> 7 & 30, g = t >> 3 & 30, b = t << 1 & 30, a = (t >> 12) * 34 >> 4;
        } else {
          r = t >> 10 & 31, g = t >> 5 & 31, b = t & 31;
          if (p.key && !(t & 0x8000))
            a = 0;
        }
        if (a) {
          if (WAY == MONO)
            r = r * (l[0] >> 8) >> 8, g = g * (l[0] >> 7) >> 8, b = b * (l[0] >> 8) >> 8;
          else if (WAY == RGB)
            r = r * (l[0] >> 8) >> 8, g = g * (l[1] >> 7) >> 8, b = b * (l[2] >> 8) >> 8;
          else
            g <<= 1;
          const unsigned c = r << 11 | g << 5 | b;
          if (SOLID && !p.a4444) {
            color[x] = c;
            depth[x] = q;
          } else
            color[x] = blend(c, color[x], a * p.alpha >> 8);
          n.written++;
        }
      }
      u = (int32_t)((uint32_t)u + du), v = (int32_t)((uint32_t)v + dv);
      if (WAY >= MONO)
        l[0] += dl[0];
      if (WAY == RGB)
        l[1] += dl[1], l[2] += dl[2];
    }
    fu = fu1, fv = fv1;
    u = (int32_t)((fu - (float)(int)fu) * su), v = (int32_t)((fv - (float)(int)fv) * sv);
  }
}

template <int WAY> void poly_in_band(const List &list, const Poly &p, int y0, Counts &n) {
  const D3DrawVert *v = list.vert + p.first;
  int16_t left[BAND], right[BAND];
  const int from = std::max((int)p.top, y0), to = std::min((int)p.bottom, y0 + BAND);
  for (int y = from; y < to; y++)
    left[y - y0] = W, right[y - y0] = 0;
  for (int i = 0; i < p.nv; i++) {
    const D3DrawVert *a = &v[i], *b = &v[i + 1 == p.nv ? 0 : i + 1];
    if (a->y > b->y)
      std::swap(a, b);
    // a line belongs to the edge when its middle is in a.y <= middle < b.y
    const int ya = std::max(from, (int)ceilf(a->y - .5f)), yb = std::min(to, (int)ceilf(b->y - .5f));
    if (ya >= yb)
      continue;
    const float slope = (b->x - a->x) / (b->y - a->y);
    float x = a->x + (ya + .5f - a->y) * slope + .5f;
    for (int y = ya; y < yb; y++, x += slope) {
      const int xi = x <= 0 ? 0 : x >= W ? W : (int)x;
      left[y - y0] = std::min<int>(left[y - y0], xi);
      right[y - y0] = std::max<int>(right[y - y0], xi);
    }
  }
  // Planes from the largest triangle of the fan
  int best = 1;
  float area = 0;
  for (int i = 1; i + 1 < p.nv; i++) {
    const float s = (v[i].x - v[0].x) * (v[i + 1].y - v[0].y) - (v[i + 1].x - v[0].x) * (v[i].y - v[0].y);
    if (fabsf(s) > fabsf(area))
      area = s, best = i;
  }
  if (fabsf(area) < 1e-3f)
    return;
  const D3DrawVert &A = v[0], &B = v[best], &C = v[best + 1];
  const float k = 1 / area, bx = B.x - A.x, by = B.y - A.y, cx = C.x - A.x, cy = C.y - A.y;
  const auto plane = [&](float a, float b, float c) {
    Plane r;
    b -= a, c -= a;
    r.dx = (b * cy - c * by) * k, r.dy = (c * bx - b * cx) * k;
    r.c = a - r.dx * A.x - r.dy * A.y;
    return r;
  };
  D3_NOINIT Plane pl[5];
  D3_NOINIT Plane light[3];
  pl[0] = plane(A.q, B.q, C.q);
  unsigned flat = 0;
  if (WAY == FLAT || !p.tex) {
    flat = (unsigned)(clamp01(A.r) * 31) << 11 | (unsigned)(clamp01(A.g) * 63) << 5 | (unsigned)(clamp01(A.b) * 31);
  } else {
    pl[1] = plane(A.u * A.q, B.u * B.q, C.u * C.q), pl[2] = plane(A.v * A.q, B.v * B.q, C.v * C.q);
    if (WAY >= MONO) {
      if (p.lm)
        pl[3] = plane(A.lu * A.q, B.lu * B.q, C.lu * C.q), pl[4] = plane(A.lv * A.q, B.lv * B.q, C.lv * C.q);
      else
        light[0] = plane(A.r, B.r, C.r), light[1] = plane(A.g, B.g, C.g), light[2] = plane(A.b, B.b, C.b);
    }
  }
  for (int y = from; y < to; y++) {
    const int x0 = left[y - y0], x1 = right[y - y0];
    if (x0 >= x1)
      continue;
    n.spans++;
    n.tested += x1 - x0;
    uint16_t *color = band_color + (y - y0) * W;
    float *depth = band_depth + (y - y0) * W;
    if (p.alpha >= 250)
      p.tex ? span<WAY, true>(p, pl, light, flat, y, x0, x1, color, depth, n)
            : span<FLAT, true>(p, pl, light, flat, y, x0, x1, color, depth, n);
    else
      p.tex ? span<WAY, false>(p, pl, light, flat, y, x0, x1, color, depth, n)
            : span<FLAT, false>(p, pl, light, flat, y, x0, x1, color, depth, n);
  }
}

template <int WAY> int64_t draw(const List &list, Counts &n, int64_t &copy) {
  const int64_t start = d3_host_us();
  copy = 0;
  n = {};
  for (int y0 = 0; y0 < H; y0 += BAND) {
    memset(band_color, 0, W * BAND * sizeof(uint16_t));
    memset(band_depth, 0, W * BAND * sizeof(float));
    for (int i = 0; i < list.polys; i++)
      if (list.poly[i].top < y0 + BAND && list.poly[i].bottom > y0)
        poly_in_band<WAY>(list, list.poly[i], y0, n);
    const int64_t c = d3_host_us();
    memcpy(picture + y0 * W, band_color, W * BAND * sizeof(uint16_t));
    copy += d3_host_us() - c;
  }
  return d3_host_us() - start;
}

// ---- the new renderer ----
RList soft[2];
RBand bands[2];
int soft_w = W, soft_h = H;
int screen_w = W, screen_h = H; // what the engine draws for: the picture's size, or it is scaled to that
int *soft_next; // the band that nobody has taken yet; both cores count it, so in internal memory
bool soft_running;
int64_t soft_us[2];
const RList *soft_job;
uint16_t *pictures[3]; // one is drawn, one may wait for the panel, one may be read by it
uint64_t soft_ticks;

#ifdef D3_PLAY
int window[4] = {0, 0, W, H}; // in the engine's pixels
void window_to(RList &l) {
  const auto at = [](float f, int most) { return std::max(0, std::min(most, (int)(f + .5f))); };
  const float sx = soft_w / (float)screen_w, sy = soft_h / (float)screen_h;
  l.x0 = at(window[0] * sx, soft_w), l.x1 = at((window[0] + window[2]) * sx, soft_w);
  l.y0 = at(window[1] * sy, soft_h), l.y1 = at((window[1] + window[3]) * sy, soft_h);
}
#endif
void empty(RList &l) {
  l.polys = l.edges = l.lost = 0;
#ifdef D3_PLAY
  l.pass = l.pass_start = 0, l.flat = false;
  window_to(l);
#endif
}


void soft_bands(int core) {
  const int64_t start = d3_host_us();
  const int all = (soft_h + R_LINES - 1) / R_LINES;
  for (int i; (i = __atomic_fetch_add(soft_next, 1, __ATOMIC_ACQ_REL)) < all;) {
    RBand &b = bands[core];
    const int y0 = i * R_LINES;
    if (core) // the sound before the picture: the game may wait for it
      d3_mix_help();
    r_band(*soft_job, b, y0, soft_w, soft_h);
    r_copy(picture + y0 * soft_w, b.color, soft_w * std::min(+R_LINES, soft_h - y0));
  }
  if (core)
    d3_mix_help();
  soft_us[core] = d3_host_us() - start;
}
void soft_other(void *) { soft_bands(1); }

void pixels_go(const uint16_t *pixels);
bool soft_start() {
  const auto number = [](const char *name, int most) {
    const char *s = getenv(name);
    return s ? std::max(16, std::min(most, atoi(s))) : most;
  };
  soft_w = number("D3_DRAW_W", W) & ~15, soft_h = number("D3_DRAW_H", H);
  for (RList &l : soft) {
    l.poly = (RPoly *)malloc(R_MAX_POLYS * sizeof(RPoly));
    l.rows = (RRows *)malloc(R_MAX_POLYS * sizeof(RRows));
    l.edge = (REdge *)malloc(R_MAX_VERTS * sizeof(REdge));
    if (!l.poly || !l.rows || !l.edge)
      return false;
  }
  if (!(soft_next = (int *)d3_host_fast_memory(sizeof *soft_next)))
    return false;
  for (RBand &b : bands) {
    b.color = (uint16_t *)d3_host_fast_memory(soft_w * R_BAND * sizeof(uint16_t));
    b.depth = (int32_t *)d3_host_fast_memory(soft_w * R_BAND * sizeof(int32_t));
    b.bare = (uint16_t *)d3_host_fast_memory(soft_w / 16 * R_BAND * sizeof(uint16_t));
    if (!b.color || !b.depth || !b.bare)
      return false;
  }
#ifdef D3_PLAY
  if (!d3_host_panel_sizes(pictures, 3, soft_w, soft_h, MENU_W, MENU_H, true))
    return false;
#else
  if (!d3_host_panel(pictures, 3, soft_w, soft_h, getenv("D3_SHOW") && atoi(getenv("D3_SHOW"))))
    return false;
#endif
  picture = pictures[0];
#ifdef D3_PLAY
  const int w = screen_w, h = screen_h; // set before there was anything to draw with
  screen_w = W, screen_h = H;
  way = 5;
  empty(soft[0]), empty(soft[1]);
  d3_draw_size(w, h);
#endif
  char line[100];
  snprintf(line, sizeof line, "renderer: %d x %d, %u kB; vector rows that differ from C: %u", soft_w, soft_h,
           (unsigned)(2 * (R_MAX_POLYS * (sizeof(RPoly) + sizeof(RRows)) + R_MAX_VERTS * sizeof(REdge)) / 1000), r_test_vectors(picture));
  d3_host_log(line);
  Bitmap_before_free = pixels_go;
  return true;
}

// Waits for the picture before, if there is one, and helps with it
int64_t soft_finish() {
  if (!soft_running)
    return 0;
  soft_bands(0);
  const int64_t c = d3_host_us();
  d3_host_other_core_wait();
  soft_running = false;
  return d3_host_us() - c;
}

// Pixels go: core 1 may read them for the picture before, and the list that is being made may ask for them
void pixels_go(const uint16_t *pixels) {
  soft_finish();
  RList &l = soft[filling];
  if (pixels)
    for (int i = 0; i < l.polys; i++) {
      if (l.poly[i].tex == pixels)
        l.poly[i].tex = nullptr;
      if (l.poly[i].lm == pixels)
        l.poly[i].lm = nullptr;
    }
}

#ifdef D3_PLAY
bool fps_on, first_picture;
void fps() {
  static int64_t from;
  static int n, value;
  const int64_t now = d3_host_us();
  n++;
  if (now - from >= 1000000)
    value = (int)((n * 10000000ll + (now - from) / 2) / (now - from)), n = 0, from = now; // in tenths
  if (!fps_on)
    return;
  static const uint16_t font[10] = {0x7b6f, 0x2c97, 0x73e7, 0x73cf, 0x5bc9, 0x79cf, 0x79ef, 0x7249, 0x7bef, 0x7bcf}; // 3 x 5
  const int digits[3] = {value / 100 % 10, value / 10 % 10, value % 10};
  constexpr int S = 2;
  for (int d = 0; d < 3; d++)
    for (int y = 0; y < 5 * S; y++)
      for (int x = 0; x < 3 * S; x++)
        picture[(4 + y) * soft_w + 4 + d * 4 * S + (d == 2 ? 2 * S : 0) + x] =
            font[digits[d]] >> (14 - y / S * 3 - x / S) & 1 ? 0xffe0 : 0;
  for (int y = 4 * S; y < 5 * S; y++)
    for (int x = 0; x < S; x++)
      picture[(4 + y) * soft_w + 4 + 8 * S + x] = 0xffe0;
}
#endif

void soft_show() {
#ifdef D3_PLAY
  fps();
  d3_host_progress(); // a loading screen shows pictures for seconds without a read or a look at the keys
  d3_host_show_sized(picture, soft_w, soft_h);
  if (soft_w == MENU_W) { // there is memory for one only
    while (d3_host_picture_busy(picture))
      d3_host_sleep_ms(1);
    return;
  }
#else
  d3_host_show(picture);
#endif
  while (d3_host_picture_busy(picture)) { // three pictures: the next or the one after it is free
    static int now;
    picture = pictures[now = (now + 1) % 3];
  }
}

void soft_flip() {
  static int frame;
  static const int stride = getenv("D3_DRAW_PICS") ? atoi(getenv("D3_DRAW_PICS")) : 0;
  RList &l = soft[filling];
  const bool alone = way == 6 || (way == 7 && frame / 50 % 2);
  const int64_t waited = soft_finish();
  static bool alone_before;
  FILE *f = scout_log_file();
  // The picture of the frame before, when both cores drew it: microseconds of the first and of the second core, waiting
  const int64_t us0 = soft_us[0], us1 = soft_us[1];
  if (way != 6 && stride && frame && frame % stride == 1 && !alone_before)
    d3_host_picture(picture, soft_w, soft_h, frame - 1);
  static int64_t flip_before;
  const int64_t now = d3_host_us();
  const int wall = flip_before ? (int)(now - flip_before) : 0;
  flip_before = now;
#ifdef D3_PLAY
  if (first_picture)
    first_picture = false; // nothing of this size was drawn before
  else
#endif
  if (frame && !alone_before && way != 6)
    soft_show();
  soft_us[0] = soft_us[1] = 0;
  *soft_next = 0;
  soft_job = &l;
  const uint32_t t0 = d3_ticks();
  if (alone) {
    soft_bands(0);
    if (stride && frame % stride == 0)
      d3_host_picture(picture, soft_w, soft_h, frame);
    soft_show();
  }
  const uint32_t t1 = d3_ticks();
  if (f) {
    fprintf(f, "Q %d polys %d edges %d lost %d add %u | %s %d %d %d wall %d mix %u", frame, l.polys, l.edges, l.lost,
            (unsigned)(soft_ticks / d3_ticks_per_us()), alone ? "alone" : "both", alone ? (int)soft_us[0] : (int)us0,
            alone ? 0 : (int)us1, (int)waited, wall, (unsigned)d3_mix_us());
#ifndef __riscv
    const RCounts &a = bands[0].n, &b = bands[1].n;
    fprintf(f, " | visible %u hidden %u keyed %u blended %u spans %u pieces %u bandpolys %u ki %u", a.visible + b.visible,
            a.hidden + b.hidden, a.keyed + b.keyed, a.blended + b.blended, a.spans + b.spans, a.pieces + b.pieces, a.polys + b.polys,
            (unsigned)(t1 - t0) / 1000);
    bands[0].n = bands[1].n = {};
#endif
    fprintf(f, "\n");
  }
#ifndef __riscv
  static const long dump = getenv("D3_DRAW_DUMP") ? atol(getenv("D3_DRAW_DUMP")) : -1;
  if (f && frame == dump)
    for (int i = 0; i < l.polys; i++) {
      const RPoly &p = l.poly[i];
      fprintf(f, "D %d kind %d alpha %d a4444 %d depth %d lm %d tex %p size %d %d levels %d rows %d %d corners %d\n", i, p.kind,
              p.alpha, p.a4444, p.depth, p.lm != nullptr, (const void *)p.tex, p.tex ? 1 << p.us : 0, p.tex ? 1 << p.vs : 0,
              p.levels, l.rows[i].top, l.rows[i].bottom, p.nv);
    }
#endif
  (void)t0, (void)t1;
  if (!alone) {
    d3_host_other_core_start(soft_other, nullptr);
    soft_running = true;
    filling ^= 1;
  }
  alone_before = alone;
  empty(soft[filling]);
  soft_ticks = 0;
  frame++;
}

void on_other_core(void *list) { other_us = draw<RGB>(*(List *)list, counts, copy_us); }
} // namespace

#ifdef D3_PLAY
void d3_draw_window(int x, int y, int w, int h) {
  window[0] = x, window[1] = y, window[2] = w, window[3] = h;
  window_to(soft[filling]);
}
void d3_draw_clear_depth() {
  if (way >= 5)
    r_pass(soft[filling]);
}
void d3_draw_grab(uint16_t *to, int w, int h) {
  if (way < 5 || !picture) { // a test without drawing
    memset(to, 0, w * h * 2);
    return;
  }
  soft_finish();
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const unsigned p = picture[y * soft_h / h * soft_w + x * soft_w / w];
      *to++ = 0x8000 | (p >> 1 & 0x7fe0) | (p & 31);
    }
}
void d3_draw_fps_toggle() { fps_on = !fps_on; }

// In flight the engine draws for 400 x 240. Its menus are made for 640 x 480 and their letters cannot be read at less:
// they get a picture of that size, which the panel shows without scaling.
void d3_draw_size(int w, int h) {
  if (way < 5) {
    screen_w = w, screen_h = h;
    return;
  }
  if (w == screen_w && h == screen_h)
    return;
  soft_finish();
  for (const uint16_t *p : pictures)
    while (d3_host_picture_busy(p))
      d3_host_sleep_ms(1);
  screen_w = w, screen_h = h;
  const bool menu = w > W || h > H;
  soft_w = menu ? MENU_W : W, soft_h = menu ? MENU_H : H;
  r_lines = W * R_BAND / soft_w;
  window[0] = window[1] = 0, window[2] = w, window[3] = h;
  empty(soft[filling]); // it had half a picture of the other size
  picture = pictures[0];
  first_picture = true;
}
#endif

// The buffers, before the stores take what memory is left
void d3_draw_prepare() {
  if (way >= 0)
    return;
  way = getenv("D3_DRAW") ? atoi(getenv("D3_DRAW")) : 0;
  if (way >= 5) {
    if (!soft_start()) {
      d3_host_log("draw test: no memory");
      way = 0;
    }
  } else if (way) {
    for (int i = 0; i < (way > 1 ? 2 : 1); i++)
      lists[i] = {(Poly *)malloc(MAX_POLYS * sizeof(Poly)), (D3DrawVert *)malloc(MAX_VERTS * sizeof(D3DrawVert)), 0, 0, 0};
    picture = (uint16_t *)malloc(W * H * 2);
    band_color = (uint16_t *)d3_host_fast_memory(W * BAND * sizeof(uint16_t));
    band_depth = (float *)d3_host_fast_memory(W * BAND * sizeof(float));
    if (!lists[0].poly || !lists[0].vert || (way > 1 && (!lists[1].poly || !lists[1].vert)) || !picture || !band_color ||
        !band_depth) {
      d3_host_log("draw test: no memory");
      way = 0;
    }
  }
}

bool d3_draw_on() {
  static int skip = getenv("D3_DRAW_FROM") ? atoi(getenv("D3_DRAW_FROM")) : 0;
  if (skip > 0) { // asked for each polygon and once by the flip
    if (d3_game_frame() < skip)
      return false;
    skip = 0;
  }
  d3_draw_prepare();
  return way > 0;
}

#ifndef __riscv
// D3_DRAW_CAPTURE=n: every n-th frame's polygons as they come in, with their textures, to frame<n>.cap for tools/rv/run.sh
#include <map>
#include <string>
#include <vector>
#include "d3_host.h"
static std::vector<uint8_t> cap_faces, cap_blob;
static std::map<const void *, uint32_t> cap_at;
static int cap_polys, cap_frame;
static uint32_t cap_data(const uint16_t *t, size_t bytes) {
  if (!t)
    return 0;
  const auto [i, fresh] = cap_at.insert({t, cap_blob.size() + 16});
  if (fresh)
    cap_blob.insert(cap_blob.end(), (const uint8_t *)t, (const uint8_t *)t + bytes), cap_blob.resize((cap_blob.size() + 127) & ~127);
  return i->second;
}
static void capture(const D3DrawVert *v, int nv, D3DrawFace f) {
  size_t bytes = 0;
  for (int i = 0; i < std::max(1, f.levels); i++)
    bytes += (f.tw >> i) * (f.th >> i) * 2;
  f.tex = (const uint16_t *)(uintptr_t)cap_data(f.tex, bytes);
  f.lm = (const uint16_t *)(uintptr_t)cap_data(f.lm, f.lw * f.lw * 2);
  cap_faces.insert(cap_faces.end(), (uint8_t *)&nv, (uint8_t *)(&nv + 1));
  cap_faces.insert(cap_faces.end(), (uint8_t *)&f, (uint8_t *)(&f + 1));
  cap_faces.insert(cap_faces.end(), (const uint8_t *)v, (const uint8_t *)(v + nv));
  cap_polys++;
}
static void capture_flip(int every) {
  if (cap_frame % every == 0) {
    FILE *f = fopen((std::string(d3_host_dir()) + "/frame" + std::to_string(cap_frame) + ".cap").c_str(), "wb");
    const uint32_t head[4] = {(uint32_t)cap_polys, (uint32_t)cap_blob.size(), 0, 0};
    fwrite(head, 4, 4, f), fwrite(cap_blob.data(), 1, cap_blob.size(), f), fwrite(cap_faces.data(), 1, cap_faces.size(), f);
    fclose(f);
  }
  cap_faces.clear(), cap_blob.clear(), cap_at.clear(), cap_polys = 0, cap_frame++;
}
static int cap_step() { static const int n = getenv("D3_DRAW_CAPTURE") ? atoi(getenv("D3_DRAW_CAPTURE")) : 0; return n; }
#endif

bool d3_draw_alone() { return way >= 5; }

void d3_draw_polygon(const D3DrawVert *v, int nv, const D3DrawFace &f) {
#ifndef __riscv
  if (cap_step() && cap_frame % cap_step() == 0)
    capture(v, nv, f);
#endif
  const uint32_t start = d3_ticks();
  List &l = lists[filling];
  // near plane, at half a unit: the only one that a division needs
  D3_NOINIT D3DrawVert in[104];
  int n = 0;
  const float far_q = 2;
  if (nv > 100)
    nv = 100;
  for (int i = 0; i < nv; i++) {
    const D3DrawVert &a = v[i], &b = v[i + 1 == nv ? 0 : i + 1]; // here q is the depth w and x, y are clip coordinates
    const bool ia = a.q >= 1 / far_q, ib = b.q >= 1 / far_q;
    if (ia)
      in[n++] = a;
    if (ia != ib && n < 103) {
      const float t = (1 / far_q - a.q) / (b.q - a.q);
      const float *fa = &a.x, *fb = &b.x;
      float *o = &in[n++].x;
      for (unsigned k = 0; k < sizeof(D3DrawVert) / sizeof(float); k++)
        o[k] = fa[k] + (fb[k] - fa[k]) * t;
    }
  }
  if (way >= 5) {
    const float sx = soft_w / (float)screen_w, sy = soft_h / (float)screen_h;
    for (int i = 0; i < n; i++) {
      const float q = 1 / in[i].q;
      if (f.world)
        in[i].x = (in[i].x * q + 1) * f.half_w, in[i].y = (1 - in[i].y * q) * f.half_h;
#ifdef D3_PLAY
      if (f.world)
        in[i].x += f.left, in[i].y += f.top;
#endif
      in[i].x *= sx, in[i].y *= sy, in[i].q = q;
    }
    if (n >= 3)
      r_add(soft[filling], in, n, f, soft_w, soft_h);
    soft_ticks += (uint32_t)(d3_ticks() - start);
    return;
  }
  if (n >= 3) {
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (int i = 0; i < n; i++) {
      const float q = 1 / in[i].q;
      if (f.world) {
        in[i].x = (in[i].x * q + 1) * f.half_w;
        in[i].y = (1 - in[i].y * q) * f.half_h;
      }
      in[i].q = q;
      x0 = std::min(x0, in[i].x), x1 = std::max(x1, in[i].x), y0 = std::min(y0, in[i].y), y1 = std::max(y1, in[i].y);
    }
    if (x1 > 0 && x0 < W && y1 > 0 && y0 < H) {
      if (l.polys >= MAX_POLYS || l.verts + n > MAX_VERTS) {
        l.lost++;
      } else {
        memcpy(l.vert + l.verts, in, n * sizeof *in);
        l.poly[l.polys++] = {f.tex, f.lm, (uint32_t)l.verts, (uint8_t)n, (uint8_t)log2of(f.tw), (uint8_t)log2of(f.th),
                             (uint8_t)log2of(f.lw), (uint8_t)(clamp01(f.alpha) * 255), f.key, f.a4444, f.world,
                             (int16_t)std::max(0.f, floorf(y0)), (int16_t)std::min((float)H, ceilf(y1) + 1)};
        l.verts += n;
      }
    }
  }
  setup_ticks += (uint32_t)(d3_ticks() - start);
}

void d3_draw_flip() {
#ifndef __riscv
  if (cap_step())
    capture_flip(cap_step());
#endif
  if (way >= 5) {
    const int old = d3_part(P_RENDER);
    soft_flip();
    d3_part(old);
    return;
  }
  static int frame;
  static const int stride = getenv("D3_DRAW_PICS") ? atoi(getenv("D3_DRAW_PICS")) : 0;
  const int part = d3_part(P_RENDER);
  List &l = lists[filling];
  int64_t waited = 0;
  static bool alone_before;
  const bool alone = way == 3 || (way == 4 && frame / 50 % 2);
  if (way == 1) {
    int64_t c;
    last_us[FLAT] = draw<FLAT>(l, counts, c);
    const uint32_t flat_written = counts.written;
    last_us[TEX] = draw<TEX>(l, counts, c);
    last_us[MONO] = draw<MONO>(l, counts, c);
    last_us[RGB] = draw<RGB>(l, counts, copy_us);
    (void)flat_written;
  } else {
    const int64_t c = d3_host_us();
    if (other_busy)
      d3_host_other_core_wait();
    waited = d3_host_us() - c;
    last_us[RGB] = other_us; // of the frame before
  }
  if (FILE *f = scout_log_file()) // microseconds: setup, four ways, copy (in each way), waiting for the other core
    fprintf(f, "R %d polys %d verts %d lost %d spans %u tested %u written %u us %d | %d %d %d %d | %d %d %s\n", frame, l.polys,
            l.verts, l.lost, (unsigned)counts.spans, (unsigned)counts.tested, (unsigned)counts.written, (int)(setup_ticks / d3_ticks_per_us()),
            (int)last_us[FLAT], (int)last_us[TEX], (int)last_us[MONO], (int)last_us[RGB], (int)copy_us, (int)waited, way == 1 ? "all" : alone_before ? "alone" : "both");
  alone_before = alone;
  if (stride && frame % stride == 0)
    d3_host_picture(picture, W, H, frame);
  if (way > 1) {
    // Textures that the engine drops meanwhile are read all the same: wrong pixels, right cost
    d3_host_other_core_start(on_other_core, &l);
    other_busy = true;
    if (alone)
      d3_host_other_core_wait(), other_busy = false;
    filling ^= 1;
  }
  lists[filling].polys = lists[filling].verts = lists[filling].lost = 0;
  setup_ticks = 0;
  frame++;
  d3_part(part);
}
