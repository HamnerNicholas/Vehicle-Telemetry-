#pragma once

#include "lvgl.h"
#include "widget.hpp"
#include <cstdint>

struct StatusWidget
{
    lv_obj_t *container;
    lv_obj_t *indicator;
    lv_obj_t *name_label;
    lv_obj_t *status_label;

    uint32_t accent_color;

    // Possible rendered states
    enum class RenderState : uint8_t
    {
        UNINITIALIZED,
        UNAVAILABLE,
        OFF,
        ON
    };

    // Rendering cache
    RenderState last_rendered_state =
        RenderState::UNINITIALIZED;

    uint32_t last_rendered_color = 0;
};

StatusWidget status_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
);

void status_widget_resize(
    StatusWidget &widget,
    lv_coord_t width,
    lv_coord_t height
);

void status_widget_set_value(
    StatusWidget &widget,
    float value
);