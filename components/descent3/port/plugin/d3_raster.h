// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The software renderer: the polygons of one picture in a list, drawn in bands of lines that both cores take in turn.
// It knows nothing of the engine, so tools/rv/ runs the same file in a simulator of the badge's processor.
#pragma once
#include <stdint.h>

#include "d3_draw.h"

constexpr int R_MAX_W = 400, R_MAX_H = 240, R_BAND = 12;
#ifdef D3_PLAY // the menus are 640 x 480: bands of fewer lines in the same memory
extern int r_lines; // of a band, R_BAND at most
#define R_LINES r_lines
#else
#define R_LINES R_BAND
#endif
constexpr int R_MAX_POLYS = 2600, R_MAX_VERTS = 10000;

struct RPlane { // value at (x, y) of something that is linear on the screen
  float dx, dy, c;
  float at(float x, float y) const { return c + dx * x + dy * y; }
};
enum { R_SOLID, R_KEY, R_BLEND };
struct RPoly {
  const uint16_t *tex, *lm;
  uint16_t first, flat;       // corner, colour without a texture
  uint8_t nv, kind, alpha;    // alpha: 0 to 255
  uint8_t us, vs, lw, levels; // log2 of the sizes, number of mip levels
  bool a4444, depth, holes;   // holes: a texel of 1555 without its top bit is not drawn
  RPlane q, u, v; // 1/w, u/w, v/w
  RPlane l[3];    // with a lightmap its u/w and v/w, else red, green, blue
#ifdef D3_PLAY
  int32_t base;   // of the depth: that of its pass
  int16_t x0, x1; // columns of its window
#endif
};
struct REdge { // from a corner to the next: x at the middle of a line
  float x, y, slope;
};
struct RRows {
  int16_t top, bottom;
};
struct RList {
  RPoly *poly;
  RRows *rows;
  REdge *edge;
  int polys, edges, lost;
#ifdef D3_PLAY
  // Where the engine clears the depth between two worlds (the cockpit over the level, a small view, the automap), the
  // new one gets the next range of the same depth buffer: it hides all before it, and what it hides is never drawn.
  int pass, pass_start; // the pass, and its first face
  bool flat;            // it has flat faces
  int x0, y0, x1, y1;   // the window for faces of a world
#endif
};
void r_pass(RList &list); // the depth is cleared here
struct RCounts {
  uint32_t visible, hidden, keyed, blended, spans, pieces, polys;
};
struct RBand {
  uint16_t *color;
  int32_t *depth;
  uint16_t *bare; // a bit a pixel, 16 in a word: no solid face yet
  RCounts n;
};

// v: x and y in pixels of the picture, q = 1/w, the rest as it is. All corners in front of the eye.
void r_add(RList &list, const D3DrawVert *v, int nv, const D3DrawFace &face, int w, int h);
void r_copy(uint16_t *to, const uint16_t *from, unsigned pixels); // a band into the picture
void r_band(const RList &list, RBand &band, int y0, int w, int h);
// On the badge: how many of 16,000 rows differ between the vector code and C; if any does, C draws.
// some: 32 kB to read as a texture.
unsigned r_test_vectors(const void *some);
