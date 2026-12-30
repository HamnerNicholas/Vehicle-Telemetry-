#pragma once

#include <cstdint>
#include <string>

#include "telemetry_types.hpp"

enum class GaugeType : uint8_t {
    NUMERIC,
    CIRCULAR,
    HORIZONTAL_BAR,
    VERTICAL_BAR,
    LINE_GRAPH,
    STATUS
};

static constexpr uint8_t WIDGET_MAX_DECIMAL_PLACES = 3;

struct Widget {
    std::string name;
    std::string unit;

    GaugeType gauge_type;

    uint32_t background_color;
    uint32_t accent_color;

    SignalId signal_id;

    float min_value;
    float max_value;

    uint8_t decimal_places = 0;
};