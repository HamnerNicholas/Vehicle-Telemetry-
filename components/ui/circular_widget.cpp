#include "circular_widget.hpp"
#include <cstdio>
#include <cmath>
#include "widget_format.hpp" 

CircularWidget circular_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
)
{
    CircularWidget widget{};

    widget.min_value = config.min_value;
    widget.max_value = config.max_value;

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

    // Circular gauge
    widget.arc = lv_arc_create(widget.container);

    lv_arc_set_rotation(widget.arc, 135);
    lv_arc_set_bg_angles(widget.arc, 0, 270);
    lv_arc_set_range(widget.arc, 0, 1000);
    lv_arc_set_value(widget.arc, 0);

    lv_obj_remove_style(
        widget.arc, nullptr, LV_PART_KNOB
    );

    lv_obj_clear_flag(
        widget.arc, LV_OBJ_FLAG_CLICKABLE
    );

    // Background arc
    lv_obj_set_style_arc_color(
        widget.arc,
        lv_color_hex(0x334155),
        LV_PART_MAIN
    );

    // Indicator arc
    lv_obj_set_style_arc_color(
        widget.arc,
        lv_color_hex(config.accent_color),
        LV_PART_INDICATOR
    );

    lv_obj_set_style_arc_rounded(
        widget.arc, true, LV_PART_INDICATOR
    );

    // Signal name
    widget.name_label =
        lv_label_create(widget.container);

    lv_label_set_text(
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

    // Value label
    widget.value_label =
        lv_label_create(widget.container);

    lv_label_set_text(widget.value_label, "N/A");

    lv_obj_set_style_text_color(
        widget.value_label,
        lv_color_hex(0xFFFFFF),
        0
    );

    // Unit label
    widget.unit_label =
        lv_label_create(widget.container);

    lv_label_set_text(
        widget.unit_label, config.unit.c_str()
    );

    lv_obj_set_style_text_color(
        widget.unit_label,
        lv_color_hex(config.accent_color),
        0
    );

    circular_widget_resize(widget, width, height);

    return widget;
}

void circular_widget_resize(
    CircularWidget &widget,
    lv_coord_t width,
    lv_coord_t height
)
{
    lv_obj_set_size(widget.container, width, height);

    // Keep the arc circular
    lv_coord_t diameter = width - 20;

    if (diameter > height - 36)
    {
        diameter = height - 36;
    }

    lv_coord_t arc_width = diameter / 14;

    lv_obj_set_size(
        widget.arc, diameter, diameter
    );

    lv_obj_set_style_arc_width(
        widget.arc, arc_width, LV_PART_MAIN
    );

    lv_obj_set_style_arc_width(
        widget.arc, arc_width, LV_PART_INDICATOR
    );

    lv_obj_align(
        widget.arc, LV_ALIGN_BOTTOM_MID, 0, -6
    );

    // Signal name
    lv_obj_set_width(
        widget.name_label, width - 12
    );

    lv_obj_align(
        widget.name_label, LV_ALIGN_TOP_MID, 0, 6
    );

    // Select value font
    const lv_font_t *font = LV_FONT_DEFAULT;

#if LV_FONT_MONTSERRAT_24
    font = &lv_font_montserrat_24;
#endif

#if LV_FONT_MONTSERRAT_32
    if (diameter >= 150)
    {
        font = &lv_font_montserrat_32;
    }
#endif

    lv_obj_set_style_text_font(
        widget.value_label, font, 0
    );

    lv_obj_align_to(
        widget.value_label,
        widget.arc,
        LV_ALIGN_CENTER,
        0, -8
    );

    lv_obj_align_to(
        widget.unit_label,
        widget.arc,
        LV_ALIGN_CENTER,
        0, 22
    );
}

void circular_widget_set_value(
    CircularWidget &widget,
    float value
)
{
    float range = widget.max_value - widget.min_value;

    if (!std::isfinite(value) || range <= 0.0f)
    {
        lv_arc_set_value(widget.arc, 0);
        lv_label_set_text(widget.value_label, "N/A");
        return;
    }

    // Normalize telemetry to the arc range
    float normalized =
        (value - widget.min_value) / range;

    if (normalized < 0.0f)
        normalized = 0.0f;

    if (normalized > 1.0f)
        normalized = 1.0f;

    lv_arc_set_value(
        widget.arc,
        static_cast<int16_t>(normalized * 1000.0f)
    );

    // Update displayed value
    char buffer[64];

    format_widget_value(
        buffer,
        sizeof(buffer),
        value,
        widget.decimal_places
    );

    lv_label_set_text(widget.value_label, buffer);
}