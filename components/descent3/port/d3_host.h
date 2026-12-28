// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the engine plugin asks of the program around it: the app on the badge
// (port/app/d3_app.c), host/host_main.cpp on a PC.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t psram_free, psram_lowest;
    uint32_t internal_free, internal_lowest;
    uint32_t stack_left;  // of the game's task, lowest so far
} d3_host_memory_t;

const char* d3_host_dir(void);          // the game's folder, absolute
const char* d3_host_own_dir(void);      // where the app writes: the same folder, but not in a test (d3_tanmatsu.h)
int64_t     d3_host_us(void);           // time since the start
void        d3_host_sleep_ms(int ms);
void        d3_host_log(const char* line);
void        d3_host_log_sync(void);     // the log so far goes to the card
void        d3_host_progress(void);     // the game is alive
void        d3_host_memory(d3_host_memory_t* m);
void        d3_host_profile(bool on);   // starts, or stops and saves
void        d3_host_io(char mark);      // 'O' open, 'S' seek, 'R' read, 0 end: for the profiler
void        d3_host_status(const char* line);  // a line of text on the panel
// For the drawing test (plugin/d3_draw.cpp)
void* d3_host_fast_memory(size_t n);                               // internal memory, NULL when there is none
void  d3_host_other_core_start(void (*work)(void*), void* arg);    // one piece of work at a time
void  d3_host_other_core_wait(void);
// The panel (D3_SHOW=1): n pictures of w x h, NULL when there is no memory. Showing returns at once; a picture is busy
// until the panel has it. Without a panel the buffers are plain memory and never busy.
bool  d3_host_panel(uint16_t** buffers, int n, int w, int h, bool show);
void  d3_host_show(const uint16_t* rgb565);
bool  d3_host_picture_busy(const uint16_t* rgb565);
void  d3_host_picture(const uint16_t* rgb565, int w, int h, int number);  // keeps it: pic<number>.ppm on the PC, .565 on the badge

// Brings a level's script into memory, over the one that is there (plugin/link_plugin.py, --overlay). False: it cannot be
// read. *at: its first words are the ends of its list of constructors, which the caller runs.
bool        d3_host_overlay(const char* name, void** at);
void        d3_host_exit(int code) __attribute__((noreturn));

int d3_engine_main(void);

// ---- The play build (D3_PLAY, port/play): keys, mouse, gamepad and the speaker ----
typedef struct {
    uint16_t code;  // PC set 1 scancode, as the BSP has them; the outer space bars have codes of their own
    bool     down;
} d3_key_t;
#define D3_KEY_SPACE_L 0xf01d
#define D3_KEY_SPACE_R 0xf038
typedef struct {
    int      dx, dy, wheel;           // since the last call; wheel up is positive
    uint32_t now, pressed, released;  // bit 0 left, 1 right, 2 middle; the last two since the last call
} d3_mouse_t;
enum {  // buttons of the pad by their place, as on an Xbox pad
    D3_PAD_A, D3_PAD_B, D3_PAD_X, D3_PAD_Y, D3_PAD_L1, D3_PAD_R1, D3_PAD_L2, D3_PAD_R2, D3_PAD_SELECT, D3_PAD_START,
    D3_PAD_L3, D3_PAD_R3, D3_PAD_UP, D3_PAD_DOWN, D3_PAD_LEFT, D3_PAD_RIGHT
};
typedef struct {
    bool     there;
    int16_t  lx, ly, rx, ry;  // positive is right and down
    uint32_t now, pressed;    // 1 << D3_PAD_*
} d3_pad_t;
bool d3_host_key(d3_key_t* key);  // the next key that changed
void d3_host_key_done(void);      // the keys of one picture are taken
bool d3_host_mouse(d3_mouse_t* mouse);
void d3_host_pad(d3_pad_t* pad);
bool d3_host_leaving(void);       // the power button: the engine ends itself, or the app does it after a few seconds
// Stereo at D3_SOUND_RATE, from one core at a time
#define D3_SOUND_RATE 22050
void d3_host_sound(const int16_t* samples, int frames);
int  d3_host_sound_waiting(void);  // frames that the speaker has not had yet
// The panel for the play build: memory for n pictures of w x h that lie one behind the other, or for one of big_w x big_h
bool d3_host_panel_sizes(uint16_t** buffers, int n, int w, int h, int big_w, int big_h, bool show);
void d3_host_show_sized(const uint16_t* rgb565, int w, int h);
#ifdef __cplusplus
}
#endif
