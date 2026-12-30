// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL's input for the engine in the play build: keys, mouse and pad from the app (port/play/d3_input.c). d3_stubs.cpp has
// the empty ones of the measuring build.
//
// Out of a flight the pad presses keys: the d-pad and the left stick are the arrows, A is Enter, B is Esc. Start is Esc
// everywhere. The menus' own pointer moves with the mouse; one count is one pixel of their 640 x 480.
#ifdef D3_PLAY
#include <SDL3/SDL.h>

#include <cstdlib>
#include <cstring>

#include "d3_draw.h"
#include "d3_host.h"
#include "d3_mix.h"
#include "ddio.h"

long d3_game_frame();
bool D3_real_ctrl, D3_real_alt; // ddio/key.cpp

bool D3_map_open; // Descent3/TelComAutoMap.cpp
namespace {
struct Map {
  uint16_t code;
  uint32_t key;
};
// PC set 1 (bsp/input.h) to SDL's keys, but for the letters, digits and F keys
const Map others[] = {
    {0x01, SDLK_ESCAPE},      {0x0c, SDLK_MINUS},      {0x0d, SDLK_EQUALS},       {0x0e, SDLK_BACKSPACE},
    {0x0f, SDLK_TAB},         {0x1a, SDLK_LEFTBRACKET}, {0x1b, SDLK_RIGHTBRACKET}, {0x1c, SDLK_RETURN},
    {0x1d, SDLK_LCTRL},       {0x27, SDLK_SEMICOLON},  {0x28, SDLK_APOSTROPHE},   {0x29, SDLK_GRAVE},
    {0x2a, SDLK_LSHIFT},      {0x2b, SDLK_BACKSLASH},  {0x33, SDLK_COMMA},        {0x34, SDLK_PERIOD},
    {0x35, SDLK_SLASH},       {0x36, SDLK_RSHIFT},     {0x37, SDLK_KP_MULTIPLY},  {0x38, SDLK_LALT},
    {0x39, SDLK_SPACE},       {0x3a, SDLK_CAPSLOCK},   {0x45, SDLK_NUMLOCKCLEAR}, {0x46, SDLK_SCROLLLOCK},
    {0x47, SDLK_KP_7},        {0x48, SDLK_KP_8},       {0x49, SDLK_KP_9},         {0x4a, SDLK_KP_MINUS},
    {0x4b, SDLK_KP_4},        {0x4c, SDLK_KP_5},       {0x4d, SDLK_KP_6},         {0x4e, SDLK_KP_PLUS},
    {0x4f, SDLK_KP_1},        {0x50, SDLK_KP_2},       {0x51, SDLK_KP_3},         {0x52, SDLK_KP_0},
    {0x53, SDLK_KP_PERIOD},   {0x57, SDLK_F11},        {0x58, SDLK_F12},          {0xe01c, SDLK_KP_ENTER},
    {0xe01d, SDLK_RCTRL},     {0xe035, SDLK_KP_DIVIDE}, {0xe038, SDLK_RALT},      {0xe047, SDLK_HOME},
    {0xe048, SDLK_UP},        {0xe049, SDLK_PAGEUP},   {0xe04b, SDLK_LEFT},       {0xe04d, SDLK_RIGHT},
    {0xe04f, SDLK_END},       {0xe050, SDLK_DOWN},     {0xe051, SDLK_PAGEDOWN},   {0xe052, SDLK_INSERT},
    {0xe053, SDLK_DELETE},    {D3_KEY_SPACE_L, SDLK_LCTRL}, {D3_KEY_SPACE_R, SDLK_LALT},
};
constexpr uint16_t F6 = 0x40;

uint32_t sdl_key(uint16_t code) {
  static const char rows[] = "1234567890\0\0\0\0qwertyuiop\0\0\0\0asdfghjkl\0\0\0\0\0zxcvbnm"; // from code 2
  if (code >= 2 && code < 2 + sizeof rows - 1 && rows[code - 2])
    return (uint32_t)rows[code - 2]; // SDL's keys of these are their characters
  if (code >= 0x3b && code <= 0x44)
    return SDLK_F1 + (code - 0x3b);
  for (const Map &m : others)
    if (m.code == code)
      return m.key;
  return 0;
}

SDL_Event events[64];
int count, next;
SDL_Event *push(uint32_t type) {
  if (count == 64)
    return &events[63];
  SDL_Event *e = &events[count++];
  memset(e, 0, sizeof *e);
  e->type = type;
  return e;
}
void push_key(uint32_t key, bool down) {
  SDL_Event *e = push(down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP);
  e->key.key = key, e->key.down = down; // no modifiers: the engine keeps them itself, and has desktop shortcuts on them
}

void pump_keys() {
  static bool ctrl[2], alt[2];
  d3_key_t k;
  while (count < 40 && d3_host_key(&k)) {
    if (k.code == F6) { // the purple diamond, as in tanmatsu-descent2; Descent 3 has nothing on F6
      if (k.down)
        d3_draw_fps_toggle();
      continue;
    }
    if (k.code == 0x1d || k.code == 0xe01d)
      ctrl[k.code == 0x1d] = k.down;
    if (k.code == 0x38 || k.code == 0xe038)
      alt[k.code == 0x38] = k.down;
    D3_real_ctrl = ctrl[0] || ctrl[1], D3_real_alt = alt[0] || alt[1];
    if (const uint32_t key = sdl_key(k.code))
      push_key(key, k.down);
  }
  d3_host_key_done();
}

d3_pad_t pad;
unsigned pad_buttons; // as SDL numbers them
bool stick_asked;     // the engine read the pad itself since the last pump: in flight, and where it waits for a new binding

void pump_pad(bool flying) {
  static const uint32_t keys[] = {SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_RETURN, SDLK_ESCAPE, SDLK_F1, SDLK_F2, SDLK_F3};
  static unsigned held;
  d3_host_pad(&pad);
  const unsigned b = pad.now | pad.pressed; // a tap between two pictures too
  const auto on = [&](int i) { return b >> i & 1; };
  unsigned want = 0;
  if (!flying && !stick_asked) {
    constexpr int PUSHED = 16000;
    want = (on(D3_PAD_UP) || pad.ly < -PUSHED) | (on(D3_PAD_DOWN) || pad.ly > PUSHED) << 1 |
           (on(D3_PAD_LEFT) || pad.lx < -PUSHED) << 2 | (on(D3_PAD_RIGHT) || pad.lx > PUSHED) << 3 | on(D3_PAD_A) << 4 |
           on(D3_PAD_B) << 5;
  }
  want |= on(D3_PAD_START) << 5;
  // The map reads the stick itself, as the flight does. What fires there goes back or helps here; Select closes the map.
  static bool map_keys; // until they are up again: B leaves the map, and not at once the next window too
  constexpr unsigned MAP_KEYS = 1u << D3_PAD_B | 1u << D3_PAD_X | 1u << D3_PAD_Y | 1u << D3_PAD_L3;
  map_keys = (D3_map_open && !flying) || (map_keys && (b & MAP_KEYS));
  if (map_keys)
    want |= on(D3_PAD_B) << 5 | on(D3_PAD_X) << 6 | on(D3_PAD_Y) << 7 | on(D3_PAD_L3) << 8;
  for (int i = 0; i < 9; i++)
    if ((want ^ held) >> i & 1)
      push_key(keys[i], want >> i & 1);
  held = want;
  stick_asked = false;
  // The triggers fire as the buttons 1 and 2 do: the game has room for one button of the pad for each weapon
  pad_buttons = (b & 0xfff & ~(1u << D3_PAD_L2 | 1u << D3_PAD_R2 | 1u << D3_PAD_START)) | on(D3_PAD_R2) << D3_PAD_A |
                on(D3_PAD_L2) << D3_PAD_B;
}

void pump_mouse(bool flying) {
  static unsigned held;
  static float rest_x, rest_y;
  d3_mouse_t m;
  if (!d3_host_mouse(&m))
    return;
  if (m.dx || m.dy) {
    float scale = 1;
    if (!flying) {
      int l, t, r, b;
      ddio_MouseGetLimits(&l, &t, &r, &b, nullptr, nullptr);
      scale = r / 640.0f;
    }
    const float x = m.dx * scale + rest_x, y = m.dy * scale + rest_y;
    SDL_Event *e = push(SDL_EVENT_MOUSE_MOTION);
    e->motion.xrel = (int)x, e->motion.yrel = (int)y; // the engine's position is a whole number
    rest_x = x - (int)x, rest_y = y - (int)y;
  }
  // The engine calls the second one the right button and gives it the second weapon; the third fires a flare
  for (int i = 0; i < 3; i++) {
    const unsigned bit = 1u << i;
    const auto send = [&](bool down) {
      push(down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP)->button.button = i + 1;
      held = down ? held | bit : held & ~bit;
    };
    const bool now = m.now & bit, pressed = m.pressed & bit;
    if (held & bit) {
      if (!now || (m.released & bit))
        send(false);
      if (now && !(held & bit))
        send(true);
    } else if (now || pressed)
      send(true); // one that is up again already goes up at the next pump
  }
  static int wheel;
  wheel += m.wheel;
  if (wheel) { // one step a picture: the engine sees one press however far it turned
    push(SDL_EVENT_MOUSE_WHEEL)->wheel.y = wheel > 0 ? 1 : -1;
    wheel += wheel > 0 ? -1 : 1;
    if (abs(wheel) > 4)
      wheel = 0;
  }
}

void pump() {
  static long frame = -1;
  const bool flying = d3_game_frame() != frame; // a picture of the flight since the last time, or a menu
  frame = d3_game_frame();
  d3_host_progress(); // menus, briefings, films and questions wait here for the player: no picture of the flight, no read
  if (d3_host_leaving()) {
    d3_host_log("the power button: the end");
    d3_host_exit(0);
  }
  if (!flying)
    d3_mix_menu();
  pump_keys();
  pump_pad(flying);
  pump_mouse(flying);
}
} // namespace

extern "C" {
void SDL_PumpEvents(void) {}
bool SDL_PollEvent(SDL_Event *e) {
  static bool pumped;
  if (next == count) {
    next = count = 0;
    if (!pumped)
      pump();
    pumped = !pumped;
    if (!count)
      return pumped = false;
  }
  *e = events[next++];
  return true;
}

// One pad that is always there: the engine looks for it once, before the USB host is up. Its axes in the order that the
// game has its own bindings for: X and Y turn, Z is the throttle, R (bank) stays in the middle, U slides.
SDL_JoystickID *SDL_GetJoysticks(int *n) {
  *n = 1;
  return (SDL_JoystickID *)calloc(2, sizeof(SDL_JoystickID));
}
SDL_Joystick *SDL_OpenJoystick(SDL_JoystickID id) { return id == 0 ? (SDL_Joystick *)&pad : nullptr; }
void SDL_CloseJoystick(SDL_Joystick *) {}
const char *SDL_GetJoystickNameForID(SDL_JoystickID) { return "USB gamepad"; }
int SDL_GetNumJoystickAxes(SDL_Joystick *) { return 5; }
int SDL_GetNumJoystickButtons(SDL_Joystick *) { return 14; } // the engine takes numbers below this only
int SDL_GetNumJoystickHats(SDL_Joystick *) { return 1; }
Sint16 SDL_GetJoystickAxis(SDL_Joystick *, int axis) {
  stick_asked = true;
  const int16_t v[5] = {pad.rx, pad.ry, pad.ly, 0, pad.lx};
  return v[axis];
}
bool SDL_GetJoystickButton(SDL_Joystick *, int button) { return pad_buttons >> button & 1; }
Uint8 SDL_GetJoystickHat(SDL_Joystick *, int) {
  const unsigned b = pad.now | pad.pressed;
  Uint8 h = 0;
  h |= b >> D3_PAD_UP & 1 ? SDL_HAT_UP : b >> D3_PAD_DOWN & 1 ? SDL_HAT_DOWN : 0;
  h |= b >> D3_PAD_LEFT & 1 ? SDL_HAT_LEFT : b >> D3_PAD_RIGHT & 1 ? SDL_HAT_RIGHT : 0;
  return h;
}
}
#endif
