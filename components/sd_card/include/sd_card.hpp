#pragma once

#include "esp_err.h"

// Mount the onboard microSD card
esp_err_t sd_card_mount();

// Unmount the microSD card
esp_err_t sd_card_unmount();

// Check whether the filesystem is mounted
bool sd_card_is_mounted();

// Retrieve the filesystem mount path
const char *sd_card_get_mount_path();

// Verify filesystem read/write access
bool sd_card_test();