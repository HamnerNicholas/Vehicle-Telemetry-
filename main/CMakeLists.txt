idf_component_register(
    SRCS "main.cpp"

    INCLUDE_DIRS "."

    REQUIRES
        widgets
        can_driver
        obd_driver
        lvgl
        lvgl_porting
        esp_timer
        ui
        telemetry
        telemetry_simulator
        sd_card
        dashboard_storage
        obd_telemetry
)