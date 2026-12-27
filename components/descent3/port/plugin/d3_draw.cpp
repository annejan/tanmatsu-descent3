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
// frames. D3_DRAW_FROM=n: only from game frame n, to pass over the opening film. tools/badgedraw.py reads the result.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "d3_draw.h"
#include "d3_host.h"
#include "d3_parts.h"
#include "noinit.h"
#include "scout.h"

FILE *scout_log_file();

namespace {
constexpr int W = 400, H = 240, BAND = 24, STEP = 16;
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

void on_other_core(void *list) { other_us = draw<RGB>(*(List *)list, counts, copy_us); }
} // namespace

bool d3_draw_on() {
  static int skip = getenv("D3_DRAW_FROM") ? atoi(getenv("D3_DRAW_FROM")) : 0;
  if (skip > 0) { // asked for each polygon and once by the flip
    if (d3_game_frame() < skip)
      return false;
    skip = 0;
  }
  if (way < 0) {
    way = getenv("D3_DRAW") ? atoi(getenv("D3_DRAW")) : 0;
    if (way) {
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
  return way > 0;
}

void d3_draw_polygon(const D3DrawVert *v, int nv, const D3DrawFace &f) {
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
