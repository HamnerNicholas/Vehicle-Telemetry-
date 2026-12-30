#include <cstdio>
#include <string>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_timer.h"
#include "esp_err.h"

#include "lvgl.h"

#include "can_driver.hpp"
#include "obd_driver.hpp"

extern "C"
{
    #include "lv_port_disp.h"
    #include "lv_port_indev.h"
}


// =============================================
// UI state
// =============================================

static lv_obj_t *status_label = nullptr;
static lv_obj_t *response_label = nullptr;
static lv_obj_t *error_label = nullptr;

static bool can_ready = false;

static uint8_t test_pids[] =
{
    0x00,
    0x0C,
    0x05,
    0x0D
};


// =============================================
// LVGL tick
// =============================================

static void lv_tick_cb(void *)
{
    lv_tick_inc(10);
}


// =============================================
// Request button callback
// =============================================

static void request_cb(lv_event_t *event)
{
    if (!can_ready || obd_driver_busy())
    {
        return;
    }

    const uint8_t *pid =
        static_cast<const uint8_t *>(
            lv_event_get_user_data(event)
        );

    if (pid != nullptr)
    {
        obd_driver_request(*pid);
    }
}


// =============================================
// Create text label
// =============================================

static lv_obj_t *create_label(
    const char *text,
    int y,
    uint32_t color
)
{
    lv_obj_t *label =
        lv_label_create(lv_scr_act());

    lv_obj_set_width(label, 300);

    lv_label_set_long_mode(
        label,
        LV_LABEL_LONG_WRAP
    );

    lv_label_set_text(label, text);

    lv_obj_set_style_text_color(
        label,
        lv_color_hex(color),
        0
    );

    lv_obj_align(
        label,
        LV_ALIGN_TOP_LEFT,
        10, y
    );

    return label;
}


// =============================================
// Create PID request button
// =============================================

static void create_request_button(
    const char *name,
    uint8_t *pid,
    int x,
    int y
)
{
    lv_obj_t *button =
        lv_btn_create(lv_scr_act());

    lv_obj_set_size(button, 145, 42);

    lv_obj_align(
        button,
        LV_ALIGN_TOP_LEFT,
        x, y
    );

    lv_obj_set_style_bg_color(
        button,
        lv_color_hex(0x2563EB),
        0
    );

    lv_obj_t *label = lv_label_create(button);

    lv_label_set_text(label, name);

    lv_obj_center(label);

    lv_obj_add_event_cb(
        button,
        request_cb,
        LV_EVENT_CLICKED,
        pid
    );
}


// =============================================
// Initialize test interface
// =============================================

static void create_test_screen()
{
    lv_obj_t *screen = lv_scr_act();

    lv_obj_set_style_bg_color(
        screen,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_clear_flag(
        screen,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_t *title =
        create_label(
            "OBD-II Test",
            10,
            0xFFFFFF
        );

#if LV_FONT_MONTSERRAT_24
    lv_obj_set_style_text_font(
        title,
        &lv_font_montserrat_24,
        0
    );
#endif

    create_label(
        "500 kbps | Service 01",
        43,
        0x94A3B8
    );

    create_request_button(
        "Discover PIDs",
        &test_pids[0],
        10, 70
    );

    create_request_button(
        "Engine RPM",
        &test_pids[1],
        165, 70
    );

    create_request_button(
        "Coolant Temp",
        &test_pids[2],
        10, 122
    );

    create_request_button(
        "Vehicle Speed",
        &test_pids[3],
        165, 122
    );

    status_label = create_label(
        "Initializing CAN...",
        180,
        0xFACC15
    );

    response_label = create_label(
        "No responses",
        210,
        0x38BDF8
    );

    error_label = create_label(
        "Bus errors: 0",
        390,
        0xFFFFFF
    );
}


// =============================================
// Refresh request results
// =============================================

static void refresh_screen(lv_timer_t *)
{
    if (!can_ready)
    {
        return;
    }

    ObdResult result = obd_driver_get_result();

    lv_label_set_text(
        status_label,
        obd_driver_status_text(result.status)
    );

    uint32_t color = 0xFACC15;

    if (result.status == ObdStatus::COMPLETE)
    {
        color = 0x4ADE80;
    }
    else if (
        result.status == ObdStatus::TX_FAILED ||
        result.status == ObdStatus::TX_TIMEOUT ||
        result.status == ObdStatus::BUS_OFF ||
        result.status == ObdStatus::DRIVER_ERROR)
    {
        color = 0xF87171;
    }

    lv_obj_set_style_text_color(
        status_label,
        lv_color_hex(color),
        0
    );

    char line[96];

    snprintf(
        line,
        sizeof(line),
        "PID: 0x%02X | ACK: %s\n"
        "Responding ECUs: %u\n",
        static_cast<unsigned>(result.pid),
        result.tx_acknowledged ? "YES" : "NO",
        static_cast<unsigned>(
            result.response_count
        )
    );

    std::string text = line;

    for (std::size_t i = 0;
         i < result.response_count;
         i++)
    {
        const ObdResponse &response =
            result.responses[i];

        if (response.negative)
        {
            snprintf(
                line,
                sizeof(line),
                "%03lX: Negative NRC %02X\n",
                static_cast<unsigned long>(
                    response.ecu_id
                ),
                static_cast<unsigned>(
                    response.negative_code
                )
            );
        }
        else
        {
            char bytes[16] = {};

            for (uint8_t j = 0;
                 j < response.data_length;
                 j++)
            {
                snprintf(
                    bytes + j * 3,
                    sizeof(bytes) - j * 3,
                    "%02X ",
                    static_cast<unsigned>(
                        response.data[j]
                    )
                );
            }

            snprintf(
                line,
                sizeof(line),
                "%03lX: %s\n",
                static_cast<unsigned long>(
                    response.ecu_id
                ),
                bytes
            );
        }

        text += line;
    }

    lv_label_set_text(
        response_label,
        text.c_str()
    );


    // =========================================
    // CAN controller health
    // =========================================

    twai_status_info_t status = {};

    if (can_get_status(status) == ESP_OK)
    {
        lv_label_set_text_fmt(
            error_label,
            "Bus errors: %lu\n"
            "TX errors (TEC): %lu\n"
            "RX errors (REC): %lu\n"
            "Missed RX: %lu",
            static_cast<unsigned long>(
                status.bus_error_count
            ),
            static_cast<unsigned long>(
                status.tx_error_counter
            ),
            static_cast<unsigned long>(
                status.rx_error_counter
            ),
            static_cast<unsigned long>(
                status.rx_missed_count
            )
        );
    }
}


// =============================================
// Application entry point
// =============================================

extern "C" void app_main()
{
    lv_init();

    lv_port_disp_init();

    lv_port_indev_init();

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

    create_test_screen();

    esp_err_t result = can_init();

    if (result == ESP_OK)
    {
        result = can_start();
    }

    if (result == ESP_OK)
    {
        can_ready = true;

        lv_label_set_text(
            status_label,
            "Ready"
        );
    }
    else
    {
        lv_label_set_text_fmt(
            status_label,
            "CAN initialization failed: %s",
            esp_err_to_name(result)
        );
    }

    lv_timer_create(
        refresh_screen,
        250,
        nullptr
    );

    while (true)
    {
        if (can_ready)
        {
            obd_driver_poll();
        }

        lv_timer_handler();

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}