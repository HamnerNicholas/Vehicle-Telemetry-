#include "can_driver.hpp"

#define CAN_TX_GPIO GPIO_NUM_2
#define CAN_RX_GPIO GPIO_NUM_14

esp_err_t can_init()
{
    twai_general_config_t general_config =
        TWAI_GENERAL_CONFIG_DEFAULT(
            CAN_TX_GPIO,
            CAN_RX_GPIO,
            TWAI_MODE_LISTEN_ONLY
        );

    twai_timing_config_t timing_config =
        TWAI_TIMING_CONFIG_500KBITS();

    twai_filter_config_t filter_config =
        TWAI_FILTER_CONFIG_ACCEPT_ALL();

    general_config.rx_queue_len = 128;
    general_config.tx_queue_len = 0;

    return twai_driver_install(
        &general_config,
        &timing_config,
        &filter_config
    );
}

esp_err_t can_start()
{
    return twai_start();
}

esp_err_t can_receive(twai_message_t& message)
{
    return twai_receive(
        &message,
        pdMS_TO_TICKS(1000)
    );
}

esp_err_t can_stop()
{
    return twai_stop();
}