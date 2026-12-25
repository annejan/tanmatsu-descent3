// Scout instrumentation for Descent 3 (tanmatsu-descent3). Not for a port.
// Counters are written to the file named by D3SCOUT_LOG, one line a rendered frame.
// D3SCOUT_NULLGL=1   no GL library, no GL context: every gl* call is a stub.
// D3SCOUT_FRAMES=n   leave after n game frames (prints VmHWM and VmRSS first).
// D3SCOUT_MEASURE=a:b  game frames a..b-1 run through scout_measured_frame()
//                      (callgrind: --toggle-collect=scout_measured_frame).
#pragma once
bool scout_on();
bool scout_nullgl();
void *scout_gl_stub(const char *name);
void scout_set_mv(const float *m16);    // nullptr = identity
void scout_set_proj(const float *m16);
void scout_set_passthru(int w, int h);
void scout_set_viewport(int w, int h);
// stride in bytes between vertex positions (3 floats at offset 0)
void scout_poly(const void *verts, int stride, int nv, int textures, int alpha_type, int zbuf, float min_alpha);
void scout_tex(int handle, int lightmap, int w, int h);
void scout_upload(int lightmap, int w, int h);
void scout_flip();
void scout_game_frame(void (*frame)());
extern void (*scout_tour_hook)(long game_frame);
void scout_tour_step(long game_frame);
void scout_exit(); // write the summary and leave
