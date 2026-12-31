#pragma once

#include "lvgl.h"
#include "widget.hpp"

struct CircularWidget
{
    lv_obj_t *container;
    lv_obj_t *arc;
    lv_obj_t *name_label;
    lv_obj_t *value_label;
    lv_obj_t *unit_label;

    float min_value;
    float max_value;
    uint8_t decimal_places = 0;

    // Rendering cache
    bool render_cache_initialized = false;
    bool last_sample_valid = false;

    float last_rendered_value = 0.0f;

    float last_rendered_min = 0.0f;
    float last_rendered_max = 0.0f;

    uint8_t last_rendered_decimals = 0;

    // Arc interpolation state
    bool arc_target_initialized = false;

    int16_t last_arc_target = 0;
};

CircularWidget circular_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
);

void circular_widget_resize(
    CircularWidget &widget,
    lv_coord_t width,
    lv_coord_t height
);

void circular_widget_set_value(
    CircularWidget &widget,
    float value
);

void circular_widget_suspend_animation(
    CircularWidget &widget
);