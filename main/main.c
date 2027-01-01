// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Descent 3 for the Tanmatsu, engine without a picture: brings up the badge,
// reports a crash of the previous run and starts the engine
// (components/descent3/port/app). From tanmatsu-rct's main.c.
//
// The order is the port kit's (examples/minimal/main/main.c): the crash
// record first, then the SD log, the build stamp and the report. A run after
// a crash only reports it and goes back to the launcher.

#include <stdio.h>
#include <sys/stat.h>

#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "d3_tanmatsu.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_sdlog.h"
#include "tpk_start.h"

static const char TAG[] = "main";

// Libraries (6), one more handle on two of them, log, frames.txt, plugin.
#define MAX_FILES 20

static void fatal_message(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    tpk_start_step_limit("message", 30);
    d3_screen_show(message, "Goes back to the launcher in 10 s");
    vTaskDelay(pdMS_TO_TICKS(10000));
    bsp_device_restart_to_launcher();
}

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        tpk_start_step("card");
        err = bsp_storage_mount_advanced(BSP_STORAGE_TYPE_SDCARD, D3_SD_MOUNT, MAX_FILES, false);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

void app_main(void) {
    // From here each step of the start has a limit of CONFIG_TPK_START_STEP_SECONDS, or its own: a start that hangs
    // becomes a restart, a report in crash.txt and the launcher. A watchdog reset can come without a record: that run
    // is over too.
    const bool crashed = tpk_start_begin() || tpk_crashlog_previous_reset_crashed();
#if !defined(D3_PLAY) || defined(D3_KEYS_TEST)
    d3_autotest_guard();
#endif

    // The least free memory in the log counts from here. From v6.1 on ESP-IDF counts the pool of
    // CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL as empty at first, and its own value is 64 KB too low.
    heap_caps_monitor_local_minimum_free_size_start();

    // Never erase NVS here: the launcher's settings (WiFi) live in it.
    tpk_start_step("nvs");
    nvs_flash_init();

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 1,
            },
    };
    tpk_start_step("badge");
    esp_err_t res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize the BSP: %s", esp_err_to_name(res));
        bsp_device_restart_to_launcher();
        return;
    }

    // The launcher's volume, at each start: the game stores none of its own for the speaker. Read here, in a task with its
    // stack in internal RAM: NVS reads the flash chip, which the game's task must not do. d3_sound_start() plays at it.
    tpk_audio_set_volume(tpk_audio_launcher_volume());

    if (mount_sd_card() != ESP_OK) {
        if (crashed) {
            bsp_device_restart_to_launcher();
        }
        fatal_message("No SD card found.\n\n"
                      "The game needs a card with its files in the folder " D3_FOLDER ".");
        return;
    }

    tpk_start_step("log");
    mkdir(D3_GAME_DIR, 0777);
    mkdir(D3_OWN_DIR, 0777);
    // No serial console on the Tanmatsu: the log goes to the card. Two older ones stay.
    remove(D3_OWN_DIR "/d3-log.old2.txt");
    rename(D3_OWN_DIR "/d3-log.old.txt", D3_OWN_DIR "/d3-log.old2.txt");
    tpk_sdlog_start(D3_OWN_DIR "/d3-log.txt", D3_OWN_DIR "/d3-log.old.txt");

    // The build stamp changes at every link: it names the build of this log.
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "Descent 3 %s, ELF %s", app->version, elf);

    // What ended the run before this one: a crash, a stall or a start that hung. In the log, and in a file of its own
    // that stays when the logs have moved on.
    tpk_start_step("report");
    tpk_crashlog_report_file(D3_OWN_DIR "/crash.txt");
    tpk_sdlog_flush();
    if (crashed) {
        ESP_LOGW(TAG, "The previous run crashed (reset reason %d)", (int)esp_reset_reason());
        // This run only reports the crash of the previous one.
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }

#if !defined(D3_PLAY) || defined(D3_KEYS_TEST)
    d3_autotest_load();
#endif
    tpk_start_step("screen");
    d3_screen_show("Loading the engine...", D3_FOOTER);
    tpk_sdlog_flush();
    d3_tanmatsu_start();
}
