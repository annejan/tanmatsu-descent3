// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Stands in for renderer/HardwareOpenGL.cpp: draws nothing. It does the work
// that any renderer has before its first pixel, so that the time of the
// engine in front of it is measured with its true load on the memory:
//  - a texture or lightmap that is bound is made present (read from the card
//    when it was put away), and one row of it is read,
//  - every polygon goes through the full transform and the projection, and
//    is thrown away when it is behind the near plane or beside the picture.
// Filling pixels is not in it: that cost comes on top.
#include <cstring>
#include <type_traits>

#include "3d.h"
#include "HardwareInternal.h"
#include "bitmap.h"
#include "d3_draw.h"
#include "d3_mix.h"
#include "noinit.h"
#include "d3_parts.h"
#include "grdefs.h"
#include "lightmap.h"
#include "polymodel.h"
#include "log.h"
#include "NewBitmap.h"
#include "renderer.h"
#include "scout.h"

int Bump_map = 0;
int Bumpmap_ready = 0;
float Z_bias = 0.0f;
uint8_t Renderer_close_flag = 0;
renderer_type Renderer_type = RENDERER_OPENGL;
bool OpenGL_multitexture_state = false;
extern uint8_t Renderer_initted;
extern rendering_state gpu_state;
extern renderer_preferred_state gpu_preferred_state;
extern int gpu_last_frame_polys_drawn, gpu_last_frame_verts_processed, gpu_last_uploaded;
extern float gpu_Alpha_multiplier;

// Since the start; d3_main.cpp takes the differences.
D3NullStats d3_null;

static float full[4][4]; // model view times projection, vectors on the left
static float mv[4][4], proj[4][4];
static bool dirty, passthru;
static float half_w = 200, half_h = 120;
#ifdef D3_PLAY
static int left, top; // of the viewport
#endif
static volatile unsigned sink;

static void refresh() {
  for (int y = 0; y < 4; y++)
    for (int x = 0; x < 4; x++)
      full[y][x] = mv[y][0] * proj[0][x] + mv[y][1] * proj[1][x] + mv[y][2] * proj[2][x] + mv[y][3] * proj[3][x];
  dirty = false;
}

static int bound[2] = {-1, -1}; // texture and lightmap
static void lm_uv(D3DrawVert &, const PosColorUVVertex &) {}
static void lm_uv(D3DrawVert &d, const PosColorUV2Vertex &s) { d.lu = s.uv1.s, d.lv = s.uv1.t; }
static const tex_array &uv_of(const PosColorUVVertex &s) { return s.uv; }
static const tex_array &uv_of(const PosColorUV2Vertex &s) { return s.uv0; }

// Does a 1555 texture have holes? Looked at once, and again when the game has changed it. A face whose alpha type allows
// holes but whose texture has none is drawn as a solid one: that is most of a level.
static uint8_t holes[MAX_BITMAPS]; // 0: not known, 1: no, 2: yes
static bool has_holes(int handle, const uint16_t *t, int n) {
  uint8_t &h = holes[handle];
  if (!h) {
    uint16_t all = 0x8000;
    for (int i = 0; i < n; i++)
      all &= t[i];
    h = all ? 1 : 2;
  }
  return h == 2;
}

template <typename V> static void hand_over(const V *v, uint32_t nv) {
  if (dirty && !passthru)
    refresh();
  D3_NOINIT D3DrawVert d[MAX_POINTS_IN_POLY]; // 4000 bytes: clearing them for every polygon took 3 ms a picture
  for (uint32_t i = 0; i < nv; i++) {
    const float x = v[i].pos.x(), y = v[i].pos.y(), z = v[i].pos.z();
    if (passthru)
      d[i].x = x, d[i].y = y, d[i].q = 1;
    else
      d[i].x = x * full[0][0] + y * full[1][0] + z * full[2][0] + full[3][0],
      d[i].y = x * full[0][1] + y * full[1][1] + z * full[2][1] + full[3][1],
      d[i].q = x * full[0][3] + y * full[1][3] + z * full[2][3] + full[3][3];
    d[i].u = uv_of(v[i]).s, d[i].v = uv_of(v[i]).t;
    d[i].r = v[i].color.r, d[i].g = v[i].color.g, d[i].b = v[i].color.b;
    lm_uv(d[i], v[i]);
  }
  D3DrawFace f{};
  if (gpu_state.cur_texture_type != TT_FLAT && bound[0] >= 0 && (f.tex = bm_data(bound[0], 0))) {
    f.tw = bm_w(bound[0], 0), f.th = bm_h(bound[0], 0);
    f.a4444 = GameBitmaps[bound[0]].format == BITMAP_FORMAT_4444;
    f.key = !f.a4444 && gpu_state.cur_alpha_type != AT_ALWAYS &&
            (!d3_draw_alone() || has_holes(bound[0], f.tex, f.tw * f.th));
    // Down to 8 texels: a smaller level saves nothing
    if (GameBitmaps[bound[0]].flags & BF_MIPMAPPED)
      for (int s = f.tw < f.th ? f.tw : f.th; s > 8; s >>= 1)
        f.levels++;
    f.levels++;
  }
  if (std::is_same<V, PosColorUV2Vertex>::value && bound[1] >= 0 && (f.lm = lm_data(bound[1])))
    f.lw = lm_w(bound[1]);
  const int t = gpu_state.cur_alpha_type;
  f.alpha = t == AT_ALWAYS || t == AT_TEXTURE ? 1 : v[0].color.a;
  f.world = !passthru;
  f.half_w = half_w, f.half_h = half_h;
#ifdef D3_PLAY
  f.left = left, f.top = top;
#endif
  d3_draw_polygon(d, nv, f);
}

template <typename V> static void polygon(const V *v, uint32_t nv) {
  d3_null.polys++;
  d3_null.verts += nv;
  if (d3_draw_on())
    hand_over(v, nv);
  if (passthru || d3_draw_alone())
    return;
  if (dirty)
    refresh();
  unsigned all = 31;
  float area = 0, x0 = 0, y0 = 0, px = 0, py = 0;
  for (uint32_t i = 0; i < nv; i++) {
    const float x = v[i].pos.x(), y = v[i].pos.y(), z = v[i].pos.z();
    const float cx = x * full[0][0] + y * full[1][0] + z * full[2][0] + full[3][0];
    const float cy = x * full[0][1] + y * full[1][1] + z * full[2][1] + full[3][1];
    const float cz = x * full[0][2] + y * full[1][2] + z * full[2][2] + full[3][2];
    const float cw = x * full[0][3] + y * full[1][3] + z * full[2][3] + full[3][3];
    all &= (cz < -cw) | (cx < -cw) << 1 | (cx > cw) << 2 | (cy < -cw) << 3 | (cy > cw) << 4;
    if (cw > 1e-6f) {
      const float w = 1.0f / cw, sx = cx * w * half_w, sy = cy * w * half_h;
      if (i == 0)
        x0 = sx, y0 = sy;
      else
        area += (px - x0) * (sy - y0) - (sx - x0) * (py - y0);
      px = sx, py = sy;
    }
  }
  if (all)
    d3_null.outside++;
  else if (area != 0)
    d3_null.drawn++;
}

void gpu_BindTexture(int handle, int map_type, int slot) {
  static int last[2] = {-1, -1};
  const int key = handle * 2 + (map_type == MAP_TYPE_LIGHTMAP);
  bound[slot & 1] = map_type == MAP_TYPE_LIGHTMAP && !(slot & 1) ? -1 : handle;
  const bool same = last[slot & 1] == key;
  last[slot & 1] = key;
  // Asked in every bind, as the PC runs do: it also says "used in this frame".
  uint16_t *data;
  int w;
  if (map_type == MAP_TYPE_LIGHTMAP) {
    if (handle < 0)
      return;
    data = lm_data(handle);
    w = lm_w(handle);
    GameLightmaps[handle].flags &= ~(LF_CHANGED | LF_BRAND_NEW | LF_LIMITS);
  } else {
    data = bm_data(handle, 0);
    w = bm_w(handle, 0);
    if (GameBitmaps[handle].flags & (BF_CHANGED | BF_BRAND_NEW))
      holes[handle] = 0;
    GameBitmaps[handle].flags &= ~(BF_CHANGED | BF_BRAND_NEW);
  }
#ifdef D3_PLAY
  static int reads;
  if (const int now = Lightmap_store_pageins + Model_store_pageins; now != reads) {
    reads = now;
    d3_mix_more();
  }
#endif
  if (same || !data)
    return;
  d3_null.binds++;
  unsigned s = 0;
  for (int i = 0; i < w; i += 16)
    s += data[i];
  sink = s;
}

void gpu_RenderPolygon(PosColorUVVertex *v, uint32_t nv) { polygon(v, nv); }
void gpu_RenderPolygonUV2(PosColorUV2Vertex *v, uint32_t nv) { polygon(v, nv); }
void gpu_SetMultitextureBlendMode(bool state) { OpenGL_multitexture_state = state; }
void gpu_DrawFlatPolygon3D(g3Point **p, int nv) {
  gpu_SetMultitextureBlendMode(false);
  D3_NOINIT PosColorUVVertex v[MAX_POINTS_IN_POLY];
  for (int i = 0; i < nv; i++) {
    v[i].pos = p[i]->p3_vecPreRot;
    v[i].uv = {};
    v[i].color = DeterminePointColor(p[i], true, false, true);
  }
  gpu_RenderPolygon(v, nv);
}

static void defaults() {
  gpu_state.cur_color = 0x00FFFFFF;
  gpu_state.cur_zbuffer_state = -1;
  gpu_state.cur_texture_quality = -1;
  gpu_state.cur_light_state = LS_GOURAUD;
  gpu_state.cur_color_model = CM_MONO;
  gpu_state.cur_bilinear_state = -1;
  gpu_state.cur_alpha_type = AT_TEXTURE;
  rend_SetAlphaType(AT_ALWAYS);
  rend_SetAlphaValue(255);
  rend_SetFiltering(1);
  rend_SetLighting(LS_NONE);
  rend_SetTextureType(TT_FLAT);
  rend_SetColorModel(CM_RGB);
  rend_SetZBufferState(1);
  OpenGL_multitexture_state = false;
}

int rend_Init(renderer_type state, oeApplication *, renderer_preferred_state *pref) {
  if (pref)
    gpu_preferred_state = *pref;
  Renderer_type = state;
  Renderer_initted = 1;
  gpu_state.screen_width = gpu_preferred_state.width;
  gpu_state.screen_height = gpu_preferred_state.height;
#ifdef D3_PLAY
  d3_draw_size(gpu_state.screen_width, gpu_state.screen_height);
#endif
  defaults();
  g3_ForceTransformRefresh();
  gpu_state.initted = 1;
  LOG_INFO.printf("Null renderer, %d x %d", gpu_state.screen_width, gpu_state.screen_height);
  return 1;
}
int rend_ReInit() { return rend_Init(Renderer_type, nullptr, &gpu_preferred_state); }
void rend_Close() { Renderer_initted = 0; }
int rend_InitOpenGLWindow(oeApplication *app, renderer_preferred_state *p) { return rend_Init(RENDERER_OPENGL, app, p); }
void rend_CloseOpenGLWindow() {}
bool rend_InitWindowMode() { return true; }
void rend_SetFullScreen(bool) {}
void rend_SetGammaValue(float val) { gpu_preferred_state.gamma = val; }
void rend_SetMipState(int8_t) {}
void rend_SetRendererType(renderer_type state) { Renderer_type = state; }

void rend_SetFlatColor(ddgr_color color) { gpu_state.cur_color = color; }
void rend_SetFogState(int8_t) {}
void rend_SetFogBorders(float, float) {}
void rend_SetFogColor(ddgr_color) {}
void rend_SetLighting(light_state state) { gpu_state.cur_light_state = state == LS_PHONG ? LS_GOURAUD : state; }
void rend_SetColorModel(color_model state) { gpu_state.cur_color_model = state; }
void rend_SetTextureType(texture_type state) {
  if (state == gpu_state.cur_texture_type)
    return;
  gpu_state.cur_texture_quality = state == TT_FLAT ? 0 : 2;
  gpu_state.cur_texture_type = state;
}
void rend_SetZBufferState(int8_t state) { gpu_state.cur_zbuffer_state = state; }
void rend_SetZBufferWriteMask(int) {}
void rend_SetCoplanarPolygonOffset(float) {}
void rend_SetAlphaType(int8_t atype) {
  if (atype == gpu_state.cur_alpha_type)
    return;
  if (atype == AT_ALWAYS || atype == AT_TEXTURE)
    rend_SetAlphaValue(255);
  gpu_state.cur_alpha_type = atype;
  gpu_Alpha_multiplier = rend_GetAlphaMultiplier();
}

void rend_StartFrame(int x1, int y1, int x2, int y2, int clear) {
#ifdef D3_PLAY
  if (clear & RF_CLEAR_ZBUFFER)
    d3_draw_clear_depth();
#else
  (void)clear;
#endif
  gpu_state.clip_x1 = x1;
  gpu_state.clip_y1 = y1;
  gpu_state.clip_x2 = x2;
  gpu_state.clip_y2 = y2;
}
void rend_EndFrame() {}
void rend_Flip() {
  if (d3_draw_on())
    d3_draw_flip();
  static unsigned p, v;
  gpu_last_frame_polys_drawn = d3_null.polys - p;
  gpu_last_frame_verts_processed = d3_null.verts - v;
  gpu_last_uploaded = 0;
  p = d3_null.polys;
  v = d3_null.verts;
  d3_null.flips++;
}
#ifndef D3_PLAY
void rend_ClearScreen(ddgr_color) {}
void rend_ClearZBuffer() {}
#endif
void rend_ResetCache() {}
#ifdef D3_PLAY
// All of these are flat faces on the screen
static void quad(ddgr_color c, float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) {
  const float at[4][2] = {{x0, y0}, {x1, y1}, {x2, y2}, {x3, y3}};
  D3DrawVert d[4] = {};
  for (int i = 0; i < 4; i++) {
    d[i].x = at[i][0], d[i].y = at[i][1], d[i].q = 1;
    d[i].r = GR_COLOR_RED(c) / 255.0f, d[i].g = GR_COLOR_GREEN(c) / 255.0f, d[i].b = GR_COLOR_BLUE(c) / 255.0f;
  }
  D3DrawFace f{};
  f.alpha = 1;
  if (d3_draw_on())
    d3_draw_polygon(d, 4, f);
}
static void box(ddgr_color c, float l, float t, float r, float b) { quad(c, l, t, r, t, r, b, l, b); }
void rend_FillRect(ddgr_color c, int l, int t, int r, int b) {
  const int x = gpu_state.clip_x1, y = gpu_state.clip_y1;
  box(c, l + x, t + y, r + x, b + y);
}
void rend_ClearZBuffer() { d3_draw_clear_depth(); }
void rend_ClearScreen(ddgr_color c) {
  box(c, 0, 0, gpu_state.screen_width, gpu_state.screen_height);
  d3_draw_clear_depth();
}
void rend_SetPixel(ddgr_color c, int x, int y) { box(c, x, y, x + 1, y + 1); }
static void line(ddgr_color c, float x0, float y0, float x1, float y1) {
  x0 += .5f, y0 += .5f, x1 += .5f, y1 += .5f;
  const float dx = x1 - x0, dy = y1 - y0;
  if (fabsf(dx) >= fabsf(dy)) {
    const float e = dx < 0 ? -.5f : .5f;
    quad(c, x0 - e, y0 - .5f, x1 + e, y1 - .5f, x1 + e, y1 + .5f, x0 - e, y0 + .5f);
  } else {
    const float e = dy < 0 ? -.5f : .5f;
    quad(c, x0 - .5f, y0 - e, x0 + .5f, y0 - e, x1 + .5f, y1 + e, x1 - .5f, y1 + e);
  }
}
void rend_DrawLine(int x0, int y0, int x1, int y1) {
  const int x = gpu_state.clip_x1, y = gpu_state.clip_y1;
  line(gpu_state.cur_color, x0 + x, y0 + y, x1 + x, y1 + y);
}
// Between two points of the world: laser sights, the player's lines on the automap. Over everything, not behind walls.
void rend_DrawSpecialLine(g3Point *a, g3Point *b) {
  g3_RefreshTransforms(true);
  const float x = gpu_state.clip_x1, y = gpu_state.clip_y1;
  const color_array c = DeterminePointColor(a, false, false, true);
  const auto of = [](float f) { return (int)(f * 255); };
  line(GR_RGB(of(c.r), of(c.g), of(c.b)), a->p3_sx + x, a->p3_sy + y, b->p3_sx + x, b->p3_sy + y);
}
#else
void rend_FillRect(ddgr_color, int, int, int, int) {}
void rend_SetPixel(ddgr_color, int, int) {}
void rend_DrawLine(int, int, int, int) { d3_null.lines++; }
void rend_DrawSpecialLine(g3Point *, g3Point *) {
  g3_RefreshTransforms(true);
  d3_null.lines++;
}
#endif
ddgr_color rend_GetPixel(int, int) { return 0; }
std::unique_ptr<NewBitmap> rend_Screenshot() { return nullptr; }
#ifdef D3_PLAY
void rend_Screenshot(int bm) { d3_draw_grab(bm_data(bm, 0), bm_w(bm, 0), bm_h(bm, 0)); } // for a saved game
#else
void rend_Screenshot(int) {}
#endif
void rend_CopyBitmapToFramebuffer(int, int, int) {}
void rend_SetFrameBufferCopyState(bool) {}
void *rend_RetrieveDirectDrawObj(void **front, void **back) {
  *front = *back = nullptr;
  return nullptr;
}

void rend_TransformSetToPassthru() { passthru = true; }
void rend_TransformSetViewport([[maybe_unused]] int x, [[maybe_unused]] int y, int w, int h) {
#ifdef D3_PLAY
  left = x, top = y;
  d3_draw_window(x, y, w, h);
#endif
  half_w = w * 0.5f;
  half_h = h * 0.5f;
}
void rend_TransformSetProjection(float t[4][4]) {
  memcpy(proj, t, sizeof proj);
  dirty = true;
  passthru = false;
}
void rend_TransformSetModelView(float t[4][4]) {
  memcpy(mv, t, sizeof mv);
  dirty = true;
  passthru = false;
}
