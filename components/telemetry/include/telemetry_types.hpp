#pragma once

#include <cstdint>

enum class SignalId : uint16_t
{
    // =========================================
    // Existing signals
    // =========================================

    ENGINE_RPM          = 0x0001,
    VEHICLE_SPEED       = 0x0002,
    COOLANT_TEMP        = 0x0003,
    ENGINE_LOAD         = 0x0004,
    THROTTLE            = 0x0005,
    OIL_TEMP            = 0x0006,
    INTAKE_TEMP         = 0x0007,
    BATTERY_VOLTAGE     = 0x0008,
    FUEL_LEVEL          = 0x0009,


    // =========================================
    // Engine performance
    // =========================================

    ACCEL_PEDAL_D       = 0x0010,
    RELATIVE_THROTTLE   = 0x0011,
    MASS_AIR_FLOW       = 0x0012,
    MANIFOLD_PRESSURE   = 0x0013,
    TIMING_ADVANCE      = 0x0014,
    BAROMETRIC_PRESSURE = 0x0015,
    ABS_ENGINE_LOAD     = 0x0016,


    // =========================================
    // Temperature monitoring
    // =========================================

    AMBIENT_TEMP        = 0x0020,
    CATALYST_TEMP_B1S1  = 0x0021,
    CATALYST_TEMP_B2S1  = 0x0022,


    // =========================================
    // Fuel system
    // =========================================

    STFT_B1             = 0x0030,
    LTFT_B1             = 0x0031,
    STFT_B2             = 0x0032,
    LTFT_B2             = 0x0033,
    FUEL_PRESSURE       = 0x0034,
    FUEL_RAIL_PRESSURE  = 0x0035,
    ENGINE_FUEL_RATE    = 0x0036,
    COMMANDED_EQ_RATIO  = 0x0037,
    O2_SENSOR_1_VOLTAGE = 0x0038,
    O2_SENSOR_2_VOLTAGE = 0x0039,
    ETHANOL_PERCENT     = 0x003A,


    // =========================================
    // Vehicle health
    // =========================================

    MIL_STATUS          = 0x0040,
    DTC_COUNT           = 0x0041,
    ENGINE_RUN_TIME     = 0x0042,
    DISTANCE_SINCE_CLEAR = 0x0043,
    DISTANCE_MIL_ON     = 0x0044,
    TIME_SINCE_CLEAR    = 0x0045,
    TIME_MIL_ON         = 0x0046,
    WARMUP_CYCLES       = 0x0047,


    // =========================================
    // Manufacturer-specific signals
    // =========================================

    CVT_TEMP            = 0x0100,
    CVT_RATIO           = 0x0101
};