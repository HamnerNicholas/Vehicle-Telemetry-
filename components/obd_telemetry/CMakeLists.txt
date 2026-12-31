idf_component_register(
    SRCS "obd_telemetry.cpp"
    INCLUDE_DIRS "include"
    REQUIRES telemetry obd_driver
    PRIV_REQUIRES can_driver esp_timer
)