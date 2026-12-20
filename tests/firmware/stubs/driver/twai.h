#pragma once
// Host stand-in for ESP-IDF's legacy TWAI (CAN) driver: frames go to / come from sim.cpp.
#include <cstdint>
#include "freertos/FreeRTOS.h"
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_TIMEOUT 0x107
typedef int gpio_num_t;
#define GPIO_NUM_26 26
#define GPIO_NUM_27 27
typedef struct {
  union {
    struct { uint32_t extd : 1; uint32_t rtr : 1; uint32_t ss : 1; uint32_t self : 1; uint32_t dlc_non_comp : 1; uint32_t reserved : 27; };
    uint32_t flags;
  };
  uint32_t identifier;
  uint8_t data_length_code;
  uint8_t data[8];
} twai_message_t;
typedef struct { int mode; gpio_num_t tx_io; gpio_num_t rx_io; uint32_t tx_queue_len; uint32_t rx_queue_len; uint32_t alerts_enabled; } twai_general_config_t;
typedef struct { uint32_t brp; } twai_timing_config_t;
typedef struct { uint32_t acceptance_code; } twai_filter_config_t;
typedef struct { int state; uint32_t msgs_to_tx; uint32_t msgs_to_rx; uint32_t tx_error_counter; uint32_t rx_error_counter;
                 uint32_t tx_failed_count; uint32_t rx_missed_count; uint32_t rx_overrun_count; uint32_t arb_lost_count; uint32_t bus_error_count; } twai_status_info_t;
#define TWAI_MODE_NORMAL 0
#define TWAI_GENERAL_CONFIG_DEFAULT(tx, rx, m) {(m), (tx), (rx), 5, 5, 0}
#define TWAI_TIMING_CONFIG_500KBITS() {8}
#define TWAI_FILTER_CONFIG_ACCEPT_ALL() {0}
#define TWAI_ALERT_RX_DATA 0x0004
#define TWAI_ALERT_ERR_PASS 0x1000
#define TWAI_ALERT_BUS_ERROR 0x0200
#define TWAI_ALERT_RX_QUEUE_FULL 0x0800
#define TWAI_ALERT_BUS_OFF 0x2000
#define TWAI_ALERT_RECOVERY_IN_PROGRESS 0x0020
esp_err_t twai_driver_install(const twai_general_config_t *, const twai_timing_config_t *, const twai_filter_config_t *);
esp_err_t twai_start();
esp_err_t twai_reconfigure_alerts(uint32_t, uint32_t *);
esp_err_t twai_read_alerts(uint32_t *alerts, TickType_t);
esp_err_t twai_get_status_info(twai_status_info_t *);
esp_err_t twai_initiate_recovery();
esp_err_t twai_clear_transmit_queue();
esp_err_t twai_transmit(const twai_message_t *msg, TickType_t);
esp_err_t twai_receive(twai_message_t *msg, TickType_t);
