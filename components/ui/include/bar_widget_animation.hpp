#pragma once

#include "lvgl.h"
#include <cstdint>


// =============================================
// Animation configuration
// =============================================

inline constexpr bool ENABLE_BAR_INTERPOLATION = true;

inline constexpr uint32_t BAR_ANIMATION_MS = 80;


// =============================================
// Per-widget animation state
// =============================================

struct BarAnimationState
{
    bool target_initialized = false;

    int32_t last_target = 0;
};


// =============================================
// LVGL animation callback
// =============================================

inline void bar_widget_anim_cb(
    void *object,
    int32_t value
)
{
    lv_obj_t *bar =
        static_cast<lv_obj_t *>(object);

    lv_bar_set_value(
        bar,
        value,
        LV_ANIM_OFF
    );
}


// =============================================
// Cancel active interpolation
// =============================================

inline void bar_animation_cancel(
    lv_obj_t *bar,
    BarAnimationState &state
)
{
    if (state.target_initialized)
    {
        lv_anim_del(
            bar,
            bar_widget_anim_cb
        );
    }

    state.target_initialized = false;
}


// =============================================
// Update animation target
// =============================================

inline void bar_animation_set_target(
    lv_obj_t *bar,
    BarAnimationState &state,
    int32_t target
)
{
    // Ignore unchanged targets.

    if (state.target_initialized &&
        target == state.last_target)
    {
        return;
    }


    // First valid measurement: update immediately.

    if (!state.target_initialized ||
        !ENABLE_BAR_INTERPOLATION)
    {
        lv_anim_del(
            bar,
            bar_widget_anim_cb
        );

        lv_bar_set_value(
            bar,
            target,
            LV_ANIM_OFF
        );

        state.last_target = target;
        state.target_initialized = true;

        return;
    }


    // Read the current interpolated position.

    const int32_t current =
        lv_bar_get_value(bar);


    // Cancel previous animation.

    lv_anim_del(
        bar,
        bar_widget_anim_cb
    );

    state.last_target = target;


    // Skip unnecessary animations.

    if (current == target)
    {
        return;
    }


    // Configure interpolation.

    lv_anim_t animation;

    lv_anim_init(&animation);

    lv_anim_set_var(
        &animation,
        bar
    );

    lv_anim_set_exec_cb(
        &animation,
        bar_widget_anim_cb
    );

    lv_anim_set_values(
        &animation,
        current,
        target
    );

    lv_anim_set_time(
        &animation,
        BAR_ANIMATION_MS
    );

    lv_anim_set_path_cb(
        &animation,
        lv_anim_path_linear
    );


    // Start animation with immediate-update fallback.

    if (lv_anim_start(&animation) == nullptr)
    {
        lv_bar_set_value(
            bar,
            target,
            LV_ANIM_OFF
        );
    }
}