idf_component_register(
    SRCS
        "dashboard_storage.cpp"

    INCLUDE_DIRS
        "include"

    REQUIRES
        dashboard_library

    PRIV_REQUIRES
        sd_card
        json
)