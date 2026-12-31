#include <cstdio>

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
// LVGL tick callback
// =============================================

static void lv_tick_cb(void *)
{
    lv_tick_inc(10);
}


// =============================================
// Display performance test
// =============================================

extern "C" void app_main()
{
    printf("\n");
    printf("================================\n");
    printf("Vehicle Telemetry\n");
    printf("Display Performance Test\n");
    printf("================================\n");


    // =========================================
    // Initialize persistent storage
    // =========================================

    sd_card_mount();

    dashboard_storage_init();


    // =========================================
    // Initialize LVGL
    // =========================================

    lv_init();

    lv_port_disp_init();

    lv_port_indev_init();


    // =========================================
    // Initialize LVGL tick timer
    // =========================================

    esp_timer_handle_t tick_timer;

    esp_timer_create_args_t timer_args = {};

    timer_args.callback = lv_tick_cb;
    timer_args.name = "lv_tick";

    ESP_ERROR_CHECK(
        esp_timer_create(
            &timer_args,
            &tick_timer
        )
    );

    ESP_ERROR_CHECK(
        esp_timer_start_periodic(
            tick_timer,
            10000
        )
    );


    // =========================================
    // Initialize telemetry manager
    // =========================================

    telemetry_manager_init();


    // =========================================
    // Initialize dashboard interface
    // =========================================

    ui_init();


    // =========================================
    // Start simulated telemetry
    // =========================================

    if (telemetry_simulator_start())
    {
        printf("Telemetry simulator started\n");
    }
    else
    {
        printf("Telemetry simulator failed\n");
    }


    // =========================================
    // Main graphical processing loop
    // =========================================

    while (true)
    {
        lv_timer_handler();

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}