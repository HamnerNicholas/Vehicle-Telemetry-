#pragma once

#include "lvgl.h"
#include "widget.hpp"

struct NumericWidget
{
    lv_obj_t *container;
    lv_obj_t *name_label;
    lv_obj_t *value_label;
    lv_obj_t *unit_label;
    uint8_t decimal_places = 0;

    // Rendering cache
    bool render_cache_initialized = false;
    bool last_sample_valid = false;

    float last_rendered_value = 0.0f;

    uint8_t last_rendered_decimals = 0;
};

NumericWidget numeric_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
);

void numeric_widget_resize(
    NumericWidget &widget,
    lv_coord_t width,
    lv_coord_t height
);

void numeric_widget_set_value(
    NumericWidget &widget,
    float value
);