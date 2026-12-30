#pragma once

#include "lvgl.h"
#include "widget.hpp"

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