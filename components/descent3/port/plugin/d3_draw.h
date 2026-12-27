// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
// The drawing test, see d3_draw.cpp
#pragma once
#include <stdint.h>

struct D3DrawVert { // only floats: the clipper mixes them
  float x, y, q;    // from the null renderer: clip coordinates and w. In the list: pixels and 1/w
  float u, v, lu, lv, r, g, b;
};
struct D3DrawFace {
  const uint16_t *tex, *lm; // null: none
  int tw, th, lw, levels; // levels: of the texture, 1 without smaller ones
  float alpha;
  bool key, a4444;
  bool world; // else flat on the screen, in pixels
  float half_w, half_h;
#ifdef D3_PLAY
  float left, top; // of the window
#endif
};
bool d3_draw_on();
void d3_draw_prepare(); // takes the memory that drawing needs
bool d3_draw_alone();  // the null renderer needs no transform of its own
void d3_draw_polygon(const D3DrawVert *v, int nv, const D3DrawFace &face);
void d3_draw_flip();
void d3_draw_size(int w, int h); // the play build: the screen that the engine draws for from now on
void d3_draw_window(int x, int y, int w, int h); // for the faces of a world from now on
void d3_draw_clear_depth();
void d3_draw_grab(uint16_t *to, int w, int h); // the last picture, 1555
void d3_draw_fps_toggle(); // the play build: pictures a second in the corner
