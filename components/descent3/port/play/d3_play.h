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
// d3_keys.c: a test that plays keys from a file, in no release
void     d3_keys_prepare(void);  // before the engine starts
void     d3_keys_start(void);
void     d3_keys_log(const char* line);      // a line of the engine's log
unsigned d3_keys_pictures(void);             // so many are on the panel since the start
void     d3_keys_picture(const char* path);  // the last one, to a file
#ifdef __cplusplus
}
#endif
