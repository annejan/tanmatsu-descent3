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
    uint32_t psram_free, psram_lowest, psram_block;
    uint32_t internal_free, internal_lowest, internal_block;
    uint32_t stack_left;  // of the game's task, lowest so far
} d3_host_memory_t;

const char* d3_host_dir(void);          // the game's folder, absolute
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
void  d3_host_picture(const uint16_t* rgb565, int w, int h, int number);  // only the PC keeps it

void        d3_host_exit(int code) __attribute__((noreturn));

int d3_engine_main(void);
#ifdef __cplusplus
}
#endif
