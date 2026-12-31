#pragma once

#include <cstddef>
#include <cstdint>

#include "telemetry_types.hpp"


enum class ObdTelemetryState : uint8_t
{
    IDLE,
    DISCOVERING,
    LIVE,
    STOPPED,
    FAULT
};


// Start CAN communication and PID discovery.
bool obd_telemetry_start();

// Stop all communication and invalidate telemetry.
void obd_telemetry_stop();

// Process discovery and scheduled requests.
void obd_telemetry_poll(
    const SignalId *signals,
    std::size_t signal_count
);

// Retrieve the current operating state.
ObdTelemetryState obd_telemetry_get_state();

// Check support for an individual PID on an ECU.
bool obd_telemetry_pid_supported(
    uint32_t ecu_id,
    uint8_t pid
);

// Check whether a signal has an available decoder
// and at least one ECU advertising support.
bool obd_telemetry_signal_supported(
    SignalId signal
);

// Number of responding ECUs discovered.
std::size_t obd_telemetry_ecu_count();

// Whether any advertised discovery range failed.
bool obd_telemetry_discovery_partial();

const char *obd_telemetry_get_fault_text();