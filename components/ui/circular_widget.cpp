#include "circular_widget.hpp"
#include <cstdio>
#include <cmath>
#include "widget_format.hpp" 

#include "widget_render_utils.hpp"

// =============================================
// Arc animation configuration
// =============================================

static constexpr bool ENABLE_ARC_INTERPOLATION = true;

static constexpr uint32_t ARC_ANIMATION_MS = 80;


// =============================================
// LVGL animation callback
// =============================================

static void circular_arc_anim_cb(
    void *object,
    int32_t value
)
{
    lv_obj_t *arc =
        static_cast<lv_obj_t *>(object);

    lv_arc_set_value(
        arc,
        static_cast<int16_t>(value)
    );
}

// =============================================
// Update the arc animation target
// =============================================

static void circular_widget_set_arc_target(
    CircularWidget &widget,
    int16_t target
)
{
    // Avoid restarting an animation when the
    // requested target has not changed.

    if (widget.arc_target_initialized &&
        target == widget.last_arc_target)
    {
        return;
    }


    // First valid measurement: update immediately.

    if (!widget.arc_target_initialized ||
        !ENABLE_ARC_INTERPOLATION)
    {
        lv_anim_del(
            widget.arc,
            circular_arc_anim_cb
        );

        lv_arc_set_value(widget.arc, target);

        widget.last_arc_target = target;

        widget.arc_target_initialized = true;

        return;
    }


    // Obtain the current interpolated position.

    const int16_t current =
        lv_arc_get_value(widget.arc);


    // Cancel any previous animation.

    lv_anim_del(
        widget.arc,
        circular_arc_anim_cb
    );

    widget.last_arc_target = target;


    // No animation required.

    if (current == target)
    {
        return;
    }


    // Configure a new animation.

    lv_anim_t animation;

    lv_anim_init(&animation);

    lv_anim_set_var(
        &animation,
        widget.arc
    );

    lv_anim_set_exec_cb(
        &animation,
        circular_arc_anim_cb
    );

    lv_anim_set_values(
        &animation,
        current,
        target
    );

    lv_anim_set_time(
        &animation,
        ARC_ANIMATION_MS
    );

    lv_anim_set_path_cb(
        &animation,
        lv_anim_path_linear
    );


    // Start interpolation.
    // Fall back to an immediate update if allocation fails.

    if (lv_anim_start(&animation) == nullptr)
    {
        lv_arc_set_value(widget.arc, target);
    }
}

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

    // Value label
    widget.value_label =
        lv_label_create(widget.container);

    widget_set_text_if_changed(widget.value_label, "N/A");

    lv_obj_set_style_text_color(
        widget.value_label,
        lv_color_hex(0xFFFFFF),
        0
    );

    // Unit label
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

    // Calculate the arc center relative
    // to the widget container.

    const lv_coord_t arc_center_y =
        (height - diameter) / 2 - 6;

    // Value label
    lv_obj_align(
        widget.value_label,
        LV_ALIGN_CENTER,
        0,
        arc_center_y - 8
    );

    // Unit label
    lv_obj_align(
        widget.unit_label,
        LV_ALIGN_CENTER,
        0,
        arc_center_y + 22
    );

    // Force a refresh following layout changes
    widget.render_cache_initialized = false;
}

void circular_widget_set_value(
    CircularWidget &widget,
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
        // Stop any active interpolation.

        lv_anim_del(
            widget.arc,
            circular_arc_anim_cb
        );

        // Reset the graphical indicator immediately.

        lv_arc_set_value(widget.arc, 0);

        widget.arc_target_initialized = false;

        widget_set_text_if_changed(
            widget.value_label,
            "N/A"
        );

        return;
    }


    // =============================================
    // Normalize telemetry
    // =============================================

    float normalized =
        (value - widget.min_value) / range;

    if (normalized < 0.0f)
        normalized = 0.0f;

    if (normalized > 1.0f)
        normalized = 1.0f;


    // =============================================
    // Update arc
    // =============================================

    const int16_t arc_value =
        static_cast<int16_t>(
            normalized * 1000.0f
        );

    // Update interpolated graphical indicator
    circular_widget_set_arc_target(
        widget,
        arc_value
    );


    // =============================================
    // Update numerical label
    // =============================================

    char buffer[64];

    format_widget_value(
        buffer,
        sizeof(buffer),
        value,
        widget.decimal_places
    );

    widget_set_text_if_changed(
        widget.value_label,
        buffer
    );
}

void circular_widget_suspend_animation(
    CircularWidget &widget
)
{
    if (widget.arc_target_initialized)
    {
        lv_anim_del(
            widget.arc,
            circular_arc_anim_cb
        );
    }

    widget.arc_target_initialized = false;

    widget.render_cache_initialized = false;
}