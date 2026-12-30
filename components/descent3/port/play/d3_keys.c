// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A test with nobody at the badge (make build RELEASE=1 KEYS_TEST=1): it plays keytest/keys.txt from the game's folder.
// Its keys go into the BSP's queue as the badge's own do, so d3_input.c, the menus and the game cannot tell them apart.
// Pilots and saves are in keytest/user, away from the player's. keytest/result.txt gets the outcome. One step a line:
//   wait <ms>             until <text> [@<s>]     the engine's log has a new line with this text; else the test ends
//   mark                  the next "until" looks at lines from here on
//   leave <hex> <text> @<s>  taps the key, unless the text came since the mark, and waits for the text: to leave a
//                         briefing that may have closed by itself
//   key <hex> down|up     tap <hex> [<ms>]        PC set 1
//   bar L|M|R [<ms>]      type <text>             power          the power button
//   pad <hex> [<ms>]      taps these buttons of a pad (1 << D3_PAD_*); "pad off": the real one again
//   again                 leaves the game; the app starts again and plays the next file: keys2.txt after keys.txt, ...
//   settings              a line in result.txt: the last "settings:" line of the engine, which it writes in flight
//   note <text>           a line in result.txt: pictures a second since the last note, free memory, the longest
//                         time without a sign of life to the stall detector, the last "ship:" line
//   walk on|off           asks for the largest free block at every heartbeat and report, as play9 did
//   level end             the level is won, as its script says it after the last goal
//   file <path>           a line in result.txt: a file's size and whether a save's end mark is there
//   pic <name>            the picture on the panel, to keytest/<name>.565
// host/play_shim.cpp runs this same file on the PC.
#if defined(D3_KEYS_TEST) || !defined(ESP_PLATFORM)
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bsp/input.h"
#include "d3_play.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char TAG[] = "keys";

#define DEFAULT_WAIT_S 60
#define LIMIT_S        780  // the whole test

static QueueHandle_t queue;
static char          folder[80];
static FILE*         result;

// ---- The engine's log, for "until" ----
#define LINES 64
static char        line_ring[LINES][160];
static atomic_uint lines_in;
static unsigned    lines_seen;
static char        ship[200], settings[160];

// Called by the engine's thread
void d3_keys_log(const char* line) {
    if (strncmp(line, "ship: ", 6) == 0) {
        strlcpy(ship, line + 6, sizeof(ship));
    }
    if (strncmp(line, "settings: ", 10) == 0) {
        strlcpy(settings, line, sizeof(settings));
    }
    const unsigned n = atomic_load(&lines_in);
    strlcpy(line_ring[n % LINES], line, sizeof(line_ring[0]));
    atomic_store(&lines_in, n + 1);
}

// Waits, and keeps the lowest free memory since the last note
static size_t low = SIZE_MAX;
static void   pause_ms(int ms) {
    const int64_t end = d3_host_us() + ms * 1000ll;
    do {
        d3_host_memory_t m;
        d3_host_memory(&m);
        low = m.psram_free < low ? m.psram_free : low;
        vTaskDelay(pdMS_TO_TICKS(20));
    } while (d3_host_us() < end);
}

static bool until(const char* text, int seconds) {
    const int64_t end = d3_host_us() + seconds * 1000000ll;
    do {
        const unsigned n = atomic_load(&lines_in);
        if (n - lines_seen > LINES) {
            lines_seen = n - LINES;
        }
        while (lines_seen != n) {
            if (strstr(line_ring[lines_seen++ % LINES], text) != NULL) {
                return true;
            }
        }
        pause_ms(1);
    } while (d3_host_us() < end);
    return false;
}

// ---- The outcome ----
static void say(const char* format, ...) {
    char    line[520];
    va_list a;
    va_start(a, format);
    vsnprintf(line, sizeof(line), format, a);
    va_end(a);
    ESP_LOGI(TAG, "%s", line);
    if (result != NULL) {
        fprintf(result, "%.1f %s\n", (double)d3_host_us() / 1e6, line);
        fflush(result);
        fsync(fileno(result));
    }
}

static void note(const char* text) {
    static unsigned pictures;
    static int64_t  at;
    const unsigned  now_pictures = d3_keys_pictures();
    const int64_t   now          = d3_host_us();
    d3_host_memory_t m;
    d3_host_memory(&m);
    char refresh[120];
    d3_refresh_note(refresh, sizeof(refresh));
    say("%s: %u pictures in %.1f s, %.1f a second; PSRAM free %d kB, lowest here %d, of all %d; quiet for %.1f s; %s; %s", text, now_pictures - pictures,
        (double)(now - at) / 1e6, (now_pictures - pictures) * 1e6 / (double)(now - at + 1), (int)m.psram_free / 1024, (int)low / 1024,
        (int)m.psram_lowest / 1024, (double)d3_keys_quiet_us() / 1e6, refresh, ship);
    low      = SIZE_MAX;
    pictures = now_pictures;
    at       = now;
}

static void file(const char* name) {
    char path[200], end[8] = "";
    snprintf(path, sizeof(path), "%s/%s", folder, name);
    FILE* f    = fopen(path, "rb");
    long  size = -1;
    if (f != NULL) {
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fseek(f, size > 8 ? size - 8 : 0, SEEK_SET);
        fread(end, 1, sizeof(end), f);
        fclose(f);
    }
    say("file %s: %ld bytes%s", name, size, memcmp(end, "D3SAVEOK", 8) == 0 ? ", with the end mark" : "");
}

// ---- The keys ----
static void send(const bsp_input_event_t* e) {
    if (xQueueSend(queue, e, 0) != pdTRUE) {
        say("LOST: the BSP's queue is full");
    }
}
static void scancode(unsigned code, bool down) {
    bsp_input_event_t e = {.type = INPUT_EVENT_TYPE_SCANCODE};
    e.args_scancode.scancode = (bsp_input_scancode_t)(code | (down ? 0 : BSP_INPUT_SCANCODE_RELEASE_MODIFIER));
    send(&e);
}
static void bar(char which, bool down) {
    scancode(BSP_INPUT_SCANCODE_SPACE, down);
    bsp_input_event_t e = {.type = INPUT_EVENT_TYPE_NAVIGATION};
    e.args_navigation.key = which == 'L'   ? BSP_INPUT_NAVIGATION_KEY_SPACE_L
                            : which == 'M' ? BSP_INPUT_NAVIGATION_KEY_SPACE_M
                                           : BSP_INPUT_NAVIGATION_KEY_SPACE_R;
    e.args_navigation.state = down;
    send(&e);
}
static void tap(unsigned code, int ms) {
    scancode(code, true);
    vTaskDelay(pdMS_TO_TICKS(ms));
    scancode(code, false);
    vTaskDelay(pdMS_TO_TICKS(150));
}
static atomic_bool level_end;
bool d3_keys_level_ends(void) {  // asked by the engine at each frame (port/plugin/d3_main.cpp, only in this test's build)
    return atomic_exchange(&level_end, false);
}
static void power(void) {
    bsp_input_event_t e = {.type = INPUT_EVENT_TYPE_ACTION};
    e.args_action.type  = BSP_INPUT_ACTION_TYPE_POWER_BUTTON;
    e.args_action.state = true;
    send(&e);
}

// keytest/next.txt holds the number of the file for the next start. It goes away when it is read, so that a crash ends the row.
static int  round_now = 1;
static void next_round(void) {
    char path[160];
    snprintf(path, sizeof(path), "%s/next.txt", folder);
    FILE* f = fopen(path, "w");
    if (f == NULL) {
        say("NO next.txt");
        power();
        return;
    }
    fprintf(f, "%d\n", round_now + 1);
    fclose(f);
    say("start %d ends", round_now);
    d3_keys_again();
}

static bool step(char* line) {
    static const char codes[] = "\1\1" "1234567890-=\1\1qwertyuiop[]\1\1asdfghjkl;'`\1\\zxcvbnm,./";
    char              a[100], b[8];
    char              path[200];
    unsigned          n;
    int               ms = 100;
    if (sscanf(line, "wait %d", &ms) == 1) {
        pause_ms(ms);
    } else if (strncmp(line, "until ", 6) == 0) {
        char* at = strstr(line, " @");
        ms       = at != NULL ? atoi(at + 2) : DEFAULT_WAIT_S;
        if (at != NULL) {
            *at = 0;
        }
        if (!until(line + 6, ms)) {
            say("NEVER CAME in %d s: %s", ms, line + 6);
            return false;
        }
    } else if (sscanf(line, "leave %x %99[^@]@%d", &n, a, &ms) == 3) {
        a[strcspn(a, "\r\n")] = 0;
        a[strlen(a) - 1] = 0;  // the space before the @
        if (until(a, 0)) {
            say("it was left before the key: %s", a);
        } else {
            tap(n, 100);
            if (!until(a, ms)) {
                say("NEVER CAME in %d s: %s", ms, a);
                return false;
            }
        }
    } else if (sscanf(line, "key %x %7s", &n, b) == 2) {
        scancode(n, b[0] == 'd');
    } else if (sscanf(line, "tap %x %d", &n, &ms) >= 1) {
        tap(n, ms);
    } else if (sscanf(line, "bar %1s %d", b, &ms) >= 1) {
        bar(b[0], true);
        vTaskDelay(pdMS_TO_TICKS(ms));
        bar(b[0], false);
        vTaskDelay(pdMS_TO_TICKS(150));
    } else if (strcmp(line, "pad off") == 0) {
        d3_input_test_pad(-1);
    } else if (sscanf(line, "pad %x %d", &n, &ms) >= 1) {
        d3_input_test_pad((int)n);
        vTaskDelay(pdMS_TO_TICKS(ms));
        d3_input_test_pad(0);
        vTaskDelay(pdMS_TO_TICKS(150));
    } else if (strncmp(line, "type ", 5) == 0) {
        for (const char* c = line + 5; *c; c++) {
            const char* p = strchr(codes, *c);
            if (p != NULL) {
                tap((unsigned)(p - codes), 100);
            }
        }
    } else if (strncmp(line, "note ", 5) == 0) {
        note(line + 5);
    } else if (sscanf(line, "file %99s", a) == 1) {
        file(a);
    } else if (sscanf(line, "pic %99s", a) == 1) {
        snprintf(path, sizeof(path), "%s/%s.565", folder, a);
        d3_keys_picture(path);
    } else if (strcmp(line, "mark") == 0) {
        lines_seen = atomic_load(&lines_in);
    } else if (strcmp(line, "walk on") == 0 || strcmp(line, "walk off") == 0) {
        d3_refresh_walk(line[6] == 'n');
    } else if (strcmp(line, "level end") == 0) {
        atomic_store(&level_end, true);
    } else if (strcmp(line, "again") == 0) {
        next_round();
    } else if (strcmp(line, "settings") == 0) {
        say("%s", settings[0] != 0 ? settings : "NO settings line yet");
    } else if (strcmp(line, "power") == 0) {
        power();
    } else {
        say("NOT UNDERSTOOD: %s", line);
        return false;
    }
    return true;
}

static void player(void* arg) {
    FILE*         f     = arg;
    char          line[160];
    const int64_t begin = d3_host_us();
    bool          ok    = true;
    say("the test starts");
    while (ok && fgets(line, sizeof(line), f) != NULL) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == 0 || line[0] == '#') {
            continue;
        }
        ESP_LOGI(TAG, "%s", line);
        ok = step(line);
        if (ok && d3_host_us() - begin > LIMIT_S * 1000000ll) {
            say("TOO LONG: %s", line);
            ok = false;
        }
    }
    fclose(f);
    if (ok) {
        say("the test is at its end");
    } else {
        note("stopped");
        char path[100];
        snprintf(path, sizeof(path), "%s/stopped.565", folder);
        d3_keys_picture(path);
        power();
    }
    vTaskDelete(NULL);
}

void d3_keys_prepare(void) {
    char path[160];
    snprintf(folder, sizeof(folder), "%s/keytest", d3_host_own_dir());
    mkdir(folder, 0777);
    snprintf(path, sizeof(path), "%s/user", folder);
    mkdir(path, 0777);
    setenv("D3_USER", path, 1);  // read by the engine when it starts
    setenv("D3_SHIP", "1", 1);
    snprintf(path, sizeof(path), "%s/user/savegame", folder);
    mkdir(path, 0777);
}

void d3_keys_start(void) {
    char path[160];
    snprintf(path, sizeof(path), "%s/next.txt", folder);
    FILE* f = fopen(path, "r");
    if (f != NULL) {
        if (fscanf(f, "%d", &round_now) != 1 || round_now < 1) {
            round_now = 1;
        }
        fclose(f);
        remove(path);
    }
    char number[12] = "";
    if (round_now > 1) {
        snprintf(number, sizeof(number), "%d", round_now);
    }
    snprintf(path, sizeof(path), "%s/keys%s.txt", folder, number);
    f = fopen(path, "r");
    if (f == NULL || bsp_input_get_queue(&queue) != ESP_OK) {
        ESP_LOGE(TAG, "No %s", path);
        return;
    }
    snprintf(path, sizeof(path), "%s/result.txt", folder);
    result = fopen(path, round_now > 1 ? "a" : "w");
    // As the BSP's task that sends the keys: above the game and the drawing (d3_app.c, raise_key_tasks())
    xTaskCreatePinnedToCore(player, "d3-keys", 8192, f, 7, NULL, 1);
}
#endif
