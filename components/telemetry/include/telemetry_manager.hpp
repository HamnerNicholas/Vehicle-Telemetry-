#pragma once

#include "telemetry_types.hpp"
#include <cstdint>

struct TelemetryValue
{
    float value = 0.0f;
    bool valid = false;
    uint64_t timestamp_ms = 0;
};

// Initialize all telemetry values
void telemetry_manager_init();

// Store a new telemetry sample
bool telemetry_manager_set(
    SignalId signal_id,
    float value
);

// Retrieve the latest telemetry sample
TelemetryValue telemetry_manager_get(
    SignalId signal_id,
    uint64_t max_age_ms = 0
);

// Mark an individual signal as unavailable
bool telemetry_manager_invalidate(
    SignalId signal_id
);

// Mark all signals as unavailable
void telemetry_manager_invalidate_all();