#include "obd_driver.hpp"
#include "can_driver.hpp"

#include "esp_timer.h"


// =============================================
// Internal driver state
// =============================================

static constexpr int64_t OBD_TIMEOUT_US =
    500000;

static ObdResult current_result;

static int64_t request_start_us = 0;


// =============================================
// Check if driver can accept another request
// =============================================

static bool request_allowed()
{
    switch (current_result.status)
    {
        case ObdStatus::IDLE:
        case ObdStatus::COMPLETE:
        case ObdStatus::NO_RESPONSE:
            return true;

        default:
            return false;
    }
}


// =============================================
// Check whether an ECU ID matches our request
// =============================================

static bool valid_response_id(uint32_t id)
{
    if (current_result.request_id ==
        OBD_FUNCTIONAL_ID)
    {
        return id >= OBD_FIRST_RESPONSE_ID &&
               id <= OBD_LAST_RESPONSE_ID;
    }

    // Physical ECU response ID = request ID + 8
    return id == current_result.request_id + 8;
}


// =============================================
// Store response without duplicating ECUs
// =============================================

static void store_response(
    const ObdResponse &response
)
{
    for (std::size_t i = 0;
         i < current_result.response_count;
         i++)
    {
        ObdResponse &existing =
            current_result.responses[i];

        if (existing.ecu_id == response.ecu_id)
        {
            // Prefer a positive response over
            // an earlier negative response.
            if (existing.negative &&
                !response.negative)
            {
                existing = response;
            }

            return;
        }
    }

    if (current_result.response_count <
        OBD_MAX_RESPONSES)
    {
        current_result.responses[
            current_result.response_count++
        ] = response;
    }
}


// =============================================
// Validate and parse incoming OBD frame
// =============================================

static void process_response(
    const twai_message_t &message
)
{
    if (current_result.status !=
        ObdStatus::WAITING)
    {
        return;
    }

    if (message.extd || message.rtr)
    {
        return;
    }

    if (!valid_response_id(message.identifier))
    {
        return;
    }

    if (message.data_length_code < 3 ||
        message.data_length_code > 8)
    {
        return;
    }

    // Upper nibble must indicate ISO-TP
    // Single Frame (0x0).
    if ((message.data[0] & 0xF0) != 0)
    {
        return;
    }

    uint8_t payload_length =
        message.data[0] & 0x0F;

    if (payload_length < 2 ||
        payload_length > 7 ||
        payload_length + 1 >
            message.data_length_code)
    {
        return;
    }

    ObdResponse response = {};

    response.ecu_id = message.identifier;

    response.service = message.data[1];

    response.pid = current_result.pid;


    // =========================================
    // Negative response: 03 7F 01 NRC
    // =========================================

    if (response.service == 0x7F)
    {
        if (payload_length != 3 ||
            message.data[2] != 0x01)
        {
            return;
        }

        response.negative = true;

        response.negative_code =
            message.data[3];

        store_response(response);

        return;
    }


    // =========================================
    // Positive response: ... 41 PID DATA
    // =========================================

    if (response.service != 0x41 ||
        message.data[2] != current_result.pid ||
        payload_length < 3)
    {
        return;
    }

    response.data_length = payload_length - 2;

    for (uint8_t i = 0;
         i < response.data_length;
         i++)
    {
        response.data[i] =
            message.data[i + 3];
    }

    store_response(response);
}


// =============================================
// Send Service 01 request
// =============================================

bool obd_driver_request(
    uint8_t pid,
    uint32_t request_id
)
{
    if (!request_allowed())
    {
        return false;
    }

    // Restrict requests to standard 11-bit
    // functional or physical OBD addressing.
    if (request_id != OBD_FUNCTIONAL_ID &&
        (request_id < 0x7E0 ||
         request_id > 0x7E7))
    {
        return false;
    }

    // Process pending alerts and discard old
    // unrelated CAN traffic before sending.
    obd_driver_poll();

    if (!request_allowed())
    {
        return false;
    }

    twai_status_info_t status = {};

    if (can_get_status(status) != ESP_OK)
    {
        current_result.status =
            ObdStatus::DRIVER_ERROR;

        return false;
    }

    if (status.state != TWAI_STATE_RUNNING)
    {
        current_result.status =
            status.state == TWAI_STATE_BUS_OFF
                ? ObdStatus::BUS_OFF
                : ObdStatus::DRIVER_ERROR;

        return false;
    }

    // Do not start a request if the bus still
    // has queued frames or pending transmissions.
    if (status.msgs_to_rx != 0 ||
        status.msgs_to_tx != 0)
    {
        return false;
    }

    twai_message_t message = {};

    message.identifier = request_id;

    message.data_length_code = 8;

    message.extd = 0;
    message.rtr = 0;

    // Single-shot transmission:
    // disable automatic retransmission.
    message.ss = 1;

    message.data[0] = 0x02;
    message.data[1] = 0x01;
    message.data[2] = pid;

    current_result = ObdResult{};

    current_result.pid = pid;

    current_result.request_id = request_id;

    current_result.status =
        ObdStatus::WAITING;

    request_start_us = esp_timer_get_time();

    esp_err_t result = can_transmit(message);

    if (result != ESP_OK)
    {
        current_result.status =
            ObdStatus::TX_FAILED;

        return false;
    }

    return true;
}


// =============================================
// Nonblocking protocol processing
// =============================================

void obd_driver_poll()
{
    uint32_t alerts = 0;

    esp_err_t alert_result =
        can_read_alerts(alerts);


    // =========================================
    // Process transmission alerts
    // =========================================

    if (alert_result == ESP_OK)
    {
        if (alerts & TWAI_ALERT_BUS_OFF)
        {
            current_result.status =
                ObdStatus::BUS_OFF;

            return;
        }

        if (current_result.status ==
            ObdStatus::WAITING)
        {
            if (alerts & TWAI_ALERT_TX_FAILED)
            {
                current_result.status =
                    ObdStatus::TX_FAILED;

                return;
            }

            if (alerts & TWAI_ALERT_TX_SUCCESS)
            {
                current_result.tx_acknowledged =
                    true;
            }
        }
    }
    else if (alert_result != ESP_ERR_TIMEOUT)
    {
        current_result.status =
            ObdStatus::DRIVER_ERROR;

        return;
    }


    // =========================================
    // Drain receive queue
    // =========================================

    twai_message_t message = {};

    for (int i = 0; i < 128; i++)
    {
        esp_err_t result =
            can_try_receive(message);

        if (result == ESP_ERR_TIMEOUT)
        {
            break;
        }

        if (result != ESP_OK)
        {
            current_result.status =
                ObdStatus::DRIVER_ERROR;

            return;
        }

        process_response(message);
    }

    // =============================================
    // Complete physical requests immediately
    // =============================================

    if (current_result.status == ObdStatus::WAITING &&
        current_result.request_id != OBD_FUNCTIONAL_ID &&
        current_result.tx_acknowledged &&
        current_result.response_count == 1 &&
        !current_result.responses[0].negative)
    {
        current_result.status = ObdStatus::COMPLETE;

        return;
    }


    // =========================================
    // Complete response collection window
    // =========================================

    if (current_result.status ==
        ObdStatus::WAITING)
    {
        int64_t elapsed_us =
            esp_timer_get_time() -
            request_start_us;

        if (elapsed_us >= OBD_TIMEOUT_US)
        {
            if (!current_result.tx_acknowledged)
            {
                current_result.status =
                    ObdStatus::TX_TIMEOUT;
            }
            else if (
                current_result.response_count > 0)
            {
                current_result.status =
                    ObdStatus::COMPLETE;
            }
            else
            {
                current_result.status =
                    ObdStatus::NO_RESPONSE;
            }
        }
    }
}


// =============================================
// Public status accessors
// =============================================

bool obd_driver_busy()
{
    return current_result.status ==
        ObdStatus::WAITING;
}


ObdResult obd_driver_get_result()
{
    return current_result;
}


const char *obd_driver_status_text(
    ObdStatus status
)
{
    switch (status)
    {
        case ObdStatus::IDLE:
            return "Ready";

        case ObdStatus::WAITING:
            return "Waiting for response";

        case ObdStatus::COMPLETE:
            return "Response received";

        case ObdStatus::NO_RESPONSE:
            return "ACK received, no response";

        case ObdStatus::TX_FAILED:
            return "CAN transmission failed";

        case ObdStatus::TX_TIMEOUT:
            return "Transmission timed out";

        case ObdStatus::BUS_OFF:
            return "Bus off - disconnect";

        case ObdStatus::DRIVER_ERROR:
            return "CAN driver error";

        default:
            return "Unknown";
    }
}