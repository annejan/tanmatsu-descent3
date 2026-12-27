// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
#pragma once
#include "FreeRTOS.h"
typedef struct shim_queue* QueueHandle_t;
#ifdef __cplusplus
extern "C" {
#endif
QueueHandle_t xQueueCreate(unsigned length, unsigned size);
BaseType_t xQueueSend(QueueHandle_t q, const void* item, TickType_t wait);
BaseType_t xQueueReceive(QueueHandle_t q, void* item, TickType_t wait);
BaseType_t xQueuePeek(QueueHandle_t q, void* item, TickType_t wait);
void xQueueReset(QueueHandle_t q);
#ifdef __cplusplus
}
#endif
