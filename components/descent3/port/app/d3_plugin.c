// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The loader of the engine. Descent 3 is 2.5 MB of code, too near the 3.2 MB
// that an app in flash can be with the libraries it needs: so the engine is a file on the SD card (d3.plg), a raw
// image linked to run at the address of d3_plugin_area, with the app's own
// functions at their fixed addresses (plugin/plugin.ld, link_plugin.py).
// Loading is a copy, a cache sync and the engine's constructors. The image's
// head names the app build it was linked against: with any other it would
// call into the wrong places, so it is refused.
// After tanmatsu-scummvm's port/tanmatsu_plugins.cpp.

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_cache.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "d3_host.h"
#include "d3_plugin_head.h"
#include "d3_tanmatsu.h"
#include "tpk_crashlog.h"
#include "tpk_profiler.h"

static const char TAG[] = "d3x-plugin";

// Code, data and .bss of the engine. In PSRAM, which the ESP32-P4 can run
// code from. link_plugin.py reads the address and the size from the app's
// ELF file.
EXT_RAM_BSS_ATTR __attribute__((aligned(128))) uint8_t d3_plugin_area[D3_PLUGIN_AREA_KB * 1024];

typedef struct {
    const char*  path;
    char*        error;
    size_t       error_size;
    bool         ok;
    TaskHandle_t waiter;
} load_job_t;

// libgcc's record of one set of unwind tables (unwind-dw2-fde.h), as
// ESP-IDF's startup.c declares it for the app's own.
struct object {
    long placeholder[10];
};
void __register_frame_info(const void* begin, struct object* ob);

static const d3_plugin_head_t* head(void) {
    return (const d3_plugin_head_t*)d3_plugin_area;
}

static char plugin_path[128];

// The code went in through the data cache: write it out to PSRAM, and
// drop whatever the instruction cache has of these addresses. Through
// esp_cache_msync(), which holds the lock that the SD card driver uses
// too. The size is rounded up to 128 bytes, which fits either L2 cache
// line.
static bool sync_code(void* at, size_t size) {
    size = (size + 127) & ~(size_t)127;
    __asm__ volatile("fence rw, rw" ::: "memory");
    const bool ok =
        esp_cache_msync(at, size, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA) == ESP_OK &&
        esp_cache_msync(at, size, ESP_CACHE_MSYNC_FLAG_DIR_M2C | ESP_CACHE_MSYNC_FLAG_TYPE_INST) == ESP_OK;
    __asm__ volatile("fence.i" ::: "memory");
    return ok;
}

static bool load(load_job_t* job) {
    FILE* f = fopen(job->path, "rb");
    if (f == NULL) {
        snprintf(job->error, job->error_size, "The engine is missing:\n%s\n\nCopy d3.plg of this build to the folder\n%s",
                 job->path, D3_FOLDER);
        return false;
    }
    d3_plugin_head_t h;
    char              sha[65];
    esp_app_get_elf_sha256(sha, sizeof(sha));
    const bool head_ok = fread(&h, 1, sizeof(h), f) == sizeof(h) && h.magic == D3_PLUGIN_MAGIC &&
                         h.head_version == D3_PLUGIN_HEAD_VERSION;
    // ESP-IDF gives the first CONFIG_APP_RETRIEVE_LEN_ELF_SHA characters (9
    // by default): those are compared.
    if (!head_ok || strlen(sha) < 8 || strncmp(h.app_elf_sha256, sha, strlen(sha)) != 0) {
        ESP_LOGE(TAG, "%s is of app %.16s, this app is %.16s", job->path, head_ok ? h.app_elf_sha256 : "(no plugin)", sha);
        snprintf(job->error, job->error_size,
                 "The engine file does not belong to this app:\n%s\n\nCopy "
                 "d3.plg of the same build as the app to the folder\n%s",
                 job->path, D3_FOLDER);
        fclose(f);
        return false;
    }
    const size_t file_size = h.file_end - h.link_address;
    const size_t mem_size  = h.end - h.link_address;
    if (h.link_address != (uint32_t)d3_plugin_area || mem_size > sizeof(d3_plugin_area) || file_size > mem_size) {
        ESP_LOGE(TAG, "%s: linked at 0x%08x with %u bytes, the area is at %p with %u", job->path, (unsigned)h.link_address,
                 (unsigned)mem_size, d3_plugin_area, (unsigned)sizeof(d3_plugin_area));
        snprintf(job->error, job->error_size, "The engine file does not fit this app:\n%s", job->path);
        fclose(f);
        return false;
    }
    const int64_t t0 = esp_timer_get_time();
    // read(), not fread(): whole aligned blocks go from the card straight to the area.
    const int fd = fileno(f);
    lseek(fd, 0, SEEK_SET);
    size_t got = 0;
    while (got < file_size) {
        const size_t want = file_size - got < 256 * 1024 ? file_size - got : 256 * 1024;
        const ssize_t n   = read(fd, d3_plugin_area + got, want);
        if (n <= 0) {
            break;
        }
        got += (size_t)n;
        tpk_crashlog_progress();
        d3_screen_progress("Loading the game...", NULL, (unsigned)(got * 100 / file_size));
    }
    fclose(f);
    if (got != file_size) {
        snprintf(job->error, job->error_size, "The engine file could not be read:\n%s", job->path);
        memset(d3_plugin_area, 0, sizeof(d3_plugin_head_t));
        return false;
    }
    memset(d3_plugin_area + file_size, 0, mem_size - file_size);
    if (!sync_code(d3_plugin_area, mem_size)) {
        snprintf(job->error, job->error_size, "The engine could not be made ready (cache sync).");
        memset(d3_plugin_area, 0, sizeof(d3_plugin_head_t));
        return false;
    }
    strlcpy(plugin_path, job->path, sizeof(plugin_path));
    // Addresses in the engine count as code in a crash record and in the profile.
    tpk_crashlog_code_range(d3_plugin_area, d3_plugin_area + file_size);
    tpk_profiler_code_range(d3_plugin_area, d3_plugin_area + file_size);
    ESP_LOGI(TAG, "%s: %u bytes in %u ms, %u bytes with .bss, area %u", job->path, (unsigned)file_size,
             (unsigned)((esp_timer_get_time() - t0) / 1000), (unsigned)mem_size, (unsigned)sizeof(d3_plugin_area));
    return true;
}

static void load_task(void* arg) {
    load_job_t* job = arg;
#if defined(D3_RELEASE) && !defined(D3_KEYS_TEST)
    // The app's own folder first. What is there and belongs to another build must not hide the right one.
    static const char* const dirs[] = {D3_APP_DIRS};
    const char* const        given  = job->path;
    char                     path[128];
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]) && !job->ok; i++) {
        snprintf(path, sizeof(path), "%s%s", dirs[i], strrchr(given, '/'));
        job->path = path;
        job->ok   = access(path, R_OK) == 0 && load(job);
    }
    job->path = given;
#endif
    job->ok = job->ok || load(job);
    xTaskNotifyGive(job->waiter);
    vTaskDelete(NULL);
}

bool d3_plugin_load(const char* path, char* error, size_t error_size) {
    // On a stack in internal RAM, as tanmatsu-scummvm does it: the caller's
    // stack is in PSRAM, the memory whose cache is synced here.
    load_job_t job = {path, error, error_size, false, xTaskGetCurrentTaskHandle()};
    if (xTaskCreatePinnedToCore(load_task, "d3-load", 8192, &job, 5, NULL, 0) != pdPASS) {
        snprintf(error, error_size, "Not enough memory to load the game.");
        return false;
    }
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (!job.ok) {
        return false;
    }
    // An exception that passes through the engine's code needs its unwind
    // tables; the app's own were registered at start-up.
    static struct object tables;
    __register_frame_info(head()->eh_frame, &tables);
    const int64_t t0 = esp_timer_get_time();
    unsigned      n  = 0;
    for (const d3_plugin_func_t* c = head()->ctors; c < head()->ctors_end; c++, n++) {
        (*c)();
    }
    ESP_LOGI(TAG, "%u constructors in %u ms", n, (unsigned)((esp_timer_get_time() - t0) / 1000));
    return true;
}

// ---- A level's script ----
typedef struct {
    const char*  name;
    bool         ok;
    TaskHandle_t waiter;
} overlay_job_t;

static void overlay_task(void* arg) {
    overlay_job_t* job = arg;
    const int64_t  t0  = esp_timer_get_time();
    const int      fd  = open(plugin_path, O_RDONLY);
    // The file must still be the one that the engine came from
    d3_plugin_head_t h;
    bool             found = false;
    if (fd >= 0 && read(fd, &h, sizeof(h)) == sizeof(h) && memcmp(h.app_elf_sha256, head()->app_elf_sha256, 64) == 0) {
        d3_plugin_overlay_t o = {0};
        lseek(fd, h.overlay_table, SEEK_SET);
        for (uint32_t i = 0; i < h.overlay_count && !found; i++) {
            found = read(fd, &o, sizeof(o)) == sizeof(o) && strncasecmp(o.name, job->name, sizeof(o.name)) == 0;
        }
        if (found) {
            uint8_t* const at = (uint8_t*)h.overlay_at;
            lseek(fd, o.offset, SEEK_SET);
            job->ok = at + o.size <= d3_plugin_area + sizeof(d3_plugin_area) && read(fd, at, o.size) == (ssize_t)o.size &&
                      sync_code(at, o.size);
            tpk_crashlog_code_range(d3_plugin_area, at + o.size);
            ESP_LOGI(TAG, "Script %s: %u bytes at %p in %u ms: %s", job->name, (unsigned)o.size, at,
                     (unsigned)((esp_timer_get_time() - t0) / 1000), job->ok ? "ok" : "NOT READ");
        }
    }
    if (!found) {
        ESP_LOGE(TAG, "%s has no script %s", plugin_path, job->name);
    }
    if (fd >= 0) {
        close(fd);
    }
    xTaskNotifyGive(job->waiter);
    vTaskDelete(NULL);
}

bool d3_host_overlay(const char* name, void** at) {
    overlay_job_t job = {name, false, xTaskGetCurrentTaskHandle()};
    if (xTaskCreatePinnedToCore(overlay_task, "d3-script", 6144, &job, 5, NULL, 0) != pdPASS) {
        ESP_LOGE(TAG, "No memory to load the script %s", name);
        return false;
    }
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    *at = (void*)head()->overlay_at;
    return job.ok;
}

int d3_plugin_run(void) {
    return head()->entry();
}
