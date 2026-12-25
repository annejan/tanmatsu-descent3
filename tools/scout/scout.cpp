// Scout instrumentation for Descent 3 (tanmatsu-descent3). Not for a port.
#include "scout.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <time.h>
#include <unistd.h>
#include <utility>

FILE *scout_log_file();
static FILE *slog() { return scout_log_file(); }
FILE *scout_log_file() {
  static FILE *f;
  static bool tried;
  if (!tried) {
    tried = true;
    const char *n = getenv("D3SCOUT_LOG");
    if (n)
      f = fopen(n, "w");
  }
  return f;
}
bool scout_on() {
  static int v = -1;
  if (v < 0)
    v = getenv("D3SCOUT_LOG") ? 1 : 0;
  return v;
}
bool scout_nullgl() {
  static int v = -1;
  if (v < 0)
    v = getenv("D3SCOUT_NULLGL") ? 1 : 0;
  return v;
}

// ---------------------------------------------------------------- null GL
static intptr_t gl_nop(...) { return 0; }
static void gl_gen(int n, unsigned *out) {
  static unsigned next = 1;
  for (int i = 0; i < n; i++)
    out[i] = next++;
}
static void gl_geti(unsigned, int *out) { *out = 0; }
static void gl_getobj(unsigned, unsigned, int *out) { *out = 1; }
static const unsigned char *gl_str(unsigned) { return (const unsigned char *)"scout null GL"; }
static unsigned gl_one(...) { return 1; }
static unsigned gl_fbo_ok(unsigned) { return 0x8CD5; } // GL_FRAMEBUFFER_COMPLETE
static void *gl_map(unsigned, intptr_t, intptr_t len, unsigned) {
  static char *buf;
  static intptr_t cap;
  if (len > cap) {
    buf = (char *)realloc(buf, len);
    cap = len;
  }
  return buf;
}
void *scout_gl_stub(const char *name) {
  if (!strncmp(name, "glGen", 5))
    return (void *)gl_gen;
  if (!strcmp(name, "glGetIntegerv"))
    return (void *)gl_geti;
  if (!strcmp(name, "glGetShaderiv") || !strcmp(name, "glGetProgramiv"))
    return (void *)gl_getobj;
  if (!strcmp(name, "glGetString") || !strcmp(name, "glGetStringi"))
    return (void *)gl_str;
  if (!strcmp(name, "glCreateShader") || !strcmp(name, "glCreateProgram"))
    return (void *)gl_one;
  if (!strcmp(name, "glCheckFramebufferStatus"))
    return (void *)gl_fbo_ok;
  if (!strcmp(name, "glMapBufferRange"))
    return (void *)gl_map;
  return (void *)gl_nop;
}

// ---------------------------------------------------------------- counters
static float MV[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
static float PR[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
static bool passthru;
static int vw = 640, vh = 480, sw = 640, sh = 480;
static const float ident[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

void scout_set_mv(const float *m) {
  memcpy(MV, m ? m : ident, sizeof MV);
  passthru = false;
}
void scout_set_proj(const float *m) {
  memcpy(PR, m, sizeof PR);
  passthru = false;
}
void scout_set_passthru(int w, int h) {
  passthru = true;
  sw = w;
  sh = h;
}
void scout_set_viewport(int w, int h) {
  vw = w;
  vh = h;
}

struct Frame {
  long polys, tris, polys2, tris2, blend_polys, blend_tris, polys2d, tris2d, flat_polys, nozbuf_polys;
  double area3d, area_blend, area2d, area_lm; // pixels, before depth test
  long badw;
  long uploads, upload_px, lm_uploads, lm_upload_px;
  std::set<int> tex, lm;
  long tex_px, lm_px;
};
static Frame F;
static std::map<std::pair<int, int>, int> size_hist_tex, size_hist_lm; // over the whole run: distinct handles
static std::set<int> all_tex, all_lm;
static long all_tex_px, all_lm_px;
static long render_frames, game_frames;

static void mul(const float *m, const float *v, float *o) {
  for (int r = 0; r < 4; r++)
    o[r] = m[0 + r] * v[0] + m[4 + r] * v[1] + m[8 + r] * v[2] + m[12 + r] * v[3];
}

// Clip a polygon in clip space against one plane (dot(plane, v) >= 0). Returns the new count.
static int clip_plane(float (*in)[4], int n, float (*out)[4], const float *pl) {
  int m = 0;
  for (int i = 0; i < n; i++) {
    const float *a = in[i], *b = in[(i + 1) % n];
    float da = pl[0] * a[0] + pl[1] * a[1] + pl[2] * a[2] + pl[3] * a[3];
    float db = pl[0] * b[0] + pl[1] * b[1] + pl[2] * b[2] + pl[3] * b[3];
    if (da >= 0) {
      memcpy(out[m++], a, 4 * sizeof(float));
    }
    if ((da >= 0) != (db >= 0)) {
      float t = da / (da - db);
      for (int k = 0; k < 4; k++)
        out[m][k] = a[k] + t * (b[k] - a[k]);
      m++;
    }
  }
  return m;
}

// The engine sends polygons unclipped (the clipper in HardwareDraw.cpp is commented out), so the
// area on screen is found here: transform, clip to the view volume, project, shoelace.
void scout_poly(const void *verts, int stride, int nv, int textures, int alpha_type, int zbuf, float min_alpha) {
  if (!scout_on() || nv < 3)
    return;
  double a = 0;
  if (nv <= 100) {
    static float buf1[128][4], buf2[128][4];
    float (*cur)[4] = buf1, (*oth)[4] = buf2;
    int n = nv;
    for (int i = 0; i < nv; i++) {
      const float *p = (const float *)((const char *)verts + (size_t)i * stride);
      if (passthru) {
        cur[i][0] = p[0] / sw * 2 - 1;
        cur[i][1] = p[1] / sh * 2 - 1;
        cur[i][2] = 0;
        cur[i][3] = 1;
      } else {
        float v[4] = {p[0], p[1], p[2], 1}, e[4];
        mul(MV, v, e);
        mul(PR, e, cur[i]);
      }
    }
    // near (z >= -w), then left, right, bottom, top
    static const float planes[5][4] = {{0, 0, 1, 1}, {1, 0, 0, 1}, {-1, 0, 0, 1}, {0, 1, 0, 1}, {0, -1, 0, 1}};
    for (int k = 0; k < 5 && n >= 3; k++) {
      n = clip_plane(cur, n, oth, planes[k]);
      float (*t)[4] = cur;
      cur = oth;
      oth = t;
    }
    if (n >= 3) {
      float W = passthru ? sw : vw, H = passthru ? sh : vh;
      float sx[128], sy[128];
      bool ok = true;
      for (int i = 0; i < n; i++) {
        if (!(cur[i][3] > 1e-9f)) {
          ok = false;
          break;
        }
        sx[i] = (cur[i][0] / cur[i][3] * 0.5f + 0.5f) * W;
        sy[i] = (cur[i][1] / cur[i][3] * 0.5f + 0.5f) * H;
      }
      if (ok) {
        for (int i = 0; i < n; i++) {
          int j = (i + 1) % n;
          a += (double)sx[i] * sy[j] - (double)sx[j] * sy[i];
        }
        a = fabs(a) * 0.5;
      } else
        F.badw++;
    }
  }
  F.polys++;
  F.tris += nv - 2;
  // What the GL blend function does with it (rend_SetAlphaType):
  //   0 AT_ALWAYS, 2 AT_TEXTURE: ONE, ZERO = opaque.  8: DST_COLOR, ZERO = multiply.
  //   9, 12, 13, 14, 33: SRC_ALPHA, ONE = additive.  others: SRC_ALPHA, ONE_MINUS_SRC_ALPHA.
  bool blend;
  if (alpha_type == 0 || alpha_type == 2)
    blend = false;
  else if (alpha_type == 8 || alpha_type == 9 || alpha_type == 12 || alpha_type == 13 || alpha_type == 14 ||
           alpha_type == 33)
    blend = true;
  else // alpha blend: transparent when the vertex alpha is under 1 or the texture's alpha is used
    blend = min_alpha < 0.999f || (alpha_type & 2);
  if (passthru) {
    F.polys2d++;
    F.tris2d += nv - 2;
    F.area2d += a;
  } else {
    F.area3d += a;
    if (textures == 2) {
      F.polys2++;
      F.tris2 += nv - 2;
      F.area_lm += a;
    }
    if (blend) {
      F.blend_polys++;
      F.blend_tris += nv - 2;
      F.area_blend += a;
    }
  }
  if (textures == 0)
    F.flat_polys++;
  if (!zbuf)
    F.nozbuf_polys++;
}

void scout_tex(int handle, int lightmap, int w, int h) {
  if (!scout_on())
    return;
  if (lightmap) {
    if (F.lm.insert(handle).second)
      F.lm_px += (long)w * h;
    if (all_lm.insert(handle).second) {
      all_lm_px += (long)w * h;
      size_hist_lm[{w, h}]++;
    }
  } else {
    if (F.tex.insert(handle).second)
      F.tex_px += (long)w * h;
    if (all_tex.insert(handle).second) {
      all_tex_px += (long)w * h;
      size_hist_tex[{w, h}]++;
    }
  }
}

void scout_upload(int lightmap, int w, int h) {
  if (lightmap) {
    F.lm_uploads++;
    F.lm_upload_px += (long)w * h;
  } else {
    F.uploads++;
    F.upload_px += (long)w * h;
  }
}

void scout_flip() {
  FILE *f = slog();
  if (!f)
    return;
  if (render_frames == 0)
    fprintf(f, "# rframe gframe polys tris | lm_polys lm_tris | blend_polys blend_tris | 2d_polys 2d_tris | flat nozbuf badw |"
               " area3d_px area_lm_px area_blend_px area2d_px | tex tex_px lm lm_px | uploads upload_px lm_uploads lm_upload_px | view\n");
  fprintf(f, "F %ld %ld %ld %ld | %ld %ld | %ld %ld | %ld %ld | %ld %ld %ld | %.0f %.0f %.0f %.0f | %zu %ld %zu %ld | %ld %ld %ld %ld | %dx%d\n",
          render_frames, game_frames, F.polys, F.tris, F.polys2, F.tris2, F.blend_polys, F.blend_tris, F.polys2d, F.tris2d,
          F.flat_polys, F.nozbuf_polys, F.badw, F.area3d, F.area_lm, F.area_blend, F.area2d, F.tex.size(), F.tex_px,
          F.lm.size(), F.lm_px, F.uploads, F.upload_px, F.lm_uploads, F.lm_upload_px, vw, vh);
  fflush(f);
  render_frames++;
  F = Frame();
}

static void finish() {
  FILE *f = slog();
  if (f) {
    fprintf(f, "# distinct textures bound in the run: %zu, %ld texels; lightmaps: %zu, %ld texels\n", all_tex.size(),
            all_tex_px, all_lm.size(), all_lm_px);
    for (auto &e : size_hist_tex)
      fprintf(f, "# tex %dx%d: %d\n", e.first.first, e.first.second, e.second);
    for (auto &e : size_hist_lm)
      fprintf(f, "# lm %dx%d (square size): %d\n", e.first.first, e.first.second, e.second);
    FILE *s = fopen("/proc/self/status", "r");
    char line[256];
    while (s && fgets(line, sizeof line, s))
      if (!strncmp(line, "VmHWM", 5) || !strncmp(line, "VmRSS", 5) || !strncmp(line, "RssAnon", 7) ||
          !strncmp(line, "RssFile", 7) || !strncmp(line, "VmData", 6))
        fprintf(f, "# %s", line);
    if (s)
      fclose(s);
    fclose(f);
  }
}

void scout_exit() {
  finish();
  fflush(nullptr);
  _exit(0);
}

extern "C" __attribute__((noinline)) void scout_measured_frame(void (*frame)()) {
  frame();
  asm("");
}

void (*scout_tour_hook)(long);

void scout_game_frame(void (*frame)()) {
  static long a = -1, b = -1, limit = -1;
  static bool init;
  if (!init) {
    init = true;
    if (const char *m = getenv("D3SCOUT_MEASURE"))
      sscanf(m, "%ld:%ld", &a, &b);
    if (const char *n = getenv("D3SCOUT_FRAMES"))
      limit = atol(n);
  }
  if (scout_tour_hook)
    scout_tour_hook(game_frames);
  timespec t0, t1;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t0);
  if (game_frames >= a && game_frames < b)
    scout_measured_frame(frame);
  else
    frame();
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t1);
  if (FILE *f = slog()) // CPU time of this thread in the game frame, microseconds
    fprintf(f, "G %ld %ld\n", game_frames, (long)((t1.tv_sec - t0.tv_sec) * 1000000L + (t1.tv_nsec - t0.tv_nsec) / 1000));
  game_frames++;
  if (limit >= 0 && game_frames >= limit)
    scout_exit();
}
