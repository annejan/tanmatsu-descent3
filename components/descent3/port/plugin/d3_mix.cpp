// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
#include "d3_mix.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <new>

#include "d3_draw.h"
#include "d3_host.h"
#include "d3_parts.h"
#include "mixer.h"

namespace {
constexpr int BLOCK = 22050 * 16 / 1000 * 2, BLOCKS = 8; // numbers of 16 bits, left and right; sdlsound.cpp mixes at 22050 Hz
enum { NONE, WAITS, TAKEN, DONE };
std::atomic<int> *state; // both cores change it, so in internal memory; none: this core does all
mix_later later;
int16_t sum[BLOCK * BLOCKS];
int used; // numbers in sum
uint32_t us, hash = 2166136261u;

void sum_up() {
  const int64_t t = d3_host_us();
  memset(sum, 0, used * sizeof *sum);
  Mix_later_run(later, sum);
  us = (uint32_t)(d3_host_us() - t);
#ifdef D3_PLAY
  d3_host_sound(sum, used / 2); // from here on either core, but only one at a time makes a sum
#endif
}
void ready() {
#ifndef __riscv
  for (int i = 0; i < used; i++)
    hash = (hash ^ (uint16_t)sum[i]) * 16777619u;
#endif
}
} // namespace

void d3_mix_help() {
  if (!state)
    return;
  int waits = WAITS;
  if (state->compare_exchange_strong(waits, TAKEN, std::memory_order_acquire)) {
    sum_up();
    state->store(DONE, std::memory_order_release);
  }
}

void d3_mix_finish() {
  if (!state || state->load(std::memory_order_relaxed) == NONE)
    return;
  d3_mix_help();
  while (state->load(std::memory_order_acquire) != DONE) // the other core is in it: 3 ms at most
    ;
  state->store(NONE, std::memory_order_relaxed);
  ready();
}

void d3_mix_frame(int blocks) {
  static const bool other_core = getenv("D3_MIX") && atoi(getenv("D3_MIX")) && d3_draw_alone();
  if (!Mixer_in_use)
    return;
  D3Part part(P_MIXER);
  d3_mix_finish();
  if (other_core && !state) {
    void *m = d3_host_fast_memory(sizeof *state);
    if (!m)
      d3_host_log("no internal memory for the sound on core 1");
    else
      state = new (m) std::atomic<int>(NONE);
  }
  if (state) {
    Sound_before_free = d3_mix_finish;
    Mixer_in_use->m_later = &later;
  }
  while (blocks > 0) {
    const int n = blocks < BLOCKS ? blocks : BLOCKS;
    d3_mix_finish(); // more blocks than fit: a very long frame
    later.pieces.clear(), later.copies.clear();
    for (int i = 0; i < n; i++) {
      later.base = i * BLOCK;
      Mixer_in_use->StreamMixer((char *)(sum + i * BLOCK), BLOCK * sizeof *sum);
    }
    used = n * BLOCK;
    blocks -= n;
    if (state)
      state->store(WAITS, std::memory_order_release);
    else {
      us = 0, ready();
#ifdef D3_PLAY
      d3_host_sound(sum, used / 2);
#endif
    }
  }
}

#ifdef D3_PLAY
// The speaker takes the sound at its own pace, so the blocks of a picture are what it lacks, not what the clock says. A
// sum is ready up to one picture after it is asked for, and must last until the next one: that is the level to hold.
static bool own_pace; // the speaker's, not a fixed step
int d3_mix_blocks() {
  own_pace = true;
  static int64_t before;
  static float longest = 40000; // microseconds between two pictures, falls back slowly after a long one
  const int64_t now = d3_host_us();
  const float gap = before ? (float)(now - before) : 0;
  before = now;
  longest = std::max(longest * .98f, std::min(gap, 120000.f));
  d3_mix_finish();
  const int level = (int)((longest * 1.5f + 20000) * (D3_SOUND_RATE / 1e6f));
  const int lacks = level - d3_host_sound_waiting();
  return lacks <= 0 ? 0 : std::min((lacks + BLOCK / 2 - 1) / (BLOCK / 2), +BLOCKS);
}
void d3_mix_menu() { d3_mix_frame(d3_mix_blocks()); }
// A picture with many textures and models to read takes up to 400 ms, and more than the ring holds between two pictures
void d3_mix_more() {
  constexpr int LITTLE = D3_SOUND_RATE * 60 / 1000, ENOUGH = D3_SOUND_RATE * 120 / 1000;
  if (!own_pace || d3_host_sound_waiting() >= LITTLE)
    return;
  d3_mix_finish(); // the sum of this picture, if core 1 did not come to it
  const int lacks = ENOUGH - d3_host_sound_waiting();
  if (lacks <= 0)
    return;
  d3_mix_frame(std::min((lacks + BLOCK / 2 - 1) / (BLOCK / 2), +BLOCKS));
  d3_mix_finish();
}
#endif
uint32_t d3_mix_us() { return us; }
uint32_t d3_mix_hash() { return hash; }
