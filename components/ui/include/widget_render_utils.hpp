#pragma once

#include "lvgl.h"
#include <cstring>


// Update a label only when its displayed
// text actually changes.

inline bool widget_set_text_if_changed(
    lv_obj_t *label,
    const char *text
)
{
    if (label == nullptr || text == nullptr)
    {
        return false;
    }

    const char *current =
        lv_label_get_text(label);

    if (current != nullptr &&
        std::strcmp(current, text) == 0)
    {
        return false;
    }

    lv_label_set_text(label, text);

    return true;
}