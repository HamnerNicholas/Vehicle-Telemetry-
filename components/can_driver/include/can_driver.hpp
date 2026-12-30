#pragma once

#include "driver/twai.h"

esp_err_t can_init();

esp_err_t can_start();

esp_err_t can_receive(twai_message_t& message);

esp_err_t can_stop();