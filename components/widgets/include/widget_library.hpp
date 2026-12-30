#pragma once

#include <cstdint>
#include <vector>
#include "widget.hpp"

enum class WidgetCategory : uint8_t
{
    ENGINE_PERFORMANCE,
    TEMPERATURE,
    FUEL_SYSTEM,
    VEHICLE_HEALTH
};

namespace WidgetLibrary
{
    extern const std::vector<Widget> widgets;

    WidgetCategory get_category(
        const Widget &widget
    );
}