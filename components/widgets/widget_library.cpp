#include "widget_library.hpp"

namespace WidgetLibrary
{
    // =========================================
    // Default widget colors
    // =========================================

    static constexpr uint32_t BACKGROUND = 0x101820;

    static constexpr uint32_t BLUE   = 0x38BDF8;
    static constexpr uint32_t GREEN  = 0x4ADE80;
    static constexpr uint32_t ORANGE = 0xFB923C;
    static constexpr uint32_t YELLOW = 0xFACC15;
    static constexpr uint32_t RED    = 0xF87171;
    static constexpr uint32_t PURPLE = 0xA78BFA;
    static constexpr uint32_t WHITE  = 0xFFFFFF;


    // =========================================
    // Short type aliases
    // =========================================

    using G = GaugeType;
    using S = SignalId;


    // =========================================
    // Widget template constructor
    // =========================================

    static Widget make_widget(
        const char *name,
        const char *unit,
        GaugeType type,
        uint32_t accent,
        SignalId signal,
        float minimum,
        float maximum,
        uint8_t decimal_places = 0
    )
    {
        return Widget
        {
            name,
            unit,
            type,
            BACKGROUND,
            accent,
            signal,
            minimum,
            maximum,
            decimal_places
        };
    }

    // =========================================
    // Premade widget library
    // =========================================

    const std::vector<Widget> widgets =
    {
        // =====================================
        // Engine performance
        // =====================================

        make_widget(
            "Engine RPM", "RPM",
            G::CIRCULAR, BLUE,
            S::ENGINE_RPM, 0, 6500
        ),

        make_widget(
            "Vehicle Speed", "MPH",
            G::NUMERIC, BLUE,
            S::VEHICLE_SPEED, 0, 120
        ),

        make_widget(
            "Engine Load", "%",
            G::HORIZONTAL_BAR, GREEN,
            S::ENGINE_LOAD, 0, 100
        ),

        make_widget(
            "Throttle Position", "%",
            G::HORIZONTAL_BAR, GREEN,
            S::THROTTLE, 0, 100
        ),

        make_widget(
            "Accelerator Pedal D", "%",
            G::HORIZONTAL_BAR, GREEN,
            S::ACCEL_PEDAL_D, 0, 100
        ),

        make_widget(
            "Relative Throttle", "%",
            G::HORIZONTAL_BAR, GREEN,
            S::RELATIVE_THROTTLE, 0, 100
        ),

        make_widget(
            "Mass Air Flow", "g/s",
            G::LINE_GRAPH, BLUE,
            S::MASS_AIR_FLOW, 0, 200,
            1
        ),

        make_widget(
            "Manifold Pressure", "kPa",
            G::CIRCULAR, PURPLE,
            S::MANIFOLD_PRESSURE, 0, 120
        ),

        make_widget(
            "Ignition Timing Advance", "deg",
            G::LINE_GRAPH, PURPLE,
            S::TIMING_ADVANCE, -30, 60,
            1
        ),

        make_widget(
            "Barometric Pressure", "kPa",
            G::NUMERIC, PURPLE,
            S::BAROMETRIC_PRESSURE, 70, 110
        ),

        make_widget(
            "Absolute Engine Load", "%",
            G::HORIZONTAL_BAR, GREEN,
            S::ABS_ENGINE_LOAD, 0, 200
        ),

        // =====================================
        // Temperature monitoring
        // =====================================

        make_widget(
            "Coolant Temperature", "F",
            G::NUMERIC, ORANGE,
            S::COOLANT_TEMP, 0, 260
        ),

        make_widget(
            "Engine Oil Temperature", "F",
            G::CIRCULAR, ORANGE,
            S::OIL_TEMP, 0, 300
        ),

        make_widget(
            "Intake Air Temperature", "F",
            G::NUMERIC, ORANGE,
            S::INTAKE_TEMP, -40, 200
        ),

        make_widget(
            "Ambient Air Temperature", "F",
            G::NUMERIC, ORANGE,
            S::AMBIENT_TEMP, -40, 140
        ),

        make_widget(
            "Catalyst Temperature B1S1", "F",
            G::NUMERIC, ORANGE,
            S::CATALYST_TEMP_B1S1, 0, 2000
        ),

        make_widget(
            "Catalyst Temperature B2S1", "F",
            G::NUMERIC, ORANGE,
            S::CATALYST_TEMP_B2S1, 0, 2000
        ),

        make_widget(
            "CVT Fluid Temperature", "F",
            G::NUMERIC, YELLOW,
            S::CVT_TEMP, 0, 260
        ),

        // =====================================
        // Fuel system
        // =====================================

        make_widget(
            "Fuel Level", "%",
            G::VERTICAL_BAR, GREEN,
            S::FUEL_LEVEL, 0, 100
        ),

        make_widget(
            "Short-Term Fuel Trim B1", "%",
            G::LINE_GRAPH, GREEN,
            S::STFT_B1, -25, 25,
            1
        ),

        make_widget(
            "Long-Term Fuel Trim B1", "%",
            G::NUMERIC, GREEN,
            S::LTFT_B1, -25, 25,
            1
        ),

        make_widget(
            "Short-Term Fuel Trim B2", "%",
            G::LINE_GRAPH, GREEN,
            S::STFT_B2, -25, 25,
            1
        ),

        make_widget(
            "Long-Term Fuel Trim B2", "%",
            G::NUMERIC, GREEN,
            S::LTFT_B2, -25, 25,
            1
        ),

        make_widget(
            "Fuel Pressure", "PSI",
            G::CIRCULAR, PURPLE,
            S::FUEL_PRESSURE, 0, 120,
            1
        ),

        make_widget(
            "Fuel Rail Absolute Pressure", "PSI",
            G::NUMERIC, PURPLE,
            S::FUEL_RAIL_PRESSURE, 0, 4000
        ),

        make_widget(
            "Engine Fuel Rate", "gal/h",
            G::NUMERIC, GREEN,
            S::ENGINE_FUEL_RATE, 0, 20,
            1
        ),

        make_widget(
            "Commanded Equivalence Ratio", "",
            G::LINE_GRAPH, GREEN,
            S::COMMANDED_EQ_RATIO, 0.7f, 1.3f,
            1
        ),

        make_widget(
            "Oxygen Sensor 1 Voltage", "V",
            G::LINE_GRAPH, YELLOW,
            S::O2_SENSOR_1_VOLTAGE, 0, 1.275f,
            1
        ),

        make_widget(
            "Oxygen Sensor 2 Voltage", "V",
            G::LINE_GRAPH, YELLOW,
            S::O2_SENSOR_2_VOLTAGE, 0, 1.275f,
            1
        ),

        make_widget(
            "Ethanol Fuel Percentage", "%",
            G::NUMERIC, GREEN,
            S::ETHANOL_PERCENT, 0, 100
        ),

        // =====================================
        // Vehicle health
        // =====================================

        make_widget(
            "Control Module Voltage", "V",
            G::NUMERIC, YELLOW,
            S::BATTERY_VOLTAGE, 8, 16,
            1
        ),

        make_widget(
            "Check Engine Light", "",
            G::STATUS, RED,
            S::MIL_STATUS, 0, 1
        ),

        make_widget(
            "Emissions DTC Count", "Codes",
            G::NUMERIC, RED,
            S::DTC_COUNT, 0, 127
        ),

        make_widget(
            "Engine Running", "",
            G::STATUS, GREEN,
            S::ENGINE_RPM, 0, 1
        ),

        make_widget(
            "Engine Run Time", "min",
            G::NUMERIC, WHITE,
            S::ENGINE_RUN_TIME, 0, 1440
        ),

        make_widget(
            "Distance Since Codes Cleared", "mi",
            G::NUMERIC, WHITE,
            S::DISTANCE_SINCE_CLEAR, 0, 41000
        ),

        make_widget(
            "Distance With MIL On", "mi",
            G::NUMERIC, RED,
            S::DISTANCE_MIL_ON, 0, 41000
        ),

        make_widget(
            "Time Since Codes Cleared", "hr",
            G::NUMERIC, WHITE,
            S::TIME_SINCE_CLEAR, 0, 1100
        ),

        make_widget(
            "Time With MIL On", "min",
            G::NUMERIC, RED,
            S::TIME_MIL_ON, 0, 65535
        ),

        make_widget(
            "Warm-Up Cycles Since Reset", "",
            G::NUMERIC, WHITE,
            S::WARMUP_CYCLES, 0, 255
        )
    };

        WidgetCategory get_category(const Widget &widget)
    {
        switch (widget.signal_id)
        {
            // Temperature monitoring
            case S::COOLANT_TEMP:
            case S::OIL_TEMP:
            case S::INTAKE_TEMP:
            case S::AMBIENT_TEMP:
            case S::CATALYST_TEMP_B1S1:
            case S::CATALYST_TEMP_B2S1:
            case S::CVT_TEMP:

                return WidgetCategory::TEMPERATURE;


            // Fuel system
            case S::FUEL_LEVEL:
            case S::STFT_B1:
            case S::LTFT_B1:
            case S::STFT_B2:
            case S::LTFT_B2:
            case S::FUEL_PRESSURE:
            case S::FUEL_RAIL_PRESSURE:
            case S::ENGINE_FUEL_RATE:
            case S::COMMANDED_EQ_RATIO:
            case S::O2_SENSOR_1_VOLTAGE:
            case S::O2_SENSOR_2_VOLTAGE:
            case S::ETHANOL_PERCENT:

                return WidgetCategory::FUEL_SYSTEM;


            // Vehicle health
            case S::BATTERY_VOLTAGE:
            case S::MIL_STATUS:
            case S::DTC_COUNT:
            case S::ENGINE_RUN_TIME:
            case S::DISTANCE_SINCE_CLEAR:
            case S::DISTANCE_MIL_ON:
            case S::TIME_SINCE_CLEAR:
            case S::TIME_MIL_ON:
            case S::WARMUP_CYCLES:

                return WidgetCategory::VEHICLE_HEALTH;


            // RPM has both a gauge and status template
            case S::ENGINE_RPM:

                return widget.gauge_type == G::STATUS
                    ? WidgetCategory::VEHICLE_HEALTH
                    : WidgetCategory::ENGINE_PERFORMANCE;


            default:

                return WidgetCategory::ENGINE_PERFORMANCE;
        }
    }
}
