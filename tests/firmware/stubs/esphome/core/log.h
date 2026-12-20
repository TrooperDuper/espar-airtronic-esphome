#pragma once
#include <cstdio>
namespace esphome { void sim_log(char level, const char *tag, const char *fmt, ...) __attribute__((format(printf, 3, 4))); }
#define ESP_LOGE(tag, ...) ::esphome::sim_log('E', tag, __VA_ARGS__)
#define ESP_LOGW(tag, ...) ::esphome::sim_log('W', tag, __VA_ARGS__)
#define ESP_LOGI(tag, ...) ::esphome::sim_log('I', tag, __VA_ARGS__)
#define ESP_LOGD(tag, ...) ::esphome::sim_log('D', tag, __VA_ARGS__)
#define ESP_LOGCONFIG(tag, ...) ::esphome::sim_log('C', tag, __VA_ARGS__)
#define ESP_LOGV(tag, ...) do {} while (0)
#define ESP_LOGVV(tag, ...) do {} while (0)
#define LOG_SENSOR(prefix, type, obj) do {} while (0)
#define LOG_TEXT_SENSOR(prefix, type, obj) do {} while (0)
#define LOG_BINARY_SENSOR(prefix, type, obj) do {} while (0)
#define YESNO(b) ((b) ? "YES" : "NO")
#define ONOFF(b) ((b) ? "ON" : "OFF")
