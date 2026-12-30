#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_timer.h"
#include "esp_err.h"

#include "lvgl.h"
#include "ui.hpp"

#include "telemetry_manager.hpp"
#include "telemetry_simulator.hpp"

#include "sd_card.hpp"

#include "dashboard_storage.hpp"

extern "C"
{
    #include "lv_port_disp.h"
    #include "lv_port_indev.h"
}


// =============================================
// LVGL tick timer
// =============================================

static void inc_lvgl_tick(void *arg)
{
    lv_tick_inc(10);
}


// =============================================
// Application entry point
// =============================================

extern "C" void app_main(void)
{
    printf("Vehicle Telemetry Monitor\n");
    printf("Firmware Version: 0.1.0\n");

    // Initialize LVGL
    lv_init();

    // =============================================
    // Initialize persistent storage
    // =============================================

    esp_err_t sd_result = sd_card_mount();

    if (sd_result == ESP_OK)
    {
        printf("SD card initialization: PASS\n");

        bool storage_test = sd_card_test();

        printf(
            "SD card storage test: %s\n",
            storage_test ? "PASS" : "FAIL"
            );
        if (dashboard_storage_test())
        {
            printf("Dashboard persistence test: PASS\n");
        }
        else
        {
            printf("Dashboard persistence test: FAIL\n");
        }

        // =============================================
        // Initialize persistent dashboard library
        // =============================================

        if (dashboard_storage_init())
        {
            printf("Dashboard persistence: ENABLED\n");
        }
        else
        {
            printf("Dashboard persistence: RAM ONLY\n");
        }
    }
    else
    {
        printf("SD card initialization: FAIL\n");

        printf(
            "Continuing without persistent storage\n"
        );
    }

    lv_port_disp_init();
    lv_port_indev_init();

    // Initialize LVGL tick timer
    esp_timer_create_args_t timer_args{};

    timer_args.callback = &inc_lvgl_tick;
    timer_args.name = "lvgl_tick";

    esp_timer_handle_t lvgl_tick_timer = nullptr;

    ESP_ERROR_CHECK(
        esp_timer_create(
            &timer_args,
            &lvgl_tick_timer
        )
    );

    ESP_ERROR_CHECK(
        esp_timer_start_periodic(
            lvgl_tick_timer,
            10000
        )
    );

    // Initialize telemetry storage
    telemetry_manager_init();

    // Initialize dashboard and run startup tests
    ui_init();

    printf("UI initialized\n");

    // Start independent telemetry simulation
    if (telemetry_simulator_start())
    {
        printf("Telemetry simulator: STARTED\n");
    }
    else
    {
        printf("Telemetry simulator: FAILED\n");
    }

    // Main LVGL processing loop
    while (true)
    {
        vTaskDelay(pdMS_TO_TICKS(10));

        lv_task_handler();
    }
}