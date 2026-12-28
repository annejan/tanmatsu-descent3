// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The way from the engine's mixer to the speaker. The engine makes 22050 Hz stereo for each picture and keeps this ring
// filled (plugin/d3_mix.cpp); the port kit's audio task takes from it at the codec's rate, by linear interpolation. The
// codec does not run at the rate that it was asked for and differs from start to start (tpk_audio_ring.h), so the rate
// is counted while the engine loads.
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "d3_play.h"
#include "d3_tanmatsu.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "tpk_audio.h"

static const char TAG[] = "sound";

#define RING   8192  // frames: 370 ms
#define RESUME 1100  // after a gap: play on when there are 50 ms, or the next gap follows at once

static int16_t*    ring;
static atomic_uint head, tail;  // frames written and read
static atomic_uint gaps, taken;
static atomic_uint step = (unsigned)((uint64_t)D3_SOUND_RATE * 65536 / TPK_AUDIO_SAMPLE_RATE);  // 16.16
static atomic_uint rate;

#if defined(D3_KEYS_TEST) || !defined(ESP_PLATFORM)
#define GAPS 64  // the test's log says when each gap began and how long it was
static struct {
    unsigned at_ms, ms;
} gap[GAPS];
static atomic_uint gaps_ended;
static void        gap_log(void) {
    static unsigned told;
    for (const unsigned n = atomic_load(&gaps_ended); told != n; told++) {
        ESP_LOGI(TAG, "gap at %u ms for %u ms", gap[told % GAPS].at_ms, gap[told % GAPS].ms);
    }
}
static void gap_ends(int64_t since) {
    const unsigned n = atomic_load(&gaps_ended);
    gap[n % GAPS].at_ms = (unsigned)(since / 1000);
    gap[n % GAPS].ms    = (unsigned)((esp_timer_get_time() - since) / 1000);
    atomic_store(&gaps_ended, n + 1);
}
#else
#define gap_log()
#define gap_ends(since)
#endif

static void count_rate(int frames) {
    static int64_t  from;
    static unsigned calls, count;
    if (atomic_load(&rate) != 0) {
        return;
    }
    const int64_t now = esp_timer_get_time();
    if (++calls == 40) {  // the codec's own buffers are full by now
        from  = now;
        count = 0;
        return;
    }
    count += (unsigned)frames;
    if (calls > 40 && now - from > 2000000) {
        const unsigned hz = (unsigned)((uint64_t)count * 1000000 / (uint64_t)(now - from));
        if (hz > TPK_AUDIO_SAMPLE_RATE * 3 / 4 && hz < TPK_AUDIO_SAMPLE_RATE * 5 / 4) {
            atomic_store(&step, (unsigned)((uint64_t)D3_SOUND_RATE * 65536 / hz));
        }
        atomic_store(&rate, hz);
    }
}

// On the audio task
static void fill(int16_t* out, int frames) {
    static unsigned at;             // 16 bits: between the frame before and the next one
    static int      a[2], b[2];     // the frame before, the next one
    static bool     dry = true;
    static int64_t  dry_since;
    const unsigned  h   = atomic_load_explicit(&head, memory_order_acquire);
    const unsigned  by  = atomic_load(&step);
    unsigned        t   = atomic_load_explicit(&tail, memory_order_relaxed);
    if (dry && h - t >= RESUME) {
        dry = false;
        if (dry_since != 0) {
            gap_ends(dry_since);
        }
    }
    for (int i = 0; i < frames; i++) {
        at += by;
        while (at >= 65536) {
            at -= 65536;
            a[0] = b[0], a[1] = b[1];
            if (!dry && t != h) {
                const int16_t* s = ring + (t++ % RING) * 2;
                b[0] = s[0], b[1] = s[1];
            } else {
                if (!dry) {
                    dry       = true;
                    dry_since = esp_timer_get_time();
                    atomic_fetch_add(&gaps, 1);
                }
                b[0] = b[0] * 31 / 32, b[1] = b[1] * 31 / 32;  // no click
            }
        }
        out[i * 2]     = (int16_t)(a[0] + ((b[0] - a[0]) * (int)(at >> 1) >> 15));
        out[i * 2 + 1] = (int16_t)(a[1] + ((b[1] - a[1]) * (int)(at >> 1) >> 15));
    }
    atomic_store_explicit(&tail, t, memory_order_release);
    if (tpk_audio_get_volume() == 0) {  // the codec's lowest step is not promised to be silent
        memset(out, 0, (size_t)frames * 4);
    }
    atomic_fetch_add(&taken, (unsigned)frames);
    count_rate(frames);
}

void d3_host_sound(const int16_t* samples, int frames) {
    unsigned       h    = atomic_load_explicit(&head, memory_order_relaxed);
    const unsigned room = RING - (h - atomic_load_explicit(&tail, memory_order_acquire));
    if (ring == NULL) {
        return;
    }
    if ((unsigned)frames > room) {
        frames = (int)room;
    }
    while (frames > 0) {
        const unsigned at = h % RING;
        const int      n  = frames < (int)(RING - at) ? frames : (int)(RING - at);
        memcpy(ring + at * 2, samples, (size_t)n * 4);
        samples += n * 2;
        h += (unsigned)n;
        frames -= n;
    }
    atomic_store_explicit(&head, h, memory_order_release);
}

int d3_host_sound_waiting(void) {
    // Without a speaker the engine must not make sound for ever
    return ring == NULL ? RING : (int)(atomic_load(&head) - atomic_load(&tail));
}

void d3_sound_start(void) {
    ring = heap_caps_calloc(RING, 4, MALLOC_CAP_SPIRAM);
    if (ring == NULL) {
        ESP_LOGE(TAG, "No memory: no sound");
        return;
    }
    const esp_err_t e = tpk_audio_start(fill);
#ifdef D3_TEST_VOLUME
    tpk_audio_set_volume(D3_TEST_VOLUME);  // make release TEST_VOLUME=<percent>: a test at night
#endif
#ifndef D3_RELEASE
    // D3_VOLUME=<percent> in d3play.txt: a test at night. It lasts for this run only.
    FILE* f = fopen(D3_GAME_DIR "/d3play.txt", "r");
    char  line[256];
    int   percent;
    while (f != NULL && fgets(line, sizeof(line), f) != NULL) {
        if (sscanf(line, "D3_VOLUME=%d", &percent) == 1) {
            tpk_audio_set_volume(percent);
        }
    }
    if (f != NULL) {
        fclose(f);
    }
#endif
    ESP_LOGI(TAG, "Speaker: %s, volume %d", esp_err_to_name(e), tpk_audio_get_volume());
    if (e != ESP_OK) {
        heap_caps_free(ring);
        ring = NULL;
    }
}

void d3_sound_stop(void) {
    if (ring != NULL) {
        tpk_audio_stop();
    }
}

void d3_sound_log(void) {
    static unsigned last;
    const unsigned  now = atomic_load(&taken);
    ESP_LOGI(TAG, "codec at %u Hz (asked for %d), %u frames since the last line, %u wait, %u gaps, volume %d", atomic_load(&rate),
             TPK_AUDIO_SAMPLE_RATE, now - last, (unsigned)d3_host_sound_waiting(), atomic_load(&gaps), tpk_audio_get_volume());
    last = now;
    gap_log();
}
