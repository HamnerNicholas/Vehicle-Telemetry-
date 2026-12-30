#include "sd_card.hpp"

#include "esp_vfs_fat.h"
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"

#include <cstdio>
#include <cstring>
#include <cerrno>


// =============================================
// Hardware configuration
// =============================================

static constexpr gpio_num_t SD_CLK = GPIO_NUM_38;
static constexpr gpio_num_t SD_CMD = GPIO_NUM_40;

static constexpr gpio_num_t SD_D0 = GPIO_NUM_39;
static constexpr gpio_num_t SD_D1 = GPIO_NUM_41;
static constexpr gpio_num_t SD_D2 = GPIO_NUM_48;
static constexpr gpio_num_t SD_D3 = GPIO_NUM_47;


// =============================================
// Filesystem configuration
// =============================================

static constexpr char MOUNT_PATH[] = "/sdcard";

static sdmmc_card_t *card = nullptr;

static bool mounted = false;

// =============================================
// Mount microSD card
// =============================================

esp_err_t sd_card_mount()
{
    if (mounted)
    {
        return ESP_OK;
    }

    printf("Initializing microSD card\n");

    // =========================================
    // SDMMC host configuration
    // =========================================

    sdmmc_host_t host =
        SDMMC_HOST_DEFAULT();

    host.max_freq_khz =
        SDMMC_FREQ_DEFAULT;

    // =========================================
    // SDMMC slot configuration
    // =========================================

    sdmmc_slot_config_t slot =
        SDMMC_SLOT_CONFIG_DEFAULT();

    slot.width = 4;

    slot.clk = SD_CLK;
    slot.cmd = SD_CMD;

    slot.d0 = SD_D0;
    slot.d1 = SD_D1;
    slot.d2 = SD_D2;
    slot.d3 = SD_D3;

    // Supplement the board's hardware pull-ups
    slot.flags |=
        SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    // =========================================
    // FAT filesystem configuration
    // =========================================

    esp_vfs_fat_sdmmc_mount_config_t config{};

    config.format_if_mount_failed = false;

    config.max_files = 5;

    config.allocation_unit_size = 16 * 1024;

    // =========================================
    // Mount filesystem
    // =========================================

    esp_err_t result =
        esp_vfs_fat_sdmmc_mount(
            MOUNT_PATH,
            &host,
            &slot,
            &config,
            &card
        );

    if (result != ESP_OK)
    {
        card = nullptr;

        printf(
            "SD card mount failed: %s\n",
            esp_err_to_name(result)
        );

        return result;
    }

    mounted = true;

    printf(
        "SD card mounted: %s\n",
        MOUNT_PATH
    );

    // Print card information
    sdmmc_card_print_info(stdout, card);

    return ESP_OK;
}

// =============================================
// Unmount microSD card
// =============================================

esp_err_t sd_card_unmount()
{
    if (!mounted)
    {
        return ESP_OK;
    }

    esp_err_t result =
        esp_vfs_fat_sdcard_unmount(
            MOUNT_PATH,
            card
        );

    if (result != ESP_OK)
    {
        printf(
            "SD card unmount failed: %s\n",
            esp_err_to_name(result)
        );

        return result;
    }

    card = nullptr;
    mounted = false;

    printf("SD card unmounted\n");

    return ESP_OK;
}

// =============================================
// Check mount state
// =============================================

bool sd_card_is_mounted()
{
    return mounted;
}


// =============================================
// Retrieve mount path
// =============================================

const char *sd_card_get_mount_path()
{
    return MOUNT_PATH;
}

// =============================================
// SD card read/write/persistence test
// =============================================

bool sd_card_test()
{
    if (!sd_card_is_mounted())
    {
        printf("SD card test: NOT MOUNTED\n");

        return false;
    }

    static constexpr char TEST_PATH[] =
        "/sdcard/vt_test.txt";

    static constexpr char TEST_DATA[] =
        "Vehicle Telemetry Storage Test\n";

    // =========================================
    // Check whether the test file exists
    // =========================================

    FILE *file =
        fopen(TEST_PATH, "rb");

    bool existing_file = file != nullptr;

    if (file == nullptr)
    {
        // Only create a file if it doesn't exist
        if (errno != ENOENT)
        {
            perror("SD card file open failed");

            return false;
        }

        printf("Creating SD card test file\n");

        file = fopen(TEST_PATH, "wb");

        if (file == nullptr)
        {
            perror("SD card write open failed");

            return false;
        }

        // =====================================
        // Write test data
        // =====================================

        size_t written = fwrite(
            TEST_DATA,
            1,
            sizeof(TEST_DATA) - 1,
            file
        );

        int close_result = fclose(file);

        if (written != sizeof(TEST_DATA) - 1 ||
            close_result != 0)
        {
            printf("SD card write test: FAIL\n");

            return false;
        }

        printf("SD card write test: PASS\n");

        // Reopen the file for verification
        file = fopen(TEST_PATH, "rb");

        if (file == nullptr)
        {
            perror("SD card read open failed");

            return false;
        }
    }
    else
    {
        printf(
            "Existing SD card test file found\n"
        );
    }

    // =========================================
    // Read test file
    // =========================================

    char buffer[128]{};

    size_t bytes_read = fread(
        buffer,
        1,
        sizeof(buffer) - 1,
        file
    );

    bool read_error = ferror(file) != 0;

    int close_result = fclose(file);

    if (read_error || close_result != 0)
    {
        printf("SD card read test: FAIL\n");

        return false;
    }

    printf(
        "Bytes read: %u\n",
        static_cast<unsigned>(bytes_read)
    );

    printf("File contents: %s", buffer);

    // =========================================
    // Validate contents
    // =========================================

    bool valid =
        bytes_read == sizeof(TEST_DATA) - 1 &&
        memcmp(
            buffer,
            TEST_DATA,
            sizeof(TEST_DATA) - 1
        ) == 0;

    printf(
        "SD card read test: %s\n",
        valid ? "PASS" : "FAIL"
    );

    if (existing_file)
    {
        printf(
            "SD card existing file test: %s\n",
            valid ? "PASS" : "FAIL"
        );
    }

    return valid;
}