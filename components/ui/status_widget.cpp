#include "status_widget.hpp"
#include <cmath>

#include "widget_render_utils.hpp"

StatusWidget status_widget_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t width,
    lv_coord_t height
)
{
    StatusWidget widget{};

    widget.accent_color = config.accent_color;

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

    widget_set_text_if_changed(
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

    // Circular indicator
    widget.indicator = lv_obj_create(widget.container);

    lv_obj_set_style_radius(
        widget.indicator, LV_RADIUS_CIRCLE, 0
    );

    lv_obj_set_style_bg_opa(
        widget.indicator, LV_OPA_COVER, 0
    );

    lv_obj_set_style_bg_color(
        widget.indicator,
        lv_color_hex(0x475569), 0
    );

    lv_obj_set_style_border_width(
        widget.indicator, 0, 0
    );

    lv_obj_clear_flag(
        widget.indicator, LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_clear_flag(
        widget.indicator, LV_OBJ_FLAG_CLICKABLE
    );

    // Status label
    widget.status_label =
        lv_label_create(widget.container);

    widget_set_text_if_changed(widget.status_label, "N/A");

    lv_obj_set_style_text_color(
        widget.status_label,
        lv_color_hex(0x94A3B8), 0
    );

    status_widget_resize(widget, width, height);

    return widget;
}

void status_widget_resize(
    StatusWidget &widget,
    lv_coord_t width,
    lv_coord_t height
)
{
    lv_obj_set_size(widget.container, width, height);

    // Signal name
    lv_obj_set_width(widget.name_label, width - 12);

    lv_obj_align(
        widget.name_label,
        LV_ALIGN_TOP_MID, 0, 8
    );

    // Scale indicator diameter
    lv_coord_t diameter = width / 3;

    if (diameter > height / 3)
        diameter = height / 3;

    lv_obj_set_size(
        widget.indicator,
        diameter,
        diameter
    );

    lv_obj_align(
        widget.indicator,
        LV_ALIGN_CENTER, 0, -4
    );

    // Status font
    const lv_font_t *font = LV_FONT_DEFAULT;

#if LV_FONT_MONTSERRAT_24
    font = &lv_font_montserrat_24;
#endif

#if LV_FONT_MONTSERRAT_32
    if (height >= 160 && width >= 140)
    {
        font = &lv_font_montserrat_32;
    }
#endif

    lv_obj_set_style_text_font(
        widget.status_label, font, 0
    );

    lv_obj_align(
        widget.status_label,
        LV_ALIGN_BOTTOM_MID, 0, -12
    );

    // Invalidate rendering cache after resizing
    widget.last_rendered_state =
        StatusWidget::RenderState::UNINITIALIZED;
}

void status_widget_set_value(
    StatusWidget &widget,
    float value
)
{
    using RenderState = StatusWidget::RenderState;

    RenderState state;

    uint32_t indicator_color;
    const char *status_text;


    // =============================================
    // Determine current status
    // =============================================

    if (!std::isfinite(value) || value < 0.0f)
    {
        state = RenderState::UNAVAILABLE;

        indicator_color = 0x475569;
        status_text = "N/A";
    }
    else if (value > 0.0f)
    {
        state = RenderState::ON;

        indicator_color = widget.accent_color;
        status_text = "ON";
    }
    else
    {
        state = RenderState::OFF;

        indicator_color = 0x64748B;
        status_text = "OFF";
    }


    // =============================================
    // Skip redundant rendering
    // =============================================

    if (state == widget.last_rendered_state &&
        indicator_color == widget.last_rendered_color)
    {
        return;
    }


    // =============================================
    // Update colors only when necessary
    // =============================================

    if (widget.last_rendered_state ==
            RenderState::UNINITIALIZED ||
        indicator_color != widget.last_rendered_color)
    {
        const lv_color_t color =
            lv_color_hex(indicator_color);

        lv_obj_set_style_bg_color(
            widget.indicator,
            color,
            0
        );

        lv_obj_set_style_text_color(
            widget.status_label,
            color,
            0
        );
    }


    // =============================================
    // Update status label
    // =============================================

    widget_set_text_if_changed(
        widget.status_label,
        status_text
    );


    // =============================================
    // Update rendering cache
    // =============================================

    widget.last_rendered_state = state;

    widget.last_rendered_color = indicator_color;
}