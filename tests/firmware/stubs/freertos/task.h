#pragma once
#include "freertos/FreeRTOS.h"
// The OTA keep-alive task is never started in the tests.
inline int xTaskCreate(void (*)(void *), const char *, uint32_t, void *, int, TaskHandle_t *) { return pdPASS; }
inline void vTaskDelay(TickType_t) {}
inline void vTaskDelete(TaskHandle_t) {}
