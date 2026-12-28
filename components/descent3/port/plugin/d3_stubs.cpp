// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the engine calls and this build has not: SDL's window, input and
// sound device (the badge's own come with a port that a person can play),
// the terminal of a dedicated server, and the network.
#include <SDL3/SDL.h>

#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>

#include "application.h"
#include "chrono_timer.h"
#include "d3_host.h"
#include "lnxapp.h"
#include "networking.h"

// ---- linux/lnxapp.cpp, without a terminal ----
bool oeLnxApplication::os_initialized = false;
bool oeLnxApplication::first_time = true;
oeLnxApplication::oeLnxApplication(unsigned flags) {
  m_Flags = flags;
  m_AppActive = true;
}
oeLnxApplication::oeLnxApplication(tLnxAppInfo *info) {
  m_Flags = info->flags;
  m_AppActive = true;
}
oeLnxApplication::~oeLnxApplication() {}
void oeLnxApplication::init() {}
void oeLnxApplication::get_info(void *info) {
  *(tLnxAppInfo *)info = {m_Flags, m_X, m_Y, m_W, m_H};
}
unsigned oeLnxApplication::defer() {
  D3::ChronoTimer::Pump();
  if (!m_DeferFunc)
    return 0;
  (*m_DeferFunc)(true);
  return 1;
}
void oeLnxApplication::set_defer_handler(void (*func)(bool)) { m_DeferFunc = func; }
void oeLnxApplication::delay(float secs) { D3::ChronoTimer::SleepMS((int)(secs * 1000.0f)); }
int oeLnxApplication::flags() const { return m_Flags; }
void oeLnxApplication::set_sizepos(int x, int y, int w, int h) {
  m_X = x;
  m_Y = y;
  m_W = w;
  m_H = h;
}
const char *oeLnxApplication::get_window_name() { return "Descent 3"; }
void oeLnxApplication::clear_window() {}
void oeLnxApplication::os_init() {}

void just_exit() { d3_host_exit(0); }
void con_Printf(const char *, ...) {}
void con_Puts(int, const char *) {}
bool con_Input(char *buf, int) {
  *buf = 0;
  return false;
}

// ---- SDL ----
static char nothing; // for handles that must not be null
extern "C" {
bool SDL_Init(SDL_InitFlags) { return true; }
bool SDL_InitSubSystem(SDL_InitFlags) { return true; }
void SDL_QuitSubSystem(SDL_InitFlags) {}
void SDL_Quit(void) {}
const char *SDL_GetError(void) { return "no SDL here"; }
void SDL_free(void *p) { free(p); }
#ifndef D3_PLAY // else d3_sdl_input.cpp
void SDL_PumpEvents(void) {}
bool SDL_PollEvent(SDL_Event *) { return false; }
#endif
// D3_USER=<folder>: pilots, settings and saves of a test, away from the player's own
char *SDL_GetPrefPath(const char *, const char *) {
  const char *test = getenv("D3_USER");
  const std::string dir = test ? test : std::string(d3_host_own_dir()) + "/user";
  mkdir(dir.c_str(), 0777);
  return strdup((dir + "/").c_str());
}
const char *SDL_GetBasePath(void) { return d3_host_dir(); }
bool SDL_SetWindowRelativeMouseMode(SDL_Window *, bool) { return true; }
SDL_DisplayID *SDL_GetDisplays(int *n) {
  *n = 0;
  return (SDL_DisplayID *)calloc(1, sizeof(SDL_DisplayID));
}
const SDL_DisplayMode *SDL_GetCurrentDisplayMode(SDL_DisplayID) { return nullptr; }
SDL_DisplayMode **SDL_GetFullscreenDisplayModes(SDL_DisplayID, int *n) {
  if (n)
    *n = 0;
  return (SDL_DisplayMode **)calloc(1, sizeof(void *));
}
#ifndef D3_PLAY
SDL_JoystickID *SDL_GetJoysticks(int *n) {
  *n = 0;
  return (SDL_JoystickID *)calloc(1, sizeof(SDL_JoystickID));
}
SDL_Joystick *SDL_OpenJoystick(SDL_JoystickID) { return nullptr; }
void SDL_CloseJoystick(SDL_Joystick *) {}
const char *SDL_GetJoystickNameForID(SDL_JoystickID) { return ""; }
int SDL_GetNumJoystickAxes(SDL_Joystick *) { return 0; }
int SDL_GetNumJoystickButtons(SDL_Joystick *) { return 0; }
int SDL_GetNumJoystickHats(SDL_Joystick *) { return 0; }
Sint16 SDL_GetJoystickAxis(SDL_Joystick *, int) { return 0; }
bool SDL_GetJoystickButton(SDL_Joystick *, int) { return false; }
Uint8 SDL_GetJoystickHat(SDL_Joystick *, int) { return 0; }
#endif
SDL_AudioStream *SDL_OpenAudioDeviceStream(SDL_AudioDeviceID, const SDL_AudioSpec *, SDL_AudioStreamCallback, void *) {
  return (SDL_AudioStream *)&nothing;
}
SDL_AudioDeviceID SDL_GetAudioStreamDevice(SDL_AudioStream *) { return 1; }
bool SDL_PutAudioStreamData(SDL_AudioStream *, const void *, int) { return true; }
bool SDL_SetAudioStreamGain(SDL_AudioStream *, float) { return true; }
bool SDL_ResumeAudioDevice(SDL_AudioDeviceID) { return true; }
bool SDL_PauseAudioDevice(SDL_AudioDeviceID) { return true; }
void SDL_CloseAudioDevice(SDL_AudioDeviceID) {}
bool SDL_ShowSimpleMessageBox(SDL_MessageBoxFlags, const char *title, const char *text, SDL_Window *) {
  d3_host_log(title);
  d3_host_log(text);
  return true;
}
}
SDL_Window *GSDLWindow;
