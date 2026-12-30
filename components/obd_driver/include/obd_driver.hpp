#pragma once

#include <cstdint>
#include <cstddef>


// =============================================
// OBD-II addressing
// =============================================

static constexpr uint32_t OBD_FUNCTIONAL_ID =
    0x7DF;

static constexpr uint32_t OBD_FIRST_RESPONSE_ID =
    0x7E8;

static constexpr uint32_t OBD_LAST_RESPONSE_ID =
    0x7EF;

static constexpr std::size_t OBD_MAX_RESPONSES = 8;

static constexpr std::size_t OBD_MAX_DATA_BYTES = 5;


// =============================================
// Request status
// =============================================

enum class ObdStatus : uint8_t
{
    IDLE,
    WAITING,
    COMPLETE,
    NO_RESPONSE,
    TX_FAILED,
    TX_TIMEOUT,
    BUS_OFF,
    DRIVER_ERROR
};


// =============================================
// Individual ECU response
// =============================================

struct ObdResponse
{
    uint32_t ecu_id = 0;

    uint8_t service = 0;

    uint8_t pid = 0;

    uint8_t data_length = 0;

    uint8_t data[OBD_MAX_DATA_BYTES] = {};

    bool negative = false;

    uint8_t negative_code = 0;
};


// =============================================
// Complete request result
// =============================================

struct ObdResult
{
    ObdStatus status = ObdStatus::IDLE;

    uint8_t pid = 0;

    uint32_t request_id = 0;

    bool tx_acknowledged = false;

    std::size_t response_count = 0;

    ObdResponse responses[OBD_MAX_RESPONSES] = {};
};


// =============================================
// Public interface
// =============================================

// Send one read-only Service 01 request.
bool obd_driver_request(
    uint8_t pid,
    uint32_t request_id = OBD_FUNCTIONAL_ID
);

// Process incoming frames and transmission alerts.
void obd_driver_poll();

// Check if a request is still in progress.
bool obd_driver_busy();

// Retrieve a snapshot of the latest result.
ObdResult obd_driver_get_result();

// Human-readable request status.
const char *obd_driver_status_text(
    ObdStatus status
);