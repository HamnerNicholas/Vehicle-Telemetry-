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