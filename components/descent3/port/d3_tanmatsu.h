// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Descent 3's engine on the Tanmatsu: what main/ and port/app share.
#pragma once
#include <stdbool.h>
#include <stddef.h>

#define D3_SD_MOUNT "/sd"
#define D3_FOLDER   "/descent3"
#define D3_GAME_DIR D3_SD_MOUNT D3_FOLDER
// Where the app writes, and where it looks for its own files. The test with keys leaves the player's folders alone.
#ifdef D3_KEYS_TEST
#define D3_OWN_DIR D3_SD_MOUNT "/descent3-test"
#else
#define D3_OWN_DIR D3_GAME_DIR
#endif
// The engine's own library (tools/mkhog.py): PRIMARY_HOG of engine.cmake
#define D3_LIBRARY "d3-tanmatsu.hog"
// Where the app repository puts the app's files
#define D3_APP_DIRS "/sd/apps/com.annejan.descent3", "/int/apps/com.annejan.descent3"
#if defined(D3_RELEASE)
#define D3_PLUGIN D3_OWN_DIR "/d3.plg"
#elif defined(D3_PLAY)  // both builds can be on one card
#define D3_PLUGIN D3_GAME_DIR "/d3play.plg"
#else
#define D3_PLUGIN D3_GAME_DIR "/d3.plg"
#endif

#ifdef D3_PLAY
#define D3_FOOTER "Power button: back to the launcher"
#else
#define D3_FOOTER "Goes back to the launcher by itself"
#endif

// First thing in app_main(): back to the launcher after this many seconds,
// whatever happens. d3_autotest_load() replaces it by the number in
// autotest.txt, when that file is there.
void d3_autotest_guard(void);
void d3_autotest_load(void);

// Starts the engine on a task of its own and returns.
void d3_tanmatsu_start(void);
// Back to the launcher from any task. Does not return.
void d3_tanmatsu_quit(void);
#ifdef D3_KEYS_TEST
// The same, but this app starts again: the launcher's choice of app is still in the RTC memory.
void d3_tanmatsu_again(void);
#endif

bool d3_plugin_load(const char* path, char* error, size_t error_size);
int  d3_plugin_run(void);

void d3_screen_show(const char* message, const char* footer);
void d3_screen_progress(const char* message, const char* name, unsigned percent);
void d3_screen_end(void);
