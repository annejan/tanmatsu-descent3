// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The engine's task on the badge, the services it asks for (d3_host.h), a
// heartbeat, and the way back to the launcher. From tanmatsu-rct's rct_app.c.

#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bsp/device.h"
#include "bsp/input.h"
#ifdef D3_PLAY
#include "d3_play.h"
#endif
#include "d3_host.h"
#include "d3_tanmatsu.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"
#include "tpk_start.h"
#include "unpack.h"

static const char TAG[] = "d3";

// The PC build used 76 KB, while a level loads.
#define STACK_PSRAM     (256 * 1024)
#ifdef D3_KEYS_TEST
#define DEFAULT_LIMIT_S 840  // above LIMIT_S of d3_keys.c, which ends a test that goes wrong but still runs
#else
#define DEFAULT_LIMIT_S 420
#endif
#define QUIT_TIMEOUT_US 10000000

#ifdef D3_PLAY
#define D3_LOADING "Descent 3 is starting..."
#else
#define D3_LOADING "Loading the level: this takes a minute or more"
#endif

static TaskHandle_t       game_task;
static bool               stack_internal, profiling;
static esp_timer_handle_t guard;

// ---- What the engine asks for ----
const char* d3_host_dir(void) {
    return D3_GAME_DIR;
}
const char* d3_host_own_dir(void) {
    return D3_OWN_DIR;
}
int* d3_errno(void) {
    return &errno;
}
int64_t d3_host_us(void) {
    return esp_timer_get_time();
}
void d3_host_sleep_ms(int ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}
void d3_host_log(const char* line) {
#ifdef D3_KEYS_TEST
    d3_keys_log(line);
#endif
    // The log on the card cuts a line at 256 characters
    size_t n = strlen(line);
    while (n > 200) {
        size_t k = 200;
        while (k > 100 && line[k] != ' ') {
            k--;
        }
        ESP_LOGI(TAG, "%.*s", (int)k, line);
        line += k;
        n -= k;
    }
    ESP_LOGI(TAG, "%s", line);
}
void d3_host_log_sync(void) {
    tpk_sdlog_sync();
}
#ifdef D3_KEYS_TEST
static volatile int64_t alive_at, quiet_longest;
int64_t d3_keys_quiet_us(void) {
    const int64_t now = d3_host_us() - alive_at, longest = quiet_longest > now ? quiet_longest : now;
    quiet_longest = 0;
    return longest;
}
#endif
void d3_host_progress(void) {
#ifdef D3_KEYS_TEST
    const int64_t now = d3_host_us();
    if (now - alive_at > quiet_longest) {
        quiet_longest = now - alive_at;
    }
    alive_at = now;
#endif
    tpk_crashlog_progress();
}
// Free sizes only, never the largest free block: heap_caps_get_largest_free_block() and heap_caps_get_info() walk the
// whole heap with interrupts off, the panel's next refresh starts late, and the screen blinks light blue. play9 asked
// for it four times in 10 s.
void d3_host_memory(d3_host_memory_t* m) {
#ifdef D3_KEYS_TEST
    d3_keys_walk_heap();  // `walk on` in keys.txt: as play9 did
#endif
    m->psram_free      = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    m->psram_lowest    = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
    m->internal_free   = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    m->internal_lowest = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    m->stack_left      = game_task != NULL ? uxTaskGetStackHighWaterMark(game_task) : 0;
}
void d3_host_profile(bool on) {
    if (on) {
        ESP_LOGI(TAG, "Profiler on");
        profiling = true;
        tpk_profiler_start(game_task, 0);
    } else if (profiling) {
        profiling = false;
        tpk_profiler_stop(D3_OWN_DIR "/d3-profile.bin");
        ESP_LOGI(TAG, "Profile saved: d3-profile.bin");
    }
}
static void fatal(const char* message);

// ---- the drawing test (plugin/d3_draw.cpp) ----
void* d3_host_fast_memory(size_t n) {
    // At a cache line: the vector instructions load and store at multiples of 16 only
    return heap_caps_aligned_calloc(64, 1, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static TaskHandle_t      other_task;
static SemaphoreHandle_t other_done;
static void (*other_work)(void*);
static void* other_arg;
static void other_main(void* arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        other_work(other_arg);
        xSemaphoreGive(other_done);
    }
}
void d3_host_other_core_start(void (*work)(void*), void* arg) {
    if (other_task == NULL) {
        other_done = xSemaphoreCreateBinary();
        if (other_done == NULL || xTaskCreatePinnedToCore(other_main, "d3-draw", 8192, NULL, 4, &other_task, 1) != pdPASS) {
            fatal("No memory for the drawing task.");
        }
    }
    other_work = work;
    other_arg  = arg;
    xTaskNotifyGive(other_task);
}
void d3_host_other_core_wait(void) {
    xSemaphoreTake(other_done, portMAX_DELAY);
}
static bool panel_on;
bool d3_host_panel(uint16_t** buffers, int n, int w, int h, bool show) {
    for (int i = 0; i < n; i++) {
        if ((buffers[i] = tpk_display_alloc_buffer(w, h)) == NULL) {
            return false;
        }
    }
    if (show) {
        const esp_err_t e = tpk_display_init(w, h);
        ESP_LOGI(TAG, "Pictures of %d x %d on the panel: %s", w, h, esp_err_to_name(e));
        panel_on = e == ESP_OK;
    }
    return true;
}
#ifdef D3_KEYS_TEST
static const uint16_t* shown;
static int             shown_w, shown_h;
unsigned d3_keys_pictures(void) {
    tpk_display_stats_t t;
    tpk_display_get_stats(&t);
    return (unsigned)t.presented;
}
void d3_keys_again(void) {
    d3_tanmatsu_again();
}
void d3_keys_picture(const char* path) {
    if (shown != NULL) {
        tpk_display_dump_picture(path, shown, shown_w, shown_h, 0, false);
    }
}
#endif
void d3_host_show(const uint16_t* rgb565) {
#ifdef D3_KEYS_TEST
    shown = rgb565, shown_w = 400, shown_h = 240;
#endif
#ifdef D3_KEYS_TEST
    d3_refresh_picture();
#endif
    if (panel_on) {
        tpk_display_present_async(rgb565);
    }
}
#ifdef D3_PLAY
bool d3_host_panel_sizes(uint16_t** buffers, int n, int w, int h, int big_w, int big_h, bool show) {
    const size_t one = (size_t)w * h, big = (size_t)big_w * big_h, all = one * n > big ? one * n : big;
    uint16_t*    p   = one * 2 % 128 == 0 ? tpk_display_alloc_buffer(all / 16, 16) : NULL;
    for (int i = 0; i < n; i++) {
        buffers[i] = p + one * i;
    }
    const esp_err_t e = p != NULL && show ? tpk_display_init(w, h) : ESP_FAIL;
    ESP_LOGI(TAG, "Pictures of %d x %d and %d x %d on the panel: %s", w, h, big_w, big_h, esp_err_to_name(e));
    panel_on = e == ESP_OK;
    return p != NULL;
}
void d3_host_show_sized(const uint16_t* rgb565, int w, int h) {
#ifdef D3_KEYS_TEST
    shown = rgb565, shown_w = w, shown_h = h;
#endif
#ifdef D3_KEYS_TEST
    d3_refresh_picture();
#endif
    if (panel_on) {
        tpk_display_present_async_sized(rgb565, w, h, 0);
    }
}
#endif
bool d3_host_picture_busy(const uint16_t* rgb565) {
    return panel_on && tpk_display_picture_busy(rgb565);
}
void d3_host_picture(const uint16_t* rgb565, int w, int h, int number) {
    char path[64];
    snprintf(path, sizeof(path), D3_OWN_DIR "/pic%05d.565", number);
    tpk_display_dump_picture(path, rgb565, w, h, 0, false);
}

void d3_host_io(char mark) {
    tpk_profiler_io = mark == 'O'   ? TPK_PROFILER_IO_OPEN
                      : mark == 'S' ? TPK_PROFILER_IO_SEEK
                      : mark == 'R' ? TPK_PROFILER_IO_READ
                                    : TPK_PROFILER_IO_NONE;
}
void d3_host_status(const char* line) {
    if (panel_on) {  // the panel has the game's pictures
        return;
    }
    d3_screen_show(line, D3_FOOTER);
    d3_screen_end();
}
void d3_host_exit(int code) {
    ESP_LOGI(TAG, "The engine ended with %d", code);
    d3_tanmatsu_quit();
    for (;;) {
    }
}

// The engine counts on blocks that are zero (a robot's script reads a field
// that it never set): every malloc() is a calloc() here, operator new too.
void* __real_malloc(size_t size);
void* __wrap_malloc(size_t size) {
    return calloc(1, size ? size : 1);
}

static void alloc_failed(size_t size, uint32_t caps, const char* function) {
    ESP_LOGE(TAG, "No memory for %u bytes (caps 0x%x, %s): PSRAM %u free, internal %u", (unsigned)size,
             (unsigned)caps, function, (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}

// The BSP's task that reads the badge's keys and the short press of the power button has priority 0: it runs only while
// a core has nothing to do, and with the engine on one core and the drawing on both that is never. It asks which keys are
// down now, so a press that is over is lost. Volume down comes by way of the timer task, priority 1. Both go above the
// game (5) and the drawing (4), under the panel's task (8). They wait almost all the time. After tanmatsu-jazz2's
// j2_input.c, where no key came in until this was done.
static TaskHandle_t key_task;
static void raise_key_tasks(void) {
    char name[configMAX_TASK_NAME_LEN];  // FreeRTOS keeps the first configMAX_TASK_NAME_LEN - 1 characters of a name
    strlcpy(name, "Tanmatsu coprocessor interrupt task", sizeof(name));
    key_task = xTaskGetHandle(name);
    if (key_task != NULL) {
        vTaskPrioritySet(key_task, 7);
    } else {
        ESP_LOGE(TAG, "No task \"%s\": keys can get lost", name);
    }
    vTaskPrioritySet(xTimerGetTimerDaemonTaskHandle(), 7);
}

// Every 10 s, also while a level loads or when the engine hangs.
static void heartbeat_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        d3_host_memory_t m;
        d3_host_memory(&m);
        ESP_LOGI(TAG, "alive: PSRAM %u free (lowest %u), internal %u free (lowest %u), stack left %u (%s)",
                 (unsigned)m.psram_free, (unsigned)m.psram_lowest, (unsigned)m.internal_free,
                 (unsigned)m.internal_lowest, (unsigned)m.stack_left,
                 stack_internal ? "internal RAM" : "PSRAM");
#ifdef D3_PLAY
        d3_input_log();
        d3_sound_log();
#ifdef D3_KEYS_TEST
        ESP_LOGI(TAG, "the task that reads the keys has priority %u", key_task != NULL ? (unsigned)uxTaskPriorityGet(key_task) : 0u);
        d3_refresh_log();
#endif
#else
        // This build has no controls: the events are only counted, to see that they come in while both cores work
        QueueHandle_t     events = NULL;
        bsp_input_event_t event;
        unsigned          n = 0;
        if (bsp_input_get_queue(&events) == ESP_OK) {
            while (xQueueReceive(events, &event, 0) == pdTRUE) {
                n++;
            }
        }
        ESP_LOGI(TAG, "%u key events in 10 s (the queue holds 32), keyboard task has priority %u", n,
                 key_task != NULL ? (unsigned)uxTaskPriorityGet(key_task) : 0u);
#endif
        tpk_sdlog_sync();
    }
}

static void fatal(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    tpk_start_step_limit("message", 30);  // no effect once the start is over
    tpk_sdlog_flush();
    d3_screen_show(message, "Goes back to the launcher in 10 s");
    vTaskDelay(pdMS_TO_TICKS(10000));
    d3_tanmatsu_quit();
}

static void unpack_progress(const char* name, unsigned percent) {
    tpk_crashlog_progress();
    d3_screen_progress("Unpacking the game files...", name, percent);
}

#ifdef D3_PLAY
// What the player has to put on the card, and the engine's own library
static bool files_there(char* error, size_t error_size) {
    static const char* const files[] = {"d3.hog", "ppics.hog", "missions/d3.mn3", "missions/d3_2.mn3"};
    char                     path[96];
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        snprintf(path, sizeof(path), D3_GAME_DIR "/%s", files[i]);
        if (access(path, R_OK) != 0) {
            snprintf(error, error_size, "A file of the game is missing:\n%s\n\nCopy it from your own copy of\nDescent 3. The app's page has the list.",
                     path);
            return false;
        }
    }
    static const char* const dirs[] = {D3_APP_DIRS, D3_OWN_DIR};
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        snprintf(path, sizeof(path), "%s/" D3_LIBRARY, dirs[i]);
        if (access(path, R_OK) == 0) {
            return true;
        }
    }
    snprintf(error, error_size, "A file of the app is missing:\n" D3_LIBRARY "\n\nCopy it to the folder\n" D3_GAME_DIR);
    return false;
}
#endif

static void game_main(void* arg) {
    (void)arg;
    game_task = xTaskGetCurrentTaskHandle();
    // Unpacking takes minutes: the stall detector looks after it, by unpack_progress()
    tpk_start_step_limit("game files", 0);
    mkdir(D3_GAME_DIR, 0777);
    mkdir(D3_OWN_DIR, 0777);
    mkdir(D3_OWN_DIR "/tmp", 0777);
    mkdir(D3_OWN_DIR "/user", 0777);
    // The card folder comes as one .tgz (tools/cardfolder.py)
    const int64_t t0       = esp_timer_get_time();
    const int     unpacked = d3_unpack_archives(D3_GAME_DIR, unpack_progress);
    if (unpacked < 0) {
        fatal(d3_unpack_error());
    }
    if (unpacked > 0) {
        ESP_LOGI(TAG, "Unpacked %d archives in %d s", unpacked, (int)((esp_timer_get_time() - t0) / 1000000));
    }
    static char error[320];
#ifdef D3_PLAY
    if (!files_there(error, sizeof(error))) {
        fatal(error);
    }
#endif
    tpk_start_step_limit("engine file", 60);
    if (!d3_plugin_load(D3_PLUGIN, error, sizeof(error))) {
        fatal(error);
    }
    d3_screen_show(D3_LOADING, D3_FOOTER);
    d3_screen_end();
    d3_host_memory_t m;
    d3_host_memory(&m);
    ESP_LOGI(TAG, "Starting the engine: PSRAM %u free, internal %u free", (unsigned)m.psram_free,
             (unsigned)m.internal_free);
    tpk_sdlog_flush();
    tpk_start_done();  // from here the stall detector alone
    d3_host_exit(d3_plugin_run());
}

// STACK_INTERNAL_KB=<n> in d3run.txt: the engine's stack in internal RAM.
static unsigned internal_stack_kb(void) {
    FILE* f = fopen(D3_GAME_DIR "/d3run.txt", "r");
    char  line[256];
    int   kb = 0;
    while (f != NULL && fgets(line, sizeof(line), f) != NULL) {
        sscanf(line, "STACK_INTERNAL_KB=%d", &kb);
    }
    if (f != NULL) {
        fclose(f);
    }
    return kb > 0 && kb < 300 ? (unsigned)kb : 0;
}

void d3_tanmatsu_start(void) {
    heap_caps_register_failed_alloc_callback(alloc_failed);
    raise_key_tasks();
#ifdef D3_PLAY
    tpk_start_step("sound");
    d3_sound_start();
    tpk_start_step("controls");
    d3_input_start();
#ifdef D3_KEYS_TEST
    d3_keys_prepare();
    d3_keys_start();
#endif
#endif
    // Above the drawing (4), which can fill core 1
    xTaskCreatePinnedToCore(heartbeat_task, "d3-heartbeat", 5120, NULL, 5, NULL, 1);
    tpk_crashlog_watch();
    tpk_start_step("engine task");
    const unsigned kb = internal_stack_kb();
    if (kb && xTaskCreatePinnedToCoreWithCaps(game_main, "d3-game", kb * 1024, NULL, 5, NULL, 0,
                                              MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) == pdPASS) {
        stack_internal = true;
        return;
    }
    if (kb) {
        ESP_LOGW(TAG, "No %u KB of internal RAM for the stack: PSRAM", kb);
    }
    if (xTaskCreatePinnedToCoreWithCaps(game_main, "d3-game", STACK_PSRAM, NULL, 5, NULL, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        fatal("No memory for the engine's task.");
    }
}

// ---- The end ----
static bool again;  // this app starts again, not the launcher
static void restart_now(void* arg) {
    (void)arg;
    if (again) {
        esp_restart();
    }
    bsp_device_restart_to_launcher();
}

void d3_tanmatsu_quit(void) {
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    tpk_crashlog_pause(true);
    ESP_LOGI(TAG, "Quitting to the launcher");
    // When a step below hangs, the badge still goes back.
    const esp_timer_create_args_t args  = {.callback = restart_now, .name = "d3-quit"};
    esp_timer_handle_t            timer = NULL;
    if (esp_timer_create(&args, &timer) == ESP_OK) {
        esp_timer_start_once(timer, QUIT_TIMEOUT_US);
    }
    tpk_sdlog_flush();
    if (panel_on) {
        tpk_display_stats_t t;
        tpk_display_get_stats(&t);
        ESP_LOGI(TAG, "The panel showed %u pictures, %u were replaced by a newer one, %u waits without a signal",
                 (unsigned)t.presented, (unsigned)t.replaced, (unsigned)t.signal_timeouts);
        tpk_display_present_wait_ms(500);
    }
    d3_host_profile(false);
#ifdef D3_PLAY
    d3_input_stop();
    d3_sound_stop();  // a restart while I2S plays can leave the badge on a light blue screen
#endif
    if (game_task != NULL && game_task != xTaskGetCurrentTaskHandle()) {
        vTaskSuspend(game_task);
    }
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    restart_now(NULL);
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}
#ifdef D3_KEYS_TEST
void d3_tanmatsu_again(void) {
    ESP_LOGI(TAG, "This app starts again");
    again = true;
    d3_tanmatsu_quit();
}
#endif

void __wrap_exit(int status) {
    ESP_LOGI(TAG, "exit(%d)", status);
    d3_tanmatsu_quit();
    for (;;) {
    }
}

// ---- The time limit ----
static void limit_task(void* arg) {
    (void)arg;
    ESP_LOGW(TAG, "The time limit");
    d3_tanmatsu_quit();
}
static void limit_reached(void* arg) {
    (void)arg;
    if (xTaskCreatePinnedToCore(limit_task, "d3-limit", 6144, NULL, 7, NULL, 1) != pdPASS) {
        bsp_device_restart_to_launcher();
    }
}

void d3_autotest_guard(void) {
    const esp_timer_create_args_t args = {.callback = restart_now, .name = "d3-guard"};
    if (esp_timer_create(&args, &guard) == ESP_OK) {
        esp_timer_start_once(guard, (uint64_t)(DEFAULT_LIMIT_S + 30) * 1000000);
    }
}

void d3_autotest_load(void) {
    int   seconds = DEFAULT_LIMIT_S;
    FILE* f       = fopen(D3_OWN_DIR "/autotest.txt", "r");
    if (f != NULL) {
        int n = 0;
        if (fscanf(f, "%d", &n) == 1 && n >= 30 && n <= 1800) {
            seconds = n;
        }
        fclose(f);
    }
    ESP_LOGI(TAG, "Time limit %d s", seconds);
    if (guard != NULL) {
        esp_timer_stop(guard);
        esp_timer_start_once(guard, (uint64_t)(seconds + 30) * 1000000);
    }
    const esp_timer_create_args_t args  = {.callback = limit_reached, .name = "d3-limit"};
    esp_timer_handle_t            limit = NULL;
    if (esp_timer_create(&args, &limit) == ESP_OK) {
        esp_timer_start_once(limit, (uint64_t)seconds * 1000000);
    }
}
