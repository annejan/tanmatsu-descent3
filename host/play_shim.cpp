// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The badge around port/play on the PC, for the play build (host/build.sh play). The real d3_input.c and d3_sound.c run
// in it, on their own threads. keys.txt in the run's folder plays the person: it puts into the BSP's queue what the
// badge puts there, with its scancode and its navigation event, and moves a USB mouse and pad. One step a line:
//   wait <ms>              until <text> [<s>]     the log has a new line with this text
//   key <hex> down|up      tap <hex> [<ms>]       PC set 1; a space bar: space L|M|R down|up, bar L|M|R [<ms>]
//   type <text>            volume up|down         power
//   mouse <dx> <dy> <buttons> [<wheel>]           pad <lx> <ly> <rx> <ry> <buttons, hex, by D3_PAD_*>
//   pic <name>             the picture on the panel now, to <name>.ppm
// The speaker takes sound at 45000 Hz where 44100 were asked for, as a badge can, and keeps it in speaker.raw.
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <pthread.h>
#include <string>
#include <unistd.h>
#include <vector>

#include "d3_play.h"
extern "C" {
#include "badge_hid_host.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "tpk_audio.h"
void d3_tanmatsu_quit(void) __attribute__((noreturn));
}
void shim_show_picture(const char *name); // host_main.cpp

// ---- the log ----
static std::mutex log_lock;
static std::condition_variable log_more;
static std::deque<std::string> log_new; // since the script last looked
void shim_log_line(const char *line) {
  std::lock_guard<std::mutex> l(log_lock);
  printf("%9.3f %s\n", d3_host_us() / 1e6, line);
  log_new.push_back(line);
  if (log_new.size() > 2000)
    log_new.pop_front();
  log_more.notify_all();
}
extern "C" void shim_log(char level, const char *tag, const char *format, ...) {
  char line[400];
  int n = snprintf(line, sizeof line, "%c (%s) ", level, tag);
  va_list a;
  va_start(a, format);
  vsnprintf(line + n, sizeof line - n, format, a);
  va_end(a);
  shim_log_line(line);
}
// The badge's panel and heap (play/d3_refresh.c) are not here
extern "C" void d3_refresh_note(char *text, size_t size) { snprintf(text, size, "no panel"); }
extern "C" void d3_refresh_walk(bool) {}
extern "C" const char *esp_err_to_name(esp_err_t e) { return e ? "error" : "ESP_OK"; }

// ---- FreeRTOS ----
struct shim_queue {
  std::mutex lock;
  std::condition_variable more;
  std::deque<std::vector<char>> items;
  unsigned length, size;
};
extern "C" {
QueueHandle_t xQueueCreate(unsigned length, unsigned size) {
  shim_queue *q = new shim_queue;
  q->length = length, q->size = size;
  return q;
}
BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t) {
  std::lock_guard<std::mutex> l(q->lock);
  if (q->items.size() >= q->length)
    return 0;
  q->items.emplace_back((const char *)item, (const char *)item + q->size);
  q->more.notify_one();
  return pdTRUE;
}
static BaseType_t take(QueueHandle_t q, void *item, TickType_t wait, bool keep) {
  std::unique_lock<std::mutex> l(q->lock);
  if (!q->more.wait_for(l, std::chrono::milliseconds(wait), [q] { return !q->items.empty(); }))
    return 0;
  memcpy(item, q->items.front().data(), q->size);
  if (!keep)
    q->items.pop_front();
  return pdTRUE;
}
BaseType_t xQueueReceive(QueueHandle_t q, void *item, TickType_t wait) { return take(q, item, wait, false); }
BaseType_t xQueuePeek(QueueHandle_t q, void *item, TickType_t wait) { return take(q, item, wait, true); }
void xQueueReset(QueueHandle_t q) {
  std::lock_guard<std::mutex> l(q->lock);
  q->items.clear();
}
struct Start {
  void (*f)(void *);
  void *arg;
};
BaseType_t xTaskCreatePinnedToCore(void (*f)(void *), const char *, unsigned, void *arg, int, TaskHandle_t *out, int) {
  pthread_t t;
  pthread_create(&t, nullptr, [](void *p) -> void * {
    const Start s = *(Start *)p;
    delete (Start *)p;
    s.f(s.arg);
    return nullptr;
  }, new Start{f, arg});
  if (out)
    *out = (TaskHandle_t)t;
  return pdPASS;
}
void vTaskDelete(TaskHandle_t t) {
  if (!t || (pthread_t)t == pthread_self())
    pthread_exit(nullptr);
  pthread_cancel((pthread_t)t);
}
void vTaskDelay(TickType_t ticks) { usleep(ticks * 1000); }
TaskHandle_t xTaskGetCurrentTaskHandle(void) { return (TaskHandle_t)pthread_self(); }
TaskHandle_t xTaskGetHandle(const char *) { return (TaskHandle_t)pthread_self(); } // only for its priority
void vTaskPrioritySet(TaskHandle_t, unsigned) {}

// ---- the badge ----
static QueueHandle_t bsp;
esp_err_t bsp_input_get_queue(QueueHandle_t *out) {
  if (!bsp)
    bsp = xQueueCreate(32, sizeof(bsp_input_event_t));
  *out = bsp;
  return ESP_OK;
}
esp_err_t bsp_power_set_usb_host_boost_enabled(bool) { return ESP_OK; }
esp_err_t badge_hid_init(QueueHandle_t) { return ESP_OK; }
esp_err_t badge_hid_deinit(void) { return ESP_OK; }
static std::mutex hid_lock;
static badge_hid_state_t hid;
void badge_hid_get_state(badge_hid_state_t *out) {
  std::lock_guard<std::mutex> l(hid_lock);
  *out = hid;
}
void badge_hid_take_state(badge_hid_state_t *out, bool mouse, bool pad) {
  std::lock_guard<std::mutex> l(hid_lock);
  *out = hid;
  if (mouse)
    hid.mouse_pressed = hid.mouse_released = 0;
  if (pad)
    hid.gamepad_pressed = hid.gamepad_released = 0;
}
void d3_tanmatsu_quit(void) {
  shim_log_line("Quitting to the launcher");
  d3_host_exit(0);
}

static int volume = 100;
static tpk_audio_fill_cb_t fill;
static FILE *speaker;
static void speaker_task(void *) {
  int16_t block[512 * 2];
  int64_t at = d3_host_us();
  for (;;) {
    fill(block, 512);
    fwrite(block, 4, 512, speaker);
    at += 512 * 1000000ll / 45000;
    const int64_t wait = at - d3_host_us();
    if (wait > 0)
      usleep(wait);
  }
}
esp_err_t tpk_audio_start(tpk_audio_fill_cb_t f) {
  fill = f;
  speaker = fopen((std::string(d3_host_dir()) + "/speaker.raw").c_str(), "wb");
  xTaskCreatePinnedToCore(speaker_task, "speaker", 0, nullptr, 0, nullptr, 1);
  return ESP_OK;
}
void tpk_audio_stop(void) {}
void tpk_audio_set_volume(int v) { volume = v < 0 ? 0 : v > 100 ? 100 : v; }
int tpk_audio_get_volume(void) { return volume; }
}

// ---- the person ----
static void send(const bsp_input_event_t &e) {
  if (xQueueSend(bsp, &e, 0) != pdTRUE)
    shim_log_line("keys.txt: the BSP's queue is full, an event is lost");
}
static void scancode(unsigned code, bool down) {
  bsp_input_event_t e{};
  e.type = INPUT_EVENT_TYPE_SCANCODE;
  e.args_scancode.scancode = (bsp_input_scancode_t)(code | (down ? 0 : BSP_INPUT_SCANCODE_RELEASE_MODIFIER));
  send(e);
}
static void navigation(bsp_input_navigation_key_t key, bool down) {
  bsp_input_event_t e{};
  e.type = INPUT_EVENT_TYPE_NAVIGATION;
  e.args_navigation.key = key, e.args_navigation.state = down;
  send(e);
}
static void space(char which, bool down) {
  scancode(BSP_INPUT_SCANCODE_SPACE, down);
  navigation(which == 'L'   ? BSP_INPUT_NAVIGATION_KEY_SPACE_L
             : which == 'M' ? BSP_INPUT_NAVIGATION_KEY_SPACE_M
                            : BSP_INPUT_NAVIGATION_KEY_SPACE_R,
             down);
}
static void until(const std::string &text, int seconds) {
  std::unique_lock<std::mutex> l(log_lock);
  const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
  for (;;) {
    while (!log_new.empty()) {
      const bool found = log_new.front().find(text) != std::string::npos && log_new.front().compare(0, 9, "keys.txt:");
      log_new.pop_front();
      if (found)
        return;
    }
    if (log_more.wait_until(l, end) == std::cv_status::timeout) {
      shim_show_picture("never");
      printf("keys.txt: NEVER CAME: %s\n", text.c_str());
      fflush(nullptr);
      _exit(3);
    }
  }
}
static void person(void *) {
  FILE *f = fopen((std::string(d3_host_dir()) + "/keys.txt").c_str(), "r");
  char line[300], a[200], b[200];
  static const char codes[] = "\1\1" "1234567890-=\1\1qwertyuiop[]\1\1asdfghjkl;'`\1\\zxcvbnm,./";
  while (f && fgets(line, sizeof line, f)) {
    line[strcspn(line, "\n")] = 0;
    if (!*line || *line == '#')
      continue;
    shim_log_line((std::string("keys.txt: ") + line).c_str());
    int x = 0, y = 0, z = 0, w = 0, ms = 80;
    unsigned n = 0;
    if (sscanf(line, "wait %d", &x) == 1)
      usleep(x * 1000);
    else if (!strncmp(line, "until ", 6)) {
      x = 60;
      std::string text = line + 6;
      if (const size_t i = text.rfind(" @"); i != std::string::npos)
        x = atoi(text.c_str() + i + 2), text.resize(i);
      until(text, x);
    } else if (sscanf(line, "key %x %s", &n, b) == 2)
      scancode(n, *b == 'd');
    else if (sscanf(line, "tap %x %d", &n, &ms) >= 1)
      scancode(n, true), usleep(ms * 1000), scancode(n, false), usleep(120000);
    else if (sscanf(line, "space %1s %s", a, b) == 2)
      space(*a, *b == 'd');
    else if (sscanf(line, "bar %1s %d", a, &ms) >= 1)
      space(*a, true), usleep(ms * 1000), space(*a, false), usleep(120000);
    else if (!strncmp(line, "type ", 5)) {
      for (const char *c = line + 5; *c; c++) {
        if (*c == ' ')
          space('M', true), usleep(60000), space('M', false);
        else if (const char *p = strchr(codes, *c))
          scancode(p - codes, true), usleep(60000), scancode(p - codes, false);
        usleep(60000);
      }
    } else if (sscanf(line, "volume %s", a) == 1) {
      navigation(*a == 'u' ? BSP_INPUT_NAVIGATION_KEY_VOLUME_UP : BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN, true);
      navigation(*a == 'u' ? BSP_INPUT_NAVIGATION_KEY_VOLUME_UP : BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN, false);
    } else if (!strcmp(line, "power")) {
      bsp_input_event_t e{};
      e.type = INPUT_EVENT_TYPE_ACTION;
      e.args_action.type = BSP_INPUT_ACTION_TYPE_POWER_BUTTON, e.args_action.state = true;
      send(e);
    } else if (sscanf(line, "mouse %d %d %x %d", &x, &y, &n, &z) >= 3) {
      std::lock_guard<std::mutex> l(hid_lock);
      const unsigned was = hid.mouse.buttons.val;
      hid.mouse_seen = true, hid.sequence++;
      hid.mouse_x += x, hid.mouse_y += y, hid.mouse_scroll += z;
      hid.mouse.buttons.val = n;
      hid.mouse_pressed |= n & ~was, hid.mouse_released |= was & ~n;
    } else if (sscanf(line, "pad %d %d %d %d %x", &x, &y, &z, &w, &n) == 5) {
      std::lock_guard<std::mutex> l(hid_lock);
      gamepad_report_t &g = hid.gamepad;
      hid.gamepad_seen = g.valid = true, hid.sequence++;
      g.lx = x, g.ly = y, g.rx = z, g.ry = w;
      const auto on = [&](int i) { return n >> i & 1; };
      g.buttons.a = on(D3_PAD_A), g.buttons.b = on(D3_PAD_B), g.buttons.x = on(D3_PAD_X), g.buttons.y = on(D3_PAD_Y);
      g.buttons.l1 = on(D3_PAD_L1), g.buttons.r1 = on(D3_PAD_R1), g.buttons.l2 = on(D3_PAD_L2), g.buttons.r2 = on(D3_PAD_R2);
      g.buttons.select = on(D3_PAD_SELECT), g.buttons.start = on(D3_PAD_START);
      g.buttons.l3 = on(D3_PAD_L3), g.buttons.r3 = on(D3_PAD_R3);
      g.dpad_up = on(D3_PAD_UP), g.dpad_down = on(D3_PAD_DOWN), g.dpad_left = on(D3_PAD_LEFT), g.dpad_right = on(D3_PAD_RIGHT);
    } else if (sscanf(line, "pic %s", a) == 1)
      shim_show_picture(a);
    else
      shim_log_line("keys.txt: NOT UNDERSTOOD");
  }
}
void shim_start() {
  if (!access((std::string(d3_host_dir()) + "/keytest/keys.txt").c_str(), R_OK)) // the badge's own player of keys
    d3_keys_prepare(), d3_keys_start();
  d3_sound_start();
  d3_input_start();
  xTaskCreatePinnedToCore(person, "person", 0, nullptr, 0, nullptr, 1);
  xTaskCreatePinnedToCore([](void *) {
    for (;;)
      sleep(10), d3_input_log(), d3_sound_log();
  }, "heartbeat", 0, nullptr, 0, nullptr, 1);
}
