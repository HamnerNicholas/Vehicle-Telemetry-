#pragma once

#include "driver/twai.h"

esp_err_t can_init();

esp_err_t can_start();

esp_err_t can_receive(twai_message_t& message);

esp_err_t can_stop();

// Nonblocking raw CAN operations
esp_err_t can_try_receive(twai_message_t &message);

esp_err_t can_transmit(const twai_message_t &message);

esp_err_t can_read_alerts(uint32_t &alerts);

esp_err_t can_get_status(twai_status_info_t &status);