#pragma once

#include "widget.hpp"

#include <cstdio>
#include <cmath>
#include <cstddef>

// =============================================
// Format a widget measurement
// =============================================

inline void format_widget_value(
    char *buffer,
    std::size_t buffer_size,
    float value,
    uint8_t decimal_places
)
{
    if (!std::isfinite(value))
    {
        std::snprintf(
            buffer,
            buffer_size,
            "N/A"
        );

        return;
    }

    // Limit precision to supported values
    if (decimal_places > WIDGET_MAX_DECIMAL_PLACES)
    {
        decimal_places = WIDGET_MAX_DECIMAL_PLACES;
    }

    std::snprintf(
        buffer,
        buffer_size,
        "%.*f",
        static_cast<int>(decimal_places),
        static_cast<double>(value)
    );
}