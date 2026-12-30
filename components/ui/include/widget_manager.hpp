#pragma once

#include "lvgl.h"
#include "widget.hpp"

#include <cstdint>
#include <cstddef>

using WidgetId = uint32_t;

static constexpr WidgetId INVALID_WIDGET_ID = 0;

// Create a new widget
WidgetId widget_manager_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t x,
    lv_coord_t y,
    lv_coord_t width,
    lv_coord_t height
);

// Update all widgets associated with a signal
std::size_t widget_manager_update(
    SignalId signal_id,
    float value
);

// Resize an existing widget
bool widget_manager_resize(
    WidgetId id,
    lv_coord_t width,
    lv_coord_t height
);

// Change a widget's position
bool widget_manager_move(
    WidgetId id,
    lv_coord_t x,
    lv_coord_t y
);

// Remove an individual widget
bool widget_manager_remove(
    WidgetId id
);

// Remove all managed widgets
void widget_manager_clear();

// Get the number of active widgets
std::size_t widget_manager_count();

lv_obj_t *widget_manager_get_container(
    WidgetId id
);

bool widget_manager_valid_size(
    GaugeType type,
    lv_coord_t width,
    lv_coord_t height
);