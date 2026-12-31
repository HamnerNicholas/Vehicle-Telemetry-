#include "numeric_widget.hpp"
#include <cstdio>
#include "widget_format.hpp" 

#include "widget_render_utils.hpp"

#include <cmath>

NumericWidget numeric_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
)
{
    NumericWidget widget{};

    // Container
    widget.container = lv_obj_create(parent);

    widget.decimal_places = config.decimal_places;

    lv_obj_set_style_bg_color(
        widget.container,
        lv_color_hex(config.background_color),
        0
    );

    lv_obj_set_style_bg_opa(
        widget.container, LV_OPA_COVER, 0
    );

    lv_obj_set_style_border_width(
        widget.container, 0, 0
    );

    lv_obj_set_style_radius(
        widget.container, 8, 0
    );

    lv_obj_set_style_pad_all(
        widget.container, 0, 0
    );

    lv_obj_clear_flag(
        widget.container, LV_OBJ_FLAG_SCROLLABLE
    );

    // Signal name
    widget.name_label =
        lv_label_create(widget.container);

    widget_set_text_if_changed(
        widget.name_label, config.name.c_str()
    );

    lv_obj_set_style_text_color(
        widget.name_label,
        lv_color_hex(0x94A3B8),
        0
    );

    lv_label_set_long_mode(
        widget.name_label, LV_LABEL_LONG_DOT
    );

    lv_obj_set_style_text_align(
        widget.name_label, LV_TEXT_ALIGN_CENTER, 0
    );

    // Telemetry value
    widget.value_label =
        lv_label_create(widget.container);

    widget_set_text_if_changed(widget.value_label, "N/A");

    lv_obj_set_style_text_color(
        widget.value_label,
        lv_color_hex(0xFFFFFF),
        0
    );

    // Unit
    widget.unit_label =
        lv_label_create(widget.container);

    widget_set_text_if_changed(
        widget.unit_label, config.unit.c_str()
    );

    lv_obj_set_style_text_color(
        widget.unit_label,
        lv_color_hex(config.accent_color),
        0
    );

    // Apply initial dimensions
    numeric_widget_resize(widget, width, height);

    return widget;
}

void numeric_widget_resize(
    NumericWidget &widget,
    lv_coord_t width,
    lv_coord_t height
)
{
    lv_obj_set_size(
        widget.container, width, height
    );

    lv_coord_t padding = height / 12;

    // Prevent long names from overflowing
    lv_obj_set_width(
        widget.name_label, width - 12
    );

    lv_obj_align(
        widget.name_label,
        LV_ALIGN_TOP_MID,
        0, padding
    );

    // Select a font based on widget dimensions
    const lv_font_t *value_font = LV_FONT_DEFAULT;

#if LV_FONT_MONTSERRAT_24
    value_font = &lv_font_montserrat_24;
#endif

#if LV_FONT_MONTSERRAT_32
    if (height >= 110 && width >= 140)
    {
        value_font = &lv_font_montserrat_32;
    }
#endif

    lv_obj_set_style_text_font(
        widget.value_label,
        value_font,
        0
    );

    lv_obj_center(widget.value_label);

    lv_obj_align(
        widget.unit_label,
        LV_ALIGN_BOTTOM_MID,
        0, -padding
    );

    // Force refresh after layout changes
    widget.render_cache_initialized = false;
}

void numeric_widget_set_value(
    NumericWidget &widget,
    float value
)
{
    const bool valid = std::isfinite(value);


    // =============================================
    // Skip redundant rendering
    // =============================================

    if (widget.render_cache_initialized)
    {
        // Already displaying N/A
        if (!valid && !widget.last_sample_valid)
        {
            return;
        }

        // Measurement and precision unchanged
        if (valid &&
            widget.last_sample_valid &&
            value == widget.last_rendered_value &&
            widget.decimal_places ==
                widget.last_rendered_decimals)
        {
            return;
        }
    }


    // =============================================
    // Update rendering cache
    // =============================================

    widget.render_cache_initialized = true;

    widget.last_sample_valid = valid;

    widget.last_rendered_value = value;

    widget.last_rendered_decimals =
        widget.decimal_places;


    // =============================================
    // Handle invalid telemetry
    // =============================================

    if (!valid)
    {
        widget_set_text_if_changed(
            widget.value_label,
            "N/A"
        );

        return;
    }


    // =============================================
    // Format and display measurement
    // =============================================

    char value_text[64];

    format_widget_value(
        value_text,
        sizeof(value_text),
        value,
        widget.decimal_places
    );

    widget_set_text_if_changed(
        widget.value_label,
        value_text
    );
}