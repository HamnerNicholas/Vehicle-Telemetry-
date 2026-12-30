#include "can_driver.hpp"

#define CAN_TX_GPIO GPIO_NUM_2
#define CAN_RX_GPIO GPIO_NUM_14

esp_err_t can_init()
{
    twai_general_config_t general_config =
        TWAI_GENERAL_CONFIG_DEFAULT(
            CAN_TX_GPIO,
            CAN_RX_GPIO,
            TWAI_MODE_NORMAL
        );

    twai_timing_config_t timing_config =
        TWAI_TIMING_CONFIG_500KBITS();

    twai_filter_config_t filter_config =
        TWAI_FILTER_CONFIG_ACCEPT_ALL();

    general_config.rx_queue_len = 128;
    general_config.tx_queue_len = 0;

    general_config.alerts_enabled =
        TWAI_ALERT_TX_SUCCESS |
        TWAI_ALERT_TX_FAILED |
        TWAI_ALERT_BUS_OFF;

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

esp_err_t can_try_receive(twai_message_t &message)
{
    return twai_receive(&message, 0);
}


esp_err_t can_transmit(const twai_message_t &message)
{
    return twai_transmit(&message, 0);
}


esp_err_t can_read_alerts(uint32_t &alerts)
{
    return twai_read_alerts(&alerts, 0);
}


esp_err_t can_get_status(twai_status_info_t &status)
{
    return twai_get_status_info(&status);
}