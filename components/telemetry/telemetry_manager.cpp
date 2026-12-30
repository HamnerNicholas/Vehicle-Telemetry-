#include "telemetry_manager.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

#include <cstddef>
#include <cmath>


// =============================================
// Supported telemetry signals
// =============================================

static constexpr SignalId signal_ids[] =
{
    // Existing signals
    SignalId::ENGINE_RPM,
    SignalId::VEHICLE_SPEED,
    SignalId::COOLANT_TEMP,
    SignalId::ENGINE_LOAD,
    SignalId::THROTTLE,
    SignalId::OIL_TEMP,
    SignalId::INTAKE_TEMP,
    SignalId::BATTERY_VOLTAGE,
    SignalId::FUEL_LEVEL,

    // Engine performance
    SignalId::ACCEL_PEDAL_D,
    SignalId::RELATIVE_THROTTLE,
    SignalId::MASS_AIR_FLOW,
    SignalId::MANIFOLD_PRESSURE,
    SignalId::TIMING_ADVANCE,
    SignalId::BAROMETRIC_PRESSURE,
    SignalId::ABS_ENGINE_LOAD,

    // Temperatures
    SignalId::AMBIENT_TEMP,
    SignalId::CATALYST_TEMP_B1S1,
    SignalId::CATALYST_TEMP_B2S1,

    // Fuel system
    SignalId::STFT_B1,
    SignalId::LTFT_B1,
    SignalId::STFT_B2,
    SignalId::LTFT_B2,
    SignalId::FUEL_PRESSURE,
    SignalId::FUEL_RAIL_PRESSURE,
    SignalId::ENGINE_FUEL_RATE,
    SignalId::COMMANDED_EQ_RATIO,
    SignalId::O2_SENSOR_1_VOLTAGE,
    SignalId::O2_SENSOR_2_VOLTAGE,
    SignalId::ETHANOL_PERCENT,

    // Vehicle health
    SignalId::MIL_STATUS,
    SignalId::DTC_COUNT,
    SignalId::ENGINE_RUN_TIME,
    SignalId::DISTANCE_SINCE_CLEAR,
    SignalId::DISTANCE_MIL_ON,
    SignalId::TIME_SINCE_CLEAR,
    SignalId::TIME_MIL_ON,
    SignalId::WARMUP_CYCLES,

    // Manufacturer-specific
    SignalId::CVT_TEMP,
    SignalId::CVT_RATIO
};
static constexpr std::size_t SIGNAL_COUNT =
    sizeof(signal_ids) / sizeof(signal_ids[0]);


// =============================================
// Telemetry storage
// =============================================

static TelemetryValue telemetry_values[SIGNAL_COUNT]{};

static portMUX_TYPE telemetry_lock =
    portMUX_INITIALIZER_UNLOCKED;


// =============================================
// Internal helper functions
// =============================================

static std::size_t find_signal_index(
    SignalId signal_id
)
{
    for (std::size_t i = 0; i < SIGNAL_COUNT; i++)
    {
        if (signal_ids[i] == signal_id)
        {
            return i;
        }
    }

    return SIGNAL_COUNT;
}


static uint64_t get_timestamp_ms()
{
    return static_cast<uint64_t>(
        esp_timer_get_time() / 1000
    );
}


// =============================================
// Initialization
// =============================================

void telemetry_manager_init()
{
    taskENTER_CRITICAL(&telemetry_lock);

    for (auto &sample : telemetry_values)
    {
        sample = TelemetryValue{};
    }

    taskEXIT_CRITICAL(&telemetry_lock);
}


// =============================================
// Store telemetry
// =============================================

bool telemetry_manager_set(
    SignalId signal_id,
    float value
)
{
    std::size_t index =
        find_signal_index(signal_id);

    if (index == SIGNAL_COUNT)
    {
        return false;
    }

    // Reject invalid numeric values
    if (!std::isfinite(value))
    {
        telemetry_manager_invalidate(signal_id);
        return false;
    }

    taskENTER_CRITICAL(&telemetry_lock);

    telemetry_values[index].value = value;
    telemetry_values[index].valid = true;

    telemetry_values[index].timestamp_ms =
        get_timestamp_ms();

    taskEXIT_CRITICAL(&telemetry_lock);

    return true;
}


// =============================================
// Retrieve telemetry
// =============================================

TelemetryValue telemetry_manager_get(
    SignalId signal_id,
    uint64_t max_age_ms
)
{
    std::size_t index =
        find_signal_index(signal_id);

    if (index == SIGNAL_COUNT)
    {
        return TelemetryValue{};
    }

    // Copy the stored sample safely
    taskENTER_CRITICAL(&telemetry_lock);

    TelemetryValue sample =
        telemetry_values[index];

    taskEXIT_CRITICAL(&telemetry_lock);

    // Check whether the sample is stale
    if (sample.valid && max_age_ms > 0)
    {
        uint64_t age =
            get_timestamp_ms() -
            sample.timestamp_ms;

        if (age > max_age_ms)
        {
            sample.valid = false;
        }
    }

    return sample;
}


// =============================================
// Invalidate an individual signal
// =============================================

bool telemetry_manager_invalidate(
    SignalId signal_id
)
{
    std::size_t index =
        find_signal_index(signal_id);

    if (index == SIGNAL_COUNT)
    {
        return false;
    }

    taskENTER_CRITICAL(&telemetry_lock);

    telemetry_values[index].valid = false;

    taskEXIT_CRITICAL(&telemetry_lock);

    return true;
}


// =============================================
// Invalidate all signals
// =============================================

void telemetry_manager_invalidate_all()
{
    taskENTER_CRITICAL(&telemetry_lock);

    for (auto &sample : telemetry_values)
    {
        sample.valid = false;
    }

    taskEXIT_CRITICAL(&telemetry_lock);
}