#pragma once

#include "lvgl.h"
#include "widget.hpp"
#include <string>

struct LineGraphWidget
{
    lv_obj_t *container;
    lv_obj_t *chart;
    lv_obj_t *name_label;
    lv_obj_t *value_label;
    lv_obj_t *range_label;

    lv_chart_series_t *series;

    float min_value;
    float max_value;

    std::string unit;
    uint8_t decimal_places = 0;

    // Numerical label rendering cache
    bool render_cache_initialized = false;
    bool last_sample_valid = false;

    float last_rendered_value = 0.0f;

    uint8_t last_rendered_decimals = 0;

    // Independent chart sampling timer
    bool graph_sample_initialized = false;

    uint32_t last_graph_sample_tick = 0;
};

LineGraphWidget line_graph_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
);

void line_graph_widget_resize(
    LineGraphWidget &widget,
    lv_coord_t width,
    lv_coord_t height
);

void line_graph_widget_set_value(
    LineGraphWidget &widget,
    float value
);