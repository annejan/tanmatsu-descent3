// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Stands in for ddio/mock_timer.cpp, without threads. Every game frame is a
// fixed step of game time (D3_STEP_MS in d3run.txt, 16 unless given), so a
// run does the same work each time. D3_STEP_MS=0: the real clock.
#include <cstdlib>

#include "chrono_timer.h"
#include "d3_host.h"

namespace D3 {
static int64_t now_us, start_us;
static int step = 16;
static bool slept;

void ChronoTimer::Initialize() {
  if (const char *s = getenv("D3_STEP_MS"))
    step = atoi(s);
  start_us = d3_host_us();
}
int64_t ChronoTimer::GetTimeUS() { return step ? now_us : d3_host_us() - start_us; }
int64_t ChronoTimer::GetTimeMS() { return GetTimeUS() / 1000; }
float ChronoTimer::GetTime() { return GetTimeUS() / 1000000.0f; }
void ChronoTimer::SleepMS(int delay) {
  if (delay <= 0)
    return;
  if (step == 0)
    return d3_host_sleep_ms(delay);
  // The engine sleeps out what is left of 16 ms.
  now_us += (int64_t)delay * 1000 * step / kFixedStepMS;
  slept = true;
}
void ChronoTimer::Pump() {
  if (step && !slept)
    now_us += step * 1000;
  slept = false;
}
} // namespace D3
