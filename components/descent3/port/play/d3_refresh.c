// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Times every refresh of the panel, to find light-blue blinks without eyes. Only in the test with keys (d3_keys.c).
// After tanmatsu-unreal's and tanmatsu-halflife's main/refresh_watch.c.
//
// Below chip revision 3 the DPI driver starts the DMA of each refresh from an interrupt (esp_lcd_panel_dpi.c,
// mipi_dsi_dma_trans_done_cb). When interrupts stay off past the vertical blank, the panel gets no data and shows light
// blue. The driver starts the DMA with dw_gdma_channel_enable_ctrl(), and the linker sends that call here
// (components/descent3/CMakeLists.txt).
//
// One refresh is 590 x 848 pixels at 30 MHz: 16677 us, of which 48 lines (944 us) are blank.
#ifdef D3_KEYS_TEST
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "d3_play.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_private/dw_gdma.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "riscv/rvruntime-frames.h"

static const char TAG[] = "refresh";

#define PERIOD_US 16677
#define LATE_US   (PERIOD_US + 900)
#define EVENTS    64  // power of two

typedef struct {
    uint32_t at_ms, interval_us;
    uint32_t pc, ra;       // where the task of the interrupt's core goes on
    void *   task, *other;  // of this core, of the other; a name can be in flash: read it later
    uint32_t pictures, shown_ms;
    uint8_t  core;
} late_t;

// Written in interrupt context, with the flash cache possibly off: internal RAM
static DRAM_ATTR int64_t  last_us;
static DRAM_ATTR uint32_t refreshes, late, longest_us;
static DRAM_ATTR late_t   events[EVENTS];
static DRAM_ATTR uint32_t pictures, shown_ms;

extern void* volatile pxCurrentTCBs[];

esp_err_t __real_dw_gdma_channel_enable_ctrl(dw_gdma_channel_handle_t chan, bool enable);

IRAM_ATTR esp_err_t __wrap_dw_gdma_channel_enable_ctrl(dw_gdma_channel_handle_t chan, bool enable) {
    const esp_err_t res = __real_dw_gdma_channel_enable_ctrl(chan, enable);
    const int64_t   now = esp_timer_get_time();
    if (last_us != 0) {
        const uint32_t interval = (uint32_t)(now - last_us);
        refreshes++;
        if (interval > longest_us) {
            longest_us = interval;
        }
        if (interval > LATE_US) {
            late_t*   e    = &events[late % EVENTS];
            const int core = xPortGetCoreID();
            e->at_ms       = (uint32_t)(now / 1000);
            e->interval_us = interval;
            e->core        = (uint8_t)core;
            e->pc = e->ra = 0;
            e->pictures   = pictures;
            e->shown_ms   = shown_ms;
            e->task       = pxCurrentTCBs[core];
            e->other      = pxCurrentTCBs[1 - core];
            // The first word of a TCB is the task's stack pointer, and the interrupt's entry saved the registers there
            if (e->task != NULL && xPortInIsrContext()) {
                const RvExcFrame* frame = *(const RvExcFrame* const*)e->task;
                e->pc                   = (uint32_t)frame->mepc;
                e->ra                   = (uint32_t)frame->ra;
            }
            late++;
        }
    }
    last_us = now;
    return res;
}

void d3_refresh_picture(void) {
    pictures++;
    shown_ms = (uint32_t)(esp_timer_get_time() / 1000);
}

// ---- As play9 did: `walk on` in keys.txt ----
static atomic_bool walking;
static atomic_uint walks, walk_longest_us;
void d3_refresh_walk(bool on) {
    atomic_store(&walking, on);
}
void d3_keys_walk_heap(void) {
    if (!atomic_load(&walking) || strcmp(pcTaskGetName(NULL), "d3-keys") == 0) {  // the test itself asks 50 times a second
        return;
    }
    const uint32_t caps[] = {MALLOC_CAP_SPIRAM, MALLOC_CAP_INTERNAL};
    for (int i = 0; i < 2; i++) {
        const int64_t  t     = esp_timer_get_time();
        const size_t   block = heap_caps_get_largest_free_block(caps[i]);
        const unsigned us    = (unsigned)(esp_timer_get_time() - t);
        atomic_fetch_add(&walks, 1);
        if (us > atomic_load(&walk_longest_us)) {
            atomic_store(&walk_longest_us, us);
        }
        ESP_LOGI(TAG, "walk of the %s heap at %u ms: %u us (block %u)", i ? "internal" : "PSRAM", (unsigned)(t / 1000), us,
                 (unsigned)block);
    }
}

// Since the last call, for a note in result.txt
void d3_refresh_note(char* text, size_t size) {
    static uint32_t last_refreshes, last_late;
    const uint32_t  n = refreshes, b = late, longest = longest_us;
    longest_us = 0;
    snprintf(text, size, "%u refreshes, %u late, longest %u us; heap walks %u, longest %u us", (unsigned)(n - last_refreshes),
             (unsigned)(b - last_late), (unsigned)longest, (unsigned)atomic_exchange(&walks, 0),
             (unsigned)atomic_exchange(&walk_longest_us, 0));
    last_refreshes = n;
    last_late      = b;
}

// For the heartbeat: every late refresh, whom it held up, and what the picture did
void d3_refresh_log(void) {
    static uint32_t logged;
    const uint32_t  b = late;
    if (b - logged > EVENTS) {
        ESP_LOGW(TAG, "%u late refreshes are not listed", (unsigned)(b - EVENTS - logged));
        logged = b - EVENTS;
    }
    for (; logged != b; logged++) {
        const late_t e = events[logged % EVENTS];
        ESP_LOGW(TAG, "LATE %u at %u ms: %u us; core %u in %s, pc 0x%08x, ra 0x%08x; other core in %s; picture %u, shown at %u ms",
                 (unsigned)logged + 1, (unsigned)e.at_ms, (unsigned)e.interval_us, e.core,
                 e.task != NULL ? pcTaskGetName((TaskHandle_t)e.task) : "-", (unsigned)e.pc, (unsigned)e.ra,
                 e.other != NULL ? pcTaskGetName((TaskHandle_t)e.other) : "-", (unsigned)e.pictures, (unsigned)e.shown_ms);
    }
    ESP_LOGI(TAG, "%u refreshes, %u late since the start", (unsigned)refreshes, (unsigned)b);
}
#endif
