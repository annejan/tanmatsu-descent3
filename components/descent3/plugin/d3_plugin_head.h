// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The head of the engine plugin: the first bytes of d3.plg, and of the
// plugin area once it is loaded. The plugin is a raw image, linked to run at
// the address of the app's plugin area (plugin.ld), so loading it is a copy
// and nothing else: no relocation, no symbol table. The app checks this head
// before it loads the rest. From tanmatsu-scummvm's svm_plugin_head.h.

#pragma once

#include <stdint.h>

#define D3_PLUGIN_MAGIC        0x50443344u  // "D3DP"
#define D3_PLUGIN_HEAD_VERSION 2u
// The placeholder that link_plugin.py replaces with the app's ELF SHA-256.
#define D3_PLUGIN_SHA_PLACEHOLDER "d3x-plugin-sha-placeholder-0123456789abcdef0123456789abcdef0123"

typedef void (*d3_plugin_func_t)(void);

typedef struct {
    uint32_t magic;
    uint32_t head_version;
    // The SHA-256 of the app's ELF file that the plugin was linked against,
    // in hex, as esp_app_get_elf_sha256() gives it. The plugin calls the
    // app's functions at fixed addresses: with any other app it crashes.
    char     app_elf_sha256[65];
    char     name[15];
    uint32_t link_address;  // where the image must be: the plugin area
    uint32_t file_end;      // link_address + the size of the file
    uint32_t end;           // file_end + .bss
    // The levels' scripts, of which one is in memory at a time (link_plugin.py, --overlay); it fills these in
    uint32_t overlay_at;     // the address of all of them
    uint32_t overlay_table;  // where in the file overlay_count times d3_plugin_overlay_t begins
    uint32_t overlay_count;
    const d3_plugin_func_t* ctors;
    const d3_plugin_func_t* ctors_end;
    const d3_plugin_func_t* dtors;
    const d3_plugin_func_t* dtors_end;
    // The unwind tables of the plugin's code, closed by a zero word: the app
    // hands them to __register_frame_info(), or no exception gets through
    // a function of the plugin.
    const void* eh_frame;
    int (*entry)(void);
} d3_plugin_head_t;

typedef struct {
    char     name[16];
    uint32_t offset;  // in the file
    uint32_t size;    // .bss included
} d3_plugin_overlay_t;
