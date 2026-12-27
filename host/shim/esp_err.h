// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The few names of ESP-IDF that port/play uses, for the PC (host/play_shim.cpp has their functions)
#pragma once
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_STATE 0x103
#ifdef __cplusplus
extern "C"
#endif
const char* esp_err_to_name(esp_err_t e);
