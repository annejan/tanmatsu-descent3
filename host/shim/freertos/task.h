// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
#pragma once
#include "FreeRTOS.h"
typedef void* TaskHandle_t;
#ifdef __cplusplus
extern "C" {
#endif
BaseType_t xTaskCreatePinnedToCore(void (*f)(void*), const char* name, unsigned stack, void* arg, int priority, TaskHandle_t* out, int core);
void vTaskDelete(TaskHandle_t t);
void vTaskDelay(TickType_t ticks);
TaskHandle_t xTaskGetCurrentTaskHandle(void);
TaskHandle_t xTaskGetHandle(const char *name);
void vTaskPrioritySet(TaskHandle_t task, unsigned priority);
#ifdef __cplusplus
}
#endif
