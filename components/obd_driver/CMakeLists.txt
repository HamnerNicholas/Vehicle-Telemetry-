idf_component_register(
    SRCS "obd_driver.cpp"
    INCLUDE_DIRS "include"
    REQUIRES can_driver
    PRIV_REQUIRES esp_timer
)