#include "widget_manager.hpp"

#include "numeric_widget.hpp"
#include "circular_widget.hpp"
#include "horizontal_bar_widget.hpp"
#include "vertical_bar_widget.hpp"
#include "line_graph_widget.hpp"
#include "status_widget.hpp"

#include <variant>
#include <vector>
#include <type_traits>
#include <utility>
#include <cmath>

// Supported renderer types
using WidgetRenderer = std::variant<
    NumericWidget,
    CircularWidget,
    HorizontalBarWidget,
    VerticalBarWidget,
    LineGraphWidget,
    StatusWidget
>;

// Individual managed widget
struct ManagedWidget
{
    WidgetId id;
    SignalId signal_id;
    GaugeType gauge_type;
    WidgetRenderer renderer;
};

// Active widget collection
static std::vector<ManagedWidget> active_widgets;

// Unique instance ID counter
static WidgetId next_widget_id = 1;

// Enable visibility-aware widget updates
static constexpr bool OPTIMIZE_OFFSCREEN_WIDGETS = true;

// =============================================
// Internal helper functions
// =============================================

// Find a widget by its unique instance ID
static ManagedWidget *find_widget(WidgetId id)
{
    for (auto &widget : active_widgets)
    {
        if (widget.id == id)
        {
            return &widget;
        }
    }

    return nullptr;
}


// Get the LVGL container from any renderer
static lv_obj_t *get_container(ManagedWidget &widget)
{
    return std::visit(
        [](auto &renderer) -> lv_obj_t *
        {
            return renderer.container;
        },
        widget.renderer
    );
}


// Validate supported widget dimensions
static bool valid_size(
    GaugeType type,
    lv_coord_t width,
    lv_coord_t height
)
{
    switch (type)
    {
        case GaugeType::NUMERIC:
            return width >= 120 && height >= 90;

        case GaugeType::CIRCULAR:
            return width >= 180 && height >= 170;

        case GaugeType::HORIZONTAL_BAR:
            return width >= 140 && height >= 110;

        case GaugeType::VERTICAL_BAR:
            return width >= 140 && height >= 150;

        case GaugeType::LINE_GRAPH:
            return width >= 180 && height >= 150;

        case GaugeType::STATUS:
            return width >= 120 && height >= 120;

        default:
            return false;
    }
}


// =============================================
// Widget creation
// =============================================

WidgetId widget_manager_create(
    lv_obj_t *parent,
    const Widget &config,
    lv_coord_t x,
    lv_coord_t y,
    lv_coord_t width,
    lv_coord_t height
)
{
    if (parent == nullptr ||
        !valid_size(config.gauge_type, width, height))
    {
        return INVALID_WIDGET_ID;
    }

    WidgetRenderer renderer{};

    // Select the appropriate renderer
    switch (config.gauge_type)
    {
        case GaugeType::NUMERIC:

            renderer = numeric_widget_create(
                parent, config, width, height
            );

            break;

        case GaugeType::CIRCULAR:

            renderer = circular_widget_create(
                parent, config, width, height
            );

            break;

        case GaugeType::HORIZONTAL_BAR:

            renderer = horizontal_bar_widget_create(
                parent, config, width, height
            );

            break;

        case GaugeType::VERTICAL_BAR:

            renderer = vertical_bar_widget_create(
                parent, config, width, height
            );

            break;

        case GaugeType::LINE_GRAPH:

            renderer = line_graph_widget_create(
                parent, config, width, height
            );

            break;

        case GaugeType::STATUS:

            renderer = status_widget_create(
                parent, config, width, height
            );

            break;

        default:
            return INVALID_WIDGET_ID;
    }

    // Assign a unique ID
    WidgetId id = next_widget_id++;

    ManagedWidget widget
    {
        id,
        config.signal_id,
        config.gauge_type,
        std::move(renderer)
    };

    // Position the widget
    lv_obj_align(
        get_container(widget),
        LV_ALIGN_TOP_LEFT,
        x,
        y
    );

    // Store the widget
    active_widgets.push_back(std::move(widget));

    return id;
}


// =============================================
// Telemetry updates
// =============================================

std::size_t widget_manager_update(
    SignalId signal_id,
    float value
)
{
    std::size_t updated = 0;

    for (auto &widget : active_widgets)
    {
        // =========================================
        // Ignore unrelated widgets
        // =========================================

        if (widget.signal_id != signal_id)
        {
            continue;
        }


        // =========================================
        // Visibility-aware updates
        // =========================================

        if (OPTIMIZE_OFFSCREEN_WIDGETS)
        {
            const bool preserve_history =
                widget.gauge_type ==
                    GaugeType::LINE_GRAPH;

            const bool invalid_sample =
                !std::isfinite(value) ||
                (widget.gauge_type == GaugeType::STATUS &&
                 value < 0.0f);

            // Always preserve graph history and
            // propagate invalid telemetry.

            if (!preserve_history && !invalid_sample)
            {
                lv_obj_t *container =
                    get_container(widget);

                if (container == nullptr)
                {
                    continue;
                }

                if (!lv_obj_is_visible(container))
                {
                    switch (widget.gauge_type)
                    {
                        case GaugeType::CIRCULAR:

                            circular_widget_suspend_animation(
                                std::get<CircularWidget>(
                                    widget.renderer
                                )
                            );

                            break;


                        case GaugeType::HORIZONTAL_BAR:

                            horizontal_bar_widget_suspend_animation(
                                std::get<HorizontalBarWidget>(
                                    widget.renderer
                                )
                            );

                            break;


                        case GaugeType::VERTICAL_BAR:

                            vertical_bar_widget_suspend_animation(
                                std::get<VerticalBarWidget>(
                                    widget.renderer
                                )
                            );

                            break;


                        default:
                            break;
                    }

                    continue;
                }
            }
        }


        // =========================================
        // Dispatch to appropriate renderer
        // =========================================

        std::visit(
            [value](auto &renderer)
            {
                using T = std::decay_t<
                    decltype(renderer)
                >;

                if constexpr (
                    std::is_same_v<T, NumericWidget>
                )
                {
                    numeric_widget_set_value(
                        renderer, value
                    );
                }
                else if constexpr (
                    std::is_same_v<T, CircularWidget>
                )
                {
                    circular_widget_set_value(
                        renderer, value
                    );
                }
                else if constexpr (
                    std::is_same_v<T, HorizontalBarWidget>
                )
                {
                    horizontal_bar_widget_set_value(
                        renderer, value
                    );
                }
                else if constexpr (
                    std::is_same_v<T, VerticalBarWidget>
                )
                {
                    vertical_bar_widget_set_value(
                        renderer, value
                    );
                }
                else if constexpr (
                    std::is_same_v<T, LineGraphWidget>
                )
                {
                    line_graph_widget_set_value(
                        renderer, value
                    );
                }
                else if constexpr (
                    std::is_same_v<T, StatusWidget>
                )
                {
                    status_widget_set_value(
                        renderer, value
                    );
                }
            },
            widget.renderer
        );

        updated++;  
    }

    return updated;
}


// =============================================
// Widget resizing
// =============================================

bool widget_manager_resize(
    WidgetId id,
    lv_coord_t width,
    lv_coord_t height
)
{
    ManagedWidget *widget = find_widget(id);

    if (widget == nullptr)
    {
        return false;
    }

    if (!valid_size(widget->gauge_type, width, height))
    {
        return false;
    }

    std::visit(
        [width, height](auto &renderer)
        {
            using T = std::decay_t<
                decltype(renderer)
            >;

            if constexpr (
                std::is_same_v<T, NumericWidget>
            )
            {
                numeric_widget_resize(
                    renderer, width, height
                );
            }
            else if constexpr (
                std::is_same_v<T, CircularWidget>
            )
            {
                circular_widget_resize(
                    renderer, width, height
                );
            }
            else if constexpr (
                std::is_same_v<T, HorizontalBarWidget>
            )
            {
                horizontal_bar_widget_resize(
                    renderer, width, height
                );
            }
            else if constexpr (
                std::is_same_v<T, VerticalBarWidget>
            )
            {
                vertical_bar_widget_resize(
                    renderer, width, height
                );
            }
            else if constexpr (
                std::is_same_v<T, LineGraphWidget>
            )
            {
                line_graph_widget_resize(
                    renderer, width, height
                );
            }
            else if constexpr (
                std::is_same_v<T, StatusWidget>
            )
            {
                status_widget_resize(
                    renderer, width, height
                );
            }
        },
        widget->renderer
    );

    return true;
}


// =============================================
// Widget positioning
// =============================================

bool widget_manager_move(
    WidgetId id,
    lv_coord_t x,
    lv_coord_t y
)
{
    ManagedWidget *widget = find_widget(id);

    if (widget == nullptr)
    {
        return false;
    }

    lv_obj_align(
        get_container(*widget),
        LV_ALIGN_TOP_LEFT,
        x,
        y
    );

    return true;
}


// =============================================
// Widget removal
// =============================================

bool widget_manager_remove(WidgetId id)
{
    for (auto it = active_widgets.begin();
         it != active_widgets.end();
         ++it)
    {
        if (it->id == id)
        {
            // Delete the LVGL object and its children
            lv_obj_del(get_container(*it));

            // Remove the renderer from our collection
            active_widgets.erase(it);

            return true;
        }
    }

    return false;
}


// =============================================
// Remove all widgets
// =============================================

void widget_manager_clear()
{
    for (auto &widget : active_widgets)
    {
        lv_obj_del(get_container(widget));
    }

    active_widgets.clear();
}


// =============================================
// Active widget count
// =============================================

std::size_t widget_manager_count()
{
    return active_widgets.size();
}

lv_obj_t *widget_manager_get_container(
    WidgetId id
)
{
    ManagedWidget *widget = find_widget(id);

    if (widget == nullptr)
    {
        return nullptr;
    }

    return get_container(*widget);
}

bool widget_manager_valid_size(
    GaugeType type,
    lv_coord_t width,
    lv_coord_t height
)
{
    return valid_size(type, width, height);
}