// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The play build's own parts of the app: input and sound. d3_app.c starts and stops them. On the PC host/host_main.cpp
// does, with host/shim in place of the badge.
#pragma once
#include "d3_host.h"
#ifdef __cplusplus
extern "C" {
#endif
void d3_input_start(void);
void d3_input_stop(void);
void d3_input_log(void);  // for the heartbeat
void d3_sound_start(void);
void d3_sound_stop(void);
void d3_sound_log(void);
#ifdef __cplusplus
}
#endif
