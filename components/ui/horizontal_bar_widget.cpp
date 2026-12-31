#include "horizontal_bar_widget.hpp"
#include <cstdio>
#include <cmath>
#include "widget_format.hpp"

#include "widget_render_utils.hpp"

HorizontalBarWidget horizontal_bar_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
)
{
    HorizontalBarWidget widget{};

    widget.min_value = config.min_value;
    widget.max_value = config.max_value;
    widget.unit = config.unit;

    widget.decimal_places = config.decimal_places;

    // Container
    widget.container = lv_obj_create(parent);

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

    // Horizontal bar
    widget.bar = lv_bar_create(widget.container);

    lv_bar_set_range(widget.bar, 0, 1000);
    lv_bar_set_value(widget.bar, 0, LV_ANIM_OFF);

    // Bar background
    lv_obj_set_style_bg_color(
        widget.bar,
        lv_color_hex(0x334155),
        LV_PART_MAIN
    );

    lv_obj_set_style_bg_opa(
        widget.bar, LV_OPA_COVER, LV_PART_MAIN
    );

    // Bar indicator
    lv_obj_set_style_bg_color(
        widget.bar,
        lv_color_hex(config.accent_color),
        LV_PART_INDICATOR
    );

    lv_obj_set_style_bg_opa(
        widget.bar, LV_OPA_COVER, LV_PART_INDICATOR
    );

    lv_obj_set_style_radius(
        widget.bar, LV_RADIUS_CIRCLE, LV_PART_MAIN
    );

    lv_obj_set_style_radius(
        widget.bar, LV_RADIUS_CIRCLE, LV_PART_INDICATOR
    );

    // Minimum and maximum labels
    widget.min_label =
        lv_label_create(widget.container);

    widget.max_label =
        lv_label_create(widget.container);

    char buffer[32];

    std::snprintf(
        buffer, sizeof(buffer), "%.0f%s",
        static_cast<double>(config.min_value),
        config.unit.c_str()
    );

    widget_set_text_if_changed(widget.min_label, buffer);

    std::snprintf(
        buffer, sizeof(buffer), "%.0f%s",
        static_cast<double>(config.max_value),
        config.unit.c_str()
    );

    widget_set_text_if_changed(widget.max_label, buffer);

    lv_obj_set_style_text_color(
        widget.min_label,
        lv_color_hex(0x94A3B8),
        0
    );

    lv_obj_set_style_text_color(
        widget.max_label,
        lv_color_hex(0x94A3B8),
        0
    );

    horizontal_bar_widget_resize(widget, width, height);

    return widget;
}

void horizontal_bar_widget_resize(
    HorizontalBarWidget &widget,
    lv_coord_t width,
    lv_coord_t height
)
{
    lv_obj_set_size(widget.container, width, height);

    // Signal name
    lv_obj_set_width(widget.name_label, width - 20);

    lv_obj_align(
        widget.name_label,
        LV_ALIGN_TOP_MID, 0, 6
    );

    // Value font
    const lv_font_t *font = LV_FONT_DEFAULT;

#if LV_FONT_MONTSERRAT_24
    font = &lv_font_montserrat_24;
#endif

#if LV_FONT_MONTSERRAT_32
    if (height >= 120 && width >= 160)
    {
        font = &lv_font_montserrat_32;
    }
#endif

    lv_obj_set_style_text_font(
        widget.value_label, font, 0
    );

    lv_obj_align(
        widget.value_label,
        LV_ALIGN_TOP_MID, 0, 24
    );

    // Scale bar thickness with widget height
    lv_coord_t bar_height = height / 8;

    lv_obj_set_size(
        widget.bar,
        width - 24,
        bar_height
    );

    lv_obj_align(
        widget.bar,
        LV_ALIGN_BOTTOM_MID, 0, -28
    );

    // Range labels
    lv_obj_align(
        widget.min_label,
        LV_ALIGN_BOTTOM_LEFT, 12, -6
    );

    lv_obj_align(
        widget.max_label,
        LV_ALIGN_BOTTOM_RIGHT, -12, -6
    );

    // Invalidate rendering cache after resizing
    widget.render_cache_initialized = false;
}

void horizontal_bar_widget_set_value(
    HorizontalBarWidget &widget,
    float value
)
{
    // =============================================
    // Validate measurement and range
    // =============================================

    const float range =
        widget.max_value - widget.min_value;

    const bool valid =
        std::isfinite(value) &&
        std::isfinite(range) &&
        range > 0.0f;


    // =============================================
    // Skip redundant rendering
    // =============================================

    if (widget.render_cache_initialized)
    {
        // Already displaying invalid telemetry
        if (!valid && !widget.last_sample_valid)
        {
            return;
        }

        // Measurement and configuration unchanged
        if (valid &&
            widget.last_sample_valid &&
            value == widget.last_rendered_value &&
            widget.min_value ==
                widget.last_rendered_min &&
            widget.max_value ==
                widget.last_rendered_max &&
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

    widget.last_rendered_min = widget.min_value;
    widget.last_rendered_max = widget.max_value;

    widget.last_rendered_decimals =
        widget.decimal_places;


    // =============================================
    // Handle invalid telemetry
    // =============================================

    if (!valid)
    {
        // Cancel active interpolation.

        bar_animation_cancel(
            widget.bar,
            widget.bar_animation
        );

        // Immediately reset the indicator.

        lv_bar_set_value(
            widget.bar,
            0,
            LV_ANIM_OFF
        );

        widget_set_text_if_changed(
            widget.value_label,
            "N/A"
        );

        return;
    }


    // =============================================
    // Normalize to internal bar range
    // =============================================

    float normalized =
        (value - widget.min_value) / range;

    if (normalized < 0.0f)
        normalized = 0.0f;

    if (normalized > 1.0f)
        normalized = 1.0f;


    // =============================================
    // Update bar indicator
    // =============================================

    const int32_t bar_value =
        static_cast<int32_t>(
            normalized * 1000.0f
        );

    // Update interpolated indicator.

    bar_animation_set_target(
        widget.bar,
        widget.bar_animation,
        bar_value
    );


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

void horizontal_bar_widget_suspend_animation(
    HorizontalBarWidget &widget
)
{
    bar_animation_cancel(
        widget.bar,
        widget.bar_animation
    );

    widget.render_cache_initialized = false;
}