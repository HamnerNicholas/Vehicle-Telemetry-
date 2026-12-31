#pragma once

#include "lvgl.h"
#include "widget.hpp"

#include "bar_widget_animation.hpp"

struct HorizontalBarWidget
{
    lv_obj_t *container;
    lv_obj_t *bar;
    lv_obj_t *name_label;
    lv_obj_t *value_label;
    lv_obj_t *min_label;
    lv_obj_t *max_label;

    float min_value;
    float max_value;

    std::string unit;
    uint8_t decimal_places = 0;

    // Rendering cache
    bool render_cache_initialized = false;
    bool last_sample_valid = false;

    float last_rendered_value = 0.0f;

    float last_rendered_min = 0.0f;
    float last_rendered_max = 0.0f;

    uint8_t last_rendered_decimals = 0;
    
    // Interpolation state
    BarAnimationState bar_animation{};
};

HorizontalBarWidget horizontal_bar_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
);

void horizontal_bar_widget_resize(
    HorizontalBarWidget &widget,
    lv_coord_t width,
    lv_coord_t height
);

void horizontal_bar_widget_set_value(
    HorizontalBarWidget &widget,
    float value
);

void horizontal_bar_widget_suspend_animation(
    HorizontalBarWidget &widget
);