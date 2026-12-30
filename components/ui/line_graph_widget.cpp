#include "line_graph_widget.hpp"
#include <cstdio>
#include <cmath>
#include "widget_format.hpp" 

static constexpr uint16_t HISTORY_POINTS = 60;

LineGraphWidget line_graph_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
)
{
    LineGraphWidget widget{};

    widget.min_value = config.min_value;
    widget.max_value = config.max_value;
    widget.unit = config.unit;

    widget.decimal_places = config.decimal_places;

    // Container
    widget.container = lv_obj_create(parent);

    lv_obj_set_style_bg_color(
        widget.container,
        lv_color_hex(config.background_color), 0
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

    lv_label_set_text(
        widget.name_label, config.name.c_str()
    );

    lv_obj_set_style_text_color(
        widget.name_label,
        lv_color_hex(0x94A3B8), 0
    );

    lv_label_set_long_mode(
        widget.name_label, LV_LABEL_LONG_DOT
    );

    lv_obj_set_style_text_align(
        widget.name_label, LV_TEXT_ALIGN_CENTER, 0
    );

    // Latest telemetry value
    widget.value_label =
        lv_label_create(widget.container);

    lv_label_set_text(widget.value_label, "N/A");

    lv_obj_set_style_text_color(
        widget.value_label,
        lv_color_hex(0xFFFFFF), 0
    );

    // Chart
    widget.chart = lv_chart_create(widget.container);

    lv_chart_set_type(
        widget.chart, LV_CHART_TYPE_LINE
    );

    lv_chart_set_point_count(
        widget.chart, HISTORY_POINTS
    );

    lv_chart_set_update_mode(
        widget.chart, LV_CHART_UPDATE_MODE_SHIFT
    );

    // Normalized internal chart range
    lv_chart_set_range(
        widget.chart,
        LV_CHART_AXIS_PRIMARY_Y,
        0, 1000
    );

    lv_chart_set_div_line_count(
        widget.chart, 5, 6
    );

    lv_obj_set_style_bg_color(
        widget.chart,
        lv_color_hex(config.background_color), 0
    );

    lv_obj_set_style_bg_opa(
        widget.chart, LV_OPA_COVER, 0
    );

    lv_obj_set_style_border_width(
        widget.chart, 0, 0
    );

    lv_obj_set_style_pad_all(
        widget.chart, 0, 0
    );

    lv_obj_set_style_line_color(
        widget.chart,
        lv_color_hex(0x334155),
        LV_PART_MAIN
    );

    lv_obj_set_style_line_width(
        widget.chart, 2, LV_PART_ITEMS
    );

    // Hide individual point markers
    lv_obj_set_style_size(
        widget.chart, 0, LV_PART_INDICATOR
    );

    lv_obj_clear_flag(
        widget.chart, LV_OBJ_FLAG_SCROLLABLE
    );

    // Create data series
    widget.series = lv_chart_add_series(
        widget.chart,
        lv_color_hex(config.accent_color),
        LV_CHART_AXIS_PRIMARY_Y
    );

    // Start with an empty graph
    lv_chart_set_all_value(
        widget.chart,
        widget.series,
        LV_CHART_POINT_NONE
    );

    // Range description
    widget.range_label =
        lv_label_create(widget.container);

    char buffer[128];

    std::snprintf(
        buffer,
        sizeof(buffer),
        "Range: %.*f - %.*f %s",
        static_cast<int>(widget.decimal_places),
        static_cast<double>(config.min_value),
        static_cast<int>(widget.decimal_places),
        static_cast<double>(config.max_value),
        config.unit.c_str()
    );

    lv_label_set_text(widget.range_label, buffer);

    lv_obj_set_style_text_color(
        widget.range_label,
        lv_color_hex(0x94A3B8), 0
    );

    line_graph_widget_resize(widget, width, height);

    return widget;
}

void line_graph_widget_resize(
    LineGraphWidget &widget,
    lv_coord_t width,
    lv_coord_t height
)
{
    lv_obj_set_size(widget.container, width, height);

    // Signal name
    lv_obj_set_width(
        widget.name_label, width - 16
    );

    lv_obj_align(
        widget.name_label,
        LV_ALIGN_TOP_MID, 0, 6
    );

    // Value font
    const lv_font_t *font = LV_FONT_DEFAULT;

#if LV_FONT_MONTSERRAT_24
    font = &lv_font_montserrat_24;
#endif

    lv_obj_set_style_text_font(
        widget.value_label, font, 0
    );

    lv_obj_align(
        widget.value_label,
        LV_ALIGN_TOP_MID, 0, 24
    );

    // Chart dimensions
    lv_obj_set_size(
        widget.chart,
        width - 24,
        height - 88
    );

    lv_obj_align(
        widget.chart,
        LV_ALIGN_BOTTOM_MID, 0, -28
    );

    // Range label
    lv_obj_align(
        widget.range_label,
        LV_ALIGN_BOTTOM_MID, 0, -6
    );
}

void line_graph_widget_set_value(
    LineGraphWidget &widget,
    float value
)
{
    float range =
        widget.max_value - widget.min_value;

    if (!std::isfinite(value) || range <= 0.0f)
    {
        lv_label_set_text(widget.value_label, "N/A");

        // Missing sample creates a gap
        lv_chart_set_next_value(
            widget.chart,
            widget.series,
            LV_CHART_POINT_NONE
        );

        return;
    }

    float normalized =
        (value - widget.min_value) / range;

    if (normalized < 0.0f)
        normalized = 0.0f;

    if (normalized > 1.0f)
        normalized = 1.0f;

    // Append new sample
    lv_chart_set_next_value(
        widget.chart,
        widget.series,
        static_cast<lv_coord_t>(
            normalized * 1000.0f
        )
    );

    // Update latest value
    char value_text[64];

    format_widget_value(
        value_text,
        sizeof(value_text),
        value,
        widget.decimal_places
    );

    lv_label_set_text(
        widget.value_label,
        value_text
    );
}