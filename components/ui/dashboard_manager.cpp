#include "dashboard_manager.hpp"
#include "widget_manager.hpp"
#include "telemetry_manager.hpp"

#include <vector>
#include <algorithm>
#include <limits>

#include <cstdio>

#include <cmath>

// =============================================
// Active widget mapping
// =============================================

struct ActiveDashboardWidget
{
    WidgetId id;

    lv_obj_t *selection_overlay;
    lv_obj_t *resize_handle;
};
static std::vector<ActiveDashboardWidget>
    active_entries;


// =============================================
// Active dashboard state
// =============================================

static lv_obj_t *active_page = nullptr;

static std::vector<SignalId> active_signals;

static bool edit_mode = false;

static std::size_t selected_index =
    DASHBOARD_NO_SELECTION;

static DashboardSelectionCallback
    selection_callback = nullptr;


// =============================================
// Dashboard editor configuration
// =============================================

static constexpr int GRID_SIZE = 10;

static constexpr int DASHBOARD_WIDTH = 320;

static constexpr int MAX_DASHBOARD_HEIGHT = 1200;


// Mutable dashboard definition
static Dashboard *active_definition = nullptr;


// Currently selected editing tool
static DashboardEditTool edit_tool =
    DashboardEditTool::SELECT;


// Widget geometry
struct WidgetGeometry
{
    int x;
    int y;
    int width;
    int height;
};


// Active drag operation
struct DragState
{
    bool active = false;

    std::size_t index = DASHBOARD_NO_SELECTION;

    DashboardEditTool tool =
        DashboardEditTool::SELECT;

    lv_point_t start_point{};

    WidgetGeometry original{};

    WidgetGeometry proposed{};

    lv_obj_t *preview = nullptr;

    lv_obj_t *target = nullptr;

    bool valid = false;
};

static DragState drag;

// =============================================
// Telemetry helpers
// =============================================

static void register_signal(SignalId signal_id)
{
    auto it = std::find(
        active_signals.begin(),
        active_signals.end(),
        signal_id
    );

    if (it == active_signals.end())
    {
        active_signals.push_back(signal_id);
    }
}


// =============================================
// Signal validity timeout in milliseconds
// =============================================

static uint64_t get_signal_timeout(
    SignalId signal_id
)
{
    switch (signal_id)
    {
        // =====================================
        // Fast-changing signals
        // =====================================

        case SignalId::ENGINE_RPM:
        case SignalId::VEHICLE_SPEED:
        case SignalId::ENGINE_LOAD:
        case SignalId::THROTTLE:
        case SignalId::ACCEL_PEDAL_D:
        case SignalId::RELATIVE_THROTTLE:
        case SignalId::MASS_AIR_FLOW:
        case SignalId::MANIFOLD_PRESSURE:
        case SignalId::TIMING_ADVANCE:
        case SignalId::ABS_ENGINE_LOAD:
        case SignalId::STFT_B1:
        case SignalId::STFT_B2:
        case SignalId::FUEL_PRESSURE:
        case SignalId::FUEL_RAIL_PRESSURE:
        case SignalId::ENGINE_FUEL_RATE:
        case SignalId::COMMANDED_EQ_RATIO:
        case SignalId::O2_SENSOR_1_VOLTAGE:
        case SignalId::O2_SENSOR_2_VOLTAGE:
        case SignalId::CVT_RATIO:

            return 1500;


        // =====================================
        // Slow-changing signals
        // =====================================

        case SignalId::COOLANT_TEMP:
        case SignalId::OIL_TEMP:
        case SignalId::INTAKE_TEMP:
        case SignalId::AMBIENT_TEMP:
        case SignalId::CATALYST_TEMP_B1S1:
        case SignalId::CATALYST_TEMP_B2S1:
        case SignalId::CVT_TEMP:
        case SignalId::BATTERY_VOLTAGE:
        case SignalId::FUEL_LEVEL:
        case SignalId::BAROMETRIC_PRESSURE:
        case SignalId::LTFT_B1:
        case SignalId::LTFT_B2:
        case SignalId::ETHANOL_PERCENT:
        case SignalId::MIL_STATUS:

            return 5000;


        // =====================================
        // Diagnostic counters and statistics
        // =====================================

        case SignalId::DTC_COUNT:
        case SignalId::ENGINE_RUN_TIME:
        case SignalId::DISTANCE_SINCE_CLEAR:
        case SignalId::DISTANCE_MIL_ON:
        case SignalId::TIME_SINCE_CLEAR:
        case SignalId::TIME_MIL_ON:
        case SignalId::WARMUP_CYCLES:

            return 15000;


        // =====================================
        // Default timeout
        // =====================================

        default:

            return 1000;
    }
}


static int snap_delta(int value)
{
    if (value >= 0)
    {
        return (
            (value + GRID_SIZE / 2) / GRID_SIZE
        ) * GRID_SIZE;
    }

    return (
        (value - GRID_SIZE / 2) / GRID_SIZE
    ) * GRID_SIZE;
}

static bool rectangles_overlap(
    const WidgetGeometry &a,
    const WidgetGeometry &b
)
{
    return
        a.x < b.x + b.width &&
        a.x + a.width > b.x &&
        a.y < b.y + b.height &&
        a.y + a.height > b.y;
}

static bool validate_geometry(
    std::size_t index,
    const WidgetGeometry &geometry
)
{
    if (active_definition == nullptr ||
        index >= active_definition->widgets.size())
    {
        return false;
    }

    // Check dashboard boundaries
    if (geometry.x < 0 ||
        geometry.y < 0 ||
        geometry.width <= 0 ||
        geometry.height <= 0 ||
        geometry.x + geometry.width >
            DASHBOARD_WIDTH ||
        geometry.y + geometry.height >
            MAX_DASHBOARD_HEIGHT)
    {
        return false;
    }

    const DashboardWidget &selected =
        active_definition->widgets[index];

    // Check renderer minimum dimensions
    if (!widget_manager_valid_size(
        selected.config.gauge_type,
        geometry.width,
        geometry.height))
    {
        return false;
    }

    // Check collisions against other widgets
    for (std::size_t i = 0;
         i < active_definition->widgets.size();
         i++)
    {
        // Don't test against ourselves
        if (i == index)
        {
            continue;
        }

        const DashboardWidget &other =
            active_definition->widgets[i];

        WidgetGeometry other_geometry
        {
            other.x,
            other.y,
            other.width,
            other.height
        };

        if (rectangles_overlap(
            geometry,
            other_geometry))
        {
            return false;
        }
    }

    return true;
}

static void update_drag_preview()
{
    if (!drag.active ||
        drag.preview == nullptr)
    {
        return;
    }

    drag.valid = validate_geometry(
        drag.index,
        drag.proposed
    );

    lv_obj_set_size(
        drag.preview,
        drag.proposed.width,
        drag.proposed.height
    );

    lv_obj_align(
        drag.preview,
        LV_ALIGN_TOP_LEFT,
        drag.proposed.x,
        drag.proposed.y
    );

    uint32_t color = drag.valid
        ? 0x38BDF8
        : 0xEF4444;

    lv_obj_set_style_border_color(
        drag.preview,
        lv_color_hex(color),
        0
    );

    lv_obj_set_style_bg_color(
        drag.preview,
        lv_color_hex(color),
        0
    );
}

static void begin_drag(
    std::size_t index,
    DashboardEditTool tool,
    lv_obj_t *target
)
{
    if (drag.active ||
        active_definition == nullptr ||
        index >= active_definition->widgets.size())
    {
        return;
    }

    lv_indev_t *indev = lv_indev_get_act();

    if (indev == nullptr)
    {
        return;
    }

    const DashboardWidget &widget =
        active_definition->widgets[index];

    drag.active = true;

    drag.index = index;
    drag.tool = tool;
    drag.target = target;

    // Record initial touchscreen position
    lv_indev_get_point(
        indev,
        &drag.start_point
    );

    // Record original widget geometry
    drag.original =
    {
        widget.x,
        widget.y,
        widget.width,
        widget.height
    };

    drag.proposed = drag.original;

    // Prevent scrolling during the drag
    lv_obj_clear_flag(
        active_page,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_clear_flag(
        target,
        LV_OBJ_FLAG_SCROLL_CHAIN_VER
    );

    lv_obj_add_flag(
        target,
        LV_OBJ_FLAG_PRESS_LOCK
    );

    // Create temporary geometry preview
    drag.preview = lv_obj_create(active_page);

    lv_obj_remove_style_all(drag.preview);

    lv_obj_set_style_bg_opa(
        drag.preview,
        LV_OPA_20,
        0
    );

    lv_obj_set_style_border_width(
        drag.preview,
        2,
        0
    );

    lv_obj_set_style_border_opa(
        drag.preview,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_radius(
        drag.preview,
        8,
        0
    );

    lv_obj_clear_flag(
        drag.preview,
        LV_OBJ_FLAG_CLICKABLE
    );

    lv_obj_clear_flag(
        drag.preview,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_move_foreground(drag.preview);

    update_drag_preview();
}

static void process_drag()
{
    if (!drag.active)
    {
        return;
    }

    lv_indev_t *indev = lv_indev_get_act();

    if (indev == nullptr)
    {
        return;
    }

    lv_point_t point;

    lv_indev_get_point(indev, &point);

    int dx = snap_delta(
        point.x - drag.start_point.x
    );

    int dy = snap_delta(
        point.y - drag.start_point.y
    );

    drag.proposed = drag.original;

    // =========================================
    // Move operation
    // =========================================

    if (drag.tool == DashboardEditTool::MOVE)
    {
        drag.proposed.x =
            drag.original.x + dx;

        drag.proposed.y =
            drag.original.y + dy;

        // Constrain movement to dashboard bounds
        drag.proposed.x = std::clamp(
            drag.proposed.x,
            0,
            DASHBOARD_WIDTH -
                drag.original.width
        );

        drag.proposed.y = std::clamp(
            drag.proposed.y,
            0,
            MAX_DASHBOARD_HEIGHT -
                drag.original.height
        );
    }

    // =========================================
    // Resize operation
    // =========================================

    else if (
        drag.tool == DashboardEditTool::RESIZE
    )
    {
        drag.proposed.width =
            drag.original.width + dx;

        drag.proposed.height =
            drag.original.height + dy;

        // Keep dimensions positive and in bounds
        drag.proposed.width = std::clamp(
            drag.proposed.width,
            1,
            DASHBOARD_WIDTH -
                drag.original.x
        );

        drag.proposed.height = std::clamp(
            drag.proposed.height,
            1,
            MAX_DASHBOARD_HEIGHT -
                drag.original.y
        );
    }

    update_drag_preview();
}

static void finish_drag(bool commit)
{
    if (!drag.active)
    {
        return;
    }

    bool changed =
        drag.original.x != drag.proposed.x ||
        drag.original.y != drag.proposed.y ||
        drag.original.width != drag.proposed.width ||
        drag.original.height != drag.proposed.height;

    // Commit valid geometry
    if (commit &&
        changed &&
        drag.valid &&
        active_definition != nullptr &&
        drag.index < active_entries.size() &&
        drag.index < active_definition->widgets.size())
    {
        WidgetId id =
            active_entries[drag.index].id;

        DashboardWidget &widget =
            active_definition->widgets[drag.index];

        bool success = false;

        // Update graphical object
        if (drag.tool == DashboardEditTool::MOVE)
        {
            success = widget_manager_move(
                id,
                drag.proposed.x,
                drag.proposed.y
            );
        }
        else if (
            drag.tool == DashboardEditTool::RESIZE
        )
        {
            success = widget_manager_resize(
                id,
                drag.proposed.width,
                drag.proposed.height
            );
        }

        // Update saved configuration only on success
        if (success)
        {
            widget.x = drag.proposed.x;
            widget.y = drag.proposed.y;

            widget.width = drag.proposed.width;
            widget.height = drag.proposed.height;

            printf(
                "Widget updated: %s\n",
                widget.config.name.c_str()
            );

            printf(
                "Position: %u, %u\n",
                static_cast<unsigned>(widget.x),
                static_cast<unsigned>(widget.y)
            );

            printf(
                "Dimensions: %u x %u\n",
                static_cast<unsigned>(widget.width),
                static_cast<unsigned>(widget.height)
            );
        }
        else
        {
            printf("Widget update failed\n");
        }
    }
    else if (commit && changed && !drag.valid)
    {
        printf(
            "Widget geometry rejected\n"
        );
    }

    // Restore scroll propagation
    if (drag.target != nullptr)
    {
        lv_obj_add_flag(
            drag.target,
            LV_OBJ_FLAG_SCROLL_CHAIN_VER
        );
    }

    // Remove preview
    if (drag.preview != nullptr)
    {
        lv_obj_del(drag.preview);
    }

    // Restore dashboard scrolling
    if (active_page != nullptr)
    {
        lv_obj_add_flag(
            active_page,
            LV_OBJ_FLAG_SCROLLABLE
        );
    }

    // Reset drag state
    drag = DragState{};
}

static void widget_drag_cb(lv_event_t *event)
{
    if (!edit_mode)
    {
        return;
    }

    lv_event_code_t code =
        lv_event_get_code(event);

    lv_obj_t *target =
        lv_event_get_target(event);

    // =========================================
    // Start drag operation
    // =========================================

    if (code == LV_EVENT_PRESSED)
    {
        if (selected_index >= active_entries.size())
        {
            return;
        }

        const ActiveDashboardWidget &entry =
            active_entries[selected_index];

        // Move using the main selection overlay
        if (edit_tool == DashboardEditTool::MOVE &&
            target == entry.selection_overlay)
        {
            begin_drag(
                selected_index,
                DashboardEditTool::MOVE,
                target
            );
        }

        // Resize using the bottom-right handle
        else if (
            edit_tool == DashboardEditTool::RESIZE &&
            target == entry.resize_handle)
        {
            begin_drag(
                selected_index,
                DashboardEditTool::RESIZE,
                target
            );
        }
    }

    // =========================================
    // Continue drag operation
    // =========================================

    else if (code == LV_EVENT_PRESSING)
    {
        if (drag.active && target == drag.target)
        {
            process_drag();
        }
    }

    // =========================================
    // Commit operation
    // =========================================

    else if (code == LV_EVENT_RELEASED)
    {
        if (drag.active && target == drag.target)
        {
            finish_drag(true);
        }
    }

    // =========================================
    // Cancel interrupted operation
    // =========================================

    else if (code == LV_EVENT_PRESS_LOST)
    {
        if (drag.active && target == drag.target)
        {
            finish_drag(false);
        }
    }
}

static void register_drag_events(lv_obj_t *obj)
{
    lv_obj_add_event_cb(
        obj,
        widget_drag_cb,
        LV_EVENT_PRESSED,
        nullptr
    );

    lv_obj_add_event_cb(
        obj,
        widget_drag_cb,
        LV_EVENT_PRESSING,
        nullptr
    );

    lv_obj_add_event_cb(
        obj,
        widget_drag_cb,
        LV_EVENT_RELEASED,
        nullptr
    );

    lv_obj_add_event_cb(
        obj,
        widget_drag_cb,
        LV_EVENT_PRESS_LOST,
        nullptr
    );
}

// =============================================
// Selection highlighting
// =============================================

static void update_selection_highlights()
{
    for (std::size_t i = 0;
         i < active_entries.size();
         i++)
    {
        ActiveDashboardWidget &entry =
            active_entries[i];

        bool selected =
            edit_mode && i == selected_index;

        // Selection border
        lv_obj_set_style_border_opa(
            entry.selection_overlay,
            selected ? LV_OPA_COVER
                     : LV_OPA_TRANSP,
            0
        );

        // Show resize handle only on selected widget
        bool show_handle =
            selected &&
            edit_tool == DashboardEditTool::RESIZE;

        if (show_handle)
        {
            lv_obj_clear_flag(
                entry.resize_handle,
                LV_OBJ_FLAG_HIDDEN
            );
        }
        else
        {
            lv_obj_add_flag(
                entry.resize_handle,
                LV_OBJ_FLAG_HIDDEN
            );
        }
    }
}

void dashboard_manager_set_edit_tool(
    DashboardEditTool tool
)
{
    if (!edit_mode)
    {
        return;
    }

    finish_drag(false);

    edit_tool = tool;

    update_selection_highlights();
}


DashboardEditTool dashboard_manager_get_edit_tool()
{
    return edit_tool;
}


// =============================================
// Widget selection callback
// =============================================

static void widget_selection_cb(lv_event_t *event)
{
    if (!edit_mode)
    {
        return;
    }

    lv_obj_t *target =
        lv_event_get_target(event);

    // Find the widget associated with this overlay
    for (std::size_t i = 0;
         i < active_entries.size();
         i++)
    {
        if (active_entries[i].selection_overlay
            == target)
        {
            // Ignore repeated selection
            if (selected_index == i)
            {
                return;
            }

            selected_index = i;

            update_selection_highlights();

            if (selection_callback != nullptr)
            {
                selection_callback(selected_index);
            }

            return;
        }
    }
}


// =============================================
// Create transparent selection overlay
// =============================================

static lv_obj_t *create_selection_overlay(
    lv_obj_t *container
)
{
    lv_obj_t *overlay =
        lv_obj_create(container);

    // Remove default LVGL theme styling
    lv_obj_remove_style_all(overlay);

    // Cover the entire widget
    lv_obj_set_size(
        overlay,
        lv_pct(100),
        lv_pct(100)
    );

    lv_obj_center(overlay);

    // Transparent background
    lv_obj_set_style_bg_opa(
        overlay,
        LV_OPA_TRANSP,
        0
    );

    // Selection border
    lv_obj_set_style_border_color(
        overlay,
        lv_color_hex(0x38BDF8),
        0
    );

    lv_obj_set_style_border_width(
        overlay,
        3,
        0
    );

    lv_obj_set_style_border_side(
        overlay,
        LV_BORDER_SIDE_FULL,
        0
    );

    // Border initially invisible
    lv_obj_set_style_border_opa(
        overlay,
        LV_OPA_TRANSP,
        0
    );

    lv_obj_set_style_radius(
        overlay,
        8,
        0
    );

    lv_obj_set_style_pad_all(
        overlay,
        0,
        0
    );

    // Overlay receives touch input
    lv_obj_add_flag(
        overlay,
        LV_OBJ_FLAG_CLICKABLE
    );

    lv_obj_clear_flag(
        overlay,
        LV_OBJ_FLAG_SCROLLABLE
    );

    // Allow vertical scrolling of the dashboard
    lv_obj_add_flag(
        overlay,
        LV_OBJ_FLAG_SCROLL_CHAIN_VER
    );

    lv_obj_add_flag(
        container,
        LV_OBJ_FLAG_SCROLL_CHAIN_VER
    );

    // Hidden during normal viewing
    lv_obj_add_flag(
        overlay,
        LV_OBJ_FLAG_HIDDEN
    );

    // Register selection event
    lv_obj_add_event_cb(
        overlay,
        widget_selection_cb,
        LV_EVENT_CLICKED,
        nullptr
    );

    register_drag_events(overlay);

    return overlay;
}


static lv_obj_t *create_resize_handle(
    lv_obj_t *overlay
)
{
    lv_obj_t *handle = lv_obj_create(overlay);

    lv_obj_remove_style_all(handle);

    lv_obj_set_size(
        handle,
        26,
        26
    );

    lv_obj_align(
        handle,
        LV_ALIGN_BOTTOM_RIGHT,
        -2,
        -2
    );

    lv_obj_set_style_bg_color(
        handle,
        lv_color_hex(0x38BDF8),
        0
    );

    lv_obj_set_style_bg_opa(
        handle,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_radius(
        handle,
        4,
        0
    );

    lv_obj_add_flag(
        handle,
        LV_OBJ_FLAG_CLICKABLE
    );

    lv_obj_add_flag(
        handle,
        LV_OBJ_FLAG_PRESS_LOCK
    );

    lv_obj_clear_flag(
        handle,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_add_flag(
        handle,
        LV_OBJ_FLAG_SCROLL_CHAIN_VER
    );

    // Resize handle symbol
    lv_obj_t *label = lv_label_create(handle);

    lv_label_set_text(label, "+");

    lv_obj_set_style_text_color(
        label,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_clear_flag(
        label,
        LV_OBJ_FLAG_CLICKABLE
    );

    lv_obj_center(label);

    // Hidden until resize tool is selected
    lv_obj_add_flag(
        handle,
        LV_OBJ_FLAG_HIDDEN
    );

    register_drag_events(handle);

    return handle;
}

// =============================================
// Edit mode controls
// =============================================

void dashboard_manager_set_edit_mode(
    bool enabled,
    DashboardSelectionCallback callback
)
{
    if (active_page == nullptr)
    {
        return;
    }

    finish_drag(false);

    edit_tool = DashboardEditTool::SELECT;

    edit_mode = enabled;

    selected_index = DASHBOARD_NO_SELECTION;

    selection_callback =
        enabled ? callback : nullptr;

    for (auto &entry : active_entries)
    {
        if (enabled)
        {
            lv_obj_clear_flag(
                entry.selection_overlay,
                LV_OBJ_FLAG_HIDDEN
            );
        }
        else
        {
            lv_obj_add_flag(
                entry.selection_overlay,
                LV_OBJ_FLAG_HIDDEN
            );
        }
    }

    update_selection_highlights();

    if (selection_callback != nullptr)
    {
        selection_callback(selected_index);
    }
}


bool dashboard_manager_is_editing()
{
    return edit_mode;
}


std::size_t dashboard_manager_selected_index()
{
    return selected_index;
}


// =============================================
// Clear the active dashboard
// =============================================

void dashboard_manager_clear()
{

    finish_drag(false);

    active_definition = nullptr;

    edit_tool = DashboardEditTool::SELECT;
    // Reset editing state
    edit_mode = false;

    selected_index = DASHBOARD_NO_SELECTION;

    selection_callback = nullptr;

    if (active_page != nullptr)
    {
        // Deletes widget containers, including
        // their child selection overlays
        widget_manager_clear();

        // Delete the dashboard page
        lv_obj_del(active_page);

        active_page = nullptr;
    }

    active_entries.clear();

    active_signals.clear();
}


// =============================================
// Display a dashboard
// =============================================

bool dashboard_manager_show(
    lv_obj_t *parent,
    Dashboard &dashboard
)
{
    if (parent == nullptr)
    {
        return false;
    }

    // Unload previous dashboard
    dashboard_manager_clear();
    active_definition = &dashboard;

    // Create new dashboard container
    active_page = lv_obj_create(parent);

    lv_obj_set_size(
        active_page,
        lv_pct(100),
        lv_pct(100)
    );

    lv_obj_center(active_page);

    lv_obj_set_style_bg_color(
        active_page,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_set_style_bg_opa(
        active_page,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_border_width(
        active_page, 0, 0
    );

    lv_obj_set_style_radius(
        active_page, 0, 0
    );

    lv_obj_set_style_pad_all(
        active_page, 0, 0
    );

    // Enable vertical scrolling
    lv_obj_add_flag(
        active_page,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_set_scroll_dir(
        active_page,
        LV_DIR_VER
    );

    lv_obj_set_scrollbar_mode(
        active_page,
        LV_SCROLLBAR_MODE_AUTO
    );

    active_entries.reserve(
        dashboard.widgets.size()
    );

    // Create dashboard widgets
    for (const auto &widget : dashboard.widgets)
    {
        WidgetId id = widget_manager_create(
            active_page,
            widget.config,
            widget.x,
            widget.y,
            widget.width,
            widget.height
        );

        if (id == INVALID_WIDGET_ID)
        {
            dashboard_manager_clear();

            return false;
        }

        // Retrieve the graphical container
        lv_obj_t *container =
            widget_manager_get_container(id);

        if (container == nullptr)
        {
            dashboard_manager_clear();

            return false;
        }

        // Create selection overlay
        lv_obj_t *overlay =
            create_selection_overlay(container);

        // Create resize handle
        lv_obj_t *handle =
            create_resize_handle(overlay);

        // Store runtime mapping
        active_entries.push_back(
            {id, overlay, handle}
        );

        // Register telemetry subscription
        register_signal(
            widget.config.signal_id
        );
    }

    // Populate current telemetry
    dashboard_manager_refresh();

    return true;
}


// =============================================
// Refresh the active dashboard
// =============================================

void dashboard_manager_refresh()
{
    if (active_page == nullptr)
    {
        return;
    }

    for (SignalId signal_id : active_signals)
    {
        TelemetryValue sample =
            telemetry_manager_get(
                signal_id,
                get_signal_timeout(signal_id)
            );

        float value = sample.valid
            ? sample.value
            : std::numeric_limits<float>::quiet_NaN();

        widget_manager_update(
            signal_id,
            value
        );
    }
}

// =============================================
// Default widget dimensions
// =============================================

static bool get_default_widget_size(
    GaugeType type,
    int &width,
    int &height
)
{
    switch (type)
    {
        case GaugeType::NUMERIC:
            width = 146;
            height = 120;
            break;

        case GaugeType::CIRCULAR:
            width = 300;
            height = 190;
            break;

        case GaugeType::HORIZONTAL_BAR:
            width = 146;
            height = 120;
            break;

        case GaugeType::VERTICAL_BAR:
            width = 146;
            height = 180;
            break;

        case GaugeType::LINE_GRAPH:
            width = 300;
            height = 170;
            break;

        case GaugeType::STATUS:
            width = 146;
            height = 180;
            break;

        default:
            return false;
    }

    return widget_manager_valid_size(
        type, width, height
    );
}
// =============================================
// Find an available widget position
// =============================================

static bool find_available_position(
    int width,
    int height,
    int &out_x,
    int &out_y
)
{
    if (active_definition == nullptr)
    {
        return false;
    }

    for (int y = 10;
         y + height <= MAX_DASHBOARD_HEIGHT;
         y += GRID_SIZE)
    {
        for (int x = 10;
             x + width <= DASHBOARD_WIDTH;
             x += GRID_SIZE)
        {
            WidgetGeometry candidate
            {
                x, y, width, height
            };

            bool collision = false;

            // Check against all existing widgets
            for (const auto &widget :
                 active_definition->widgets)
            {
                WidgetGeometry existing
                {
                    widget.x,
                    widget.y,
                    widget.width,
                    widget.height
                };

                if (rectangles_overlap(
                    candidate,
                    existing))
                {
                    collision = true;
                    break;
                }
            }

            // Return the first available position
            if (!collision)
            {
                out_x = x;
                out_y = y;

                return true;
            }
        }
    }

    return false;
}

// =============================================
// Add a widget to the active dashboard
// =============================================

bool dashboard_manager_add_widget(
    const Widget &config
)
{
    if (!edit_mode ||
        active_page == nullptr ||
        active_definition == nullptr)
    {
        return false;
    }

    finish_drag(false);

    int width;
    int height;

    // Determine default dimensions
    if (!get_default_widget_size(
        config.gauge_type,
        width,
        height))
    {
        return false;
    }

    // Find an available position
    int x;
    int y;

    if (!find_available_position(
        width, height, x, y))
    {
        printf("No available widget space\n");

        return false;
    }

    // Create a copy of the widget configuration
    DashboardWidget placement
    {
        config,

        static_cast<uint16_t>(x),
        static_cast<uint16_t>(y),

        static_cast<uint16_t>(width),
        static_cast<uint16_t>(height)
    };

    // Create graphical widget
    WidgetId id = widget_manager_create(
        active_page,
        placement.config,
        x,
        y,
        width,
        height
    );

    if (id == INVALID_WIDGET_ID)
    {
        printf("Widget creation failed\n");

        return false;
    }

    // Retrieve graphical container
    lv_obj_t *container =
        widget_manager_get_container(id);

    if (container == nullptr)
    {
        widget_manager_remove(id);

        return false;
    }

    // Create editor objects
    lv_obj_t *overlay =
        create_selection_overlay(container);

    lv_obj_t *handle =
        create_resize_handle(overlay);

    // Store the new dashboard configuration
    active_definition->widgets.push_back(
        placement
    );

    // Store the corresponding runtime entry
    active_entries.push_back(
        {id, overlay, handle}
    );

    // Register telemetry subscription
    register_signal(
        placement.config.signal_id
    );

    // Enable selection overlay
    lv_obj_clear_flag(
        overlay,
        LV_OBJ_FLAG_HIDDEN
    );

    // Automatically select the new widget
    selected_index =
        active_entries.size() - 1;

    edit_tool = DashboardEditTool::SELECT;

    update_selection_highlights();

    // Notify the UI
    if (selection_callback != nullptr)
    {
        selection_callback(selected_index);
    }

    // Scroll to the newly added widget
    lv_obj_update_layout(active_page);

    lv_obj_scroll_to_view(
        container,
        LV_ANIM_OFF
    );

    // Diagnostics
    printf(
        "Widget added: %s\n",
        placement.config.name.c_str()
    );

    printf(
        "Position: %d, %d\n",
        x, y
    );

    printf(
        "Dimensions: %d x %d\n",
        width, height
    );

    printf(
        "Active widgets: %u\n",
        static_cast<unsigned>(
            widget_manager_count()
        )
    );

    printf(
        "Unique signals: %u\n",
        static_cast<unsigned>(
            active_signals.size()
        )
    );

    return true;
}

// =============================================
// Delete the selected dashboard widget
// =============================================

bool dashboard_manager_delete_selected()
{
    if (!edit_mode ||
        active_definition == nullptr ||
        selected_index == DASHBOARD_NO_SELECTION ||
        selected_index >= active_entries.size() ||
        selected_index >=
            active_definition->widgets.size())
    {
        return false;
    }

    finish_drag(false);

    std::size_t index = selected_index;

    WidgetId id = active_entries[index].id;

    // Preserve name for diagnostics
    std::string name =
        active_definition->widgets[index]
            .config.name;

    // Remove graphical widget and its children
    if (!widget_manager_remove(id))
    {
        printf("Widget removal failed\n");

        return false;
    }

    // Remove runtime mapping
    active_entries.erase(
        active_entries.begin() + index
    );

    // Remove dashboard configuration
    active_definition->widgets.erase(
        active_definition->widgets.begin() + index
    );

    // Clear the selection
    selected_index = DASHBOARD_NO_SELECTION;

    edit_tool = DashboardEditTool::SELECT;

    // Rebuild telemetry subscriptions
    active_signals.clear();

    for (const auto &widget :
         active_definition->widgets)
    {
        register_signal(
            widget.config.signal_id
        );
    }

    update_selection_highlights();

    // Notify UI that no widget is selected
    if (selection_callback != nullptr)
    {
        selection_callback(selected_index);
    }

    // Diagnostics
    printf(
        "Widget deleted: %s\n",
        name.c_str()
    );

    printf(
        "Active widgets: %u\n",
        static_cast<unsigned>(
            widget_manager_count()
        )
    );

    printf(
        "Unique signals: %u\n",
        static_cast<unsigned>(
            active_signals.size()
        )
    );

    return true;
}

// =============================================
// Update selected widget configuration
// =============================================

bool dashboard_manager_update_selected(
    const Widget &config
)
{
    if (!edit_mode ||
        active_definition == nullptr ||
        active_page == nullptr ||
        selected_index >= active_entries.size() ||
        selected_index >=
            active_definition->widgets.size())
    {
        return false;
    }

    finish_drag(false);

    std::size_t index = selected_index;

    DashboardWidget &widget =
        active_definition->widgets[index];

    // Copy proposed configuration
    Widget replacement = config;

    // Validate display name
    if (replacement.name.find_first_not_of(
            " \t\r\n") == std::string::npos)
    {
        printf("Invalid widget name\n");
        return false;
    }

    // Validate measurement range
    if (!std::isfinite(replacement.min_value) ||
        !std::isfinite(replacement.max_value) ||
        replacement.max_value <=
            replacement.min_value ||
        !std::isfinite(
            replacement.max_value -
            replacement.min_value))
    {
        printf("Invalid widget range\n");
        return false;
    }

    if (config.decimal_places > WIDGET_MAX_DECIMAL_PLACES)
    {
        return false;
    }

    // Signal and unit cannot change yet
    if (replacement.signal_id !=
            widget.config.signal_id ||
        replacement.unit != widget.config.unit)
    {
        return false;
    }

    // Verify that the current dimensions support
    // the proposed renderer
    if (!widget_manager_valid_size(
        replacement.gauge_type,
        widget.width,
        widget.height))
    {
        printf("Widget dimensions too small\n");
        return false;
    }

    // Avoid recreating an unchanged widget
    if (replacement.name == widget.config.name &&
        replacement.gauge_type ==
            widget.config.gauge_type &&
        replacement.background_color ==
            widget.config.background_color &&
        replacement.accent_color ==
            widget.config.accent_color &&
        replacement.min_value ==
            widget.config.min_value &&
        replacement.max_value ==
            widget.config.max_value &&
        replacement.decimal_places ==
            widget.config.decimal_places)
    {
        return true;
    }


    WidgetId old_id =
        active_entries[index].id;

    // =========================================
    // Create replacement graphical widget
    // =========================================

    WidgetId new_id = widget_manager_create(
        active_page,
        replacement,
        widget.x,
        widget.y,
        widget.width,
        widget.height
    );

    if (new_id == INVALID_WIDGET_ID)
    {
        printf("Replacement creation failed\n");
        return false;
    }

    lv_obj_t *container =
        widget_manager_get_container(new_id);

    if (container == nullptr)
    {
        widget_manager_remove(new_id);
        return false;
    }

    // Recreate editor objects
    lv_obj_t *overlay =
        create_selection_overlay(container);

    lv_obj_t *handle =
        create_resize_handle(overlay);

    // =========================================
    // Remove previous graphical widget
    // =========================================

    if (!widget_manager_remove(old_id))
    {
        widget_manager_remove(new_id);

        printf("Original widget removal failed\n");
        return false;
    }

    // =========================================
    // Commit configuration
    // =========================================

    widget.config = replacement;

    active_entries[index] =
    {
        new_id,
        overlay,
        handle
    };

    // Keep the replacement selected
    lv_obj_clear_flag(
        overlay,
        LV_OBJ_FLAG_HIDDEN
    );

    edit_tool = DashboardEditTool::SELECT;

    update_selection_highlights();

    // Update the UI selection information
    if (selection_callback != nullptr)
    {
        selection_callback(selected_index);
    }

    // =========================================
    // Diagnostics
    // =========================================

    printf(
        "Widget configuration updated: %s\n",
        replacement.name.c_str()
    );

    printf(
        "Gauge type: %u\n",
        static_cast<unsigned>(
            replacement.gauge_type
        )
    );

    printf(
        "Accent color: #%06lX\n",
        static_cast<unsigned long>(
            replacement.accent_color
        )
    );

    printf(
        "Background color: #%06lX\n",
        static_cast<unsigned long>(
            replacement.background_color
        )
    );

    printf(
        "Range: %.2f to %.2f\n",
        replacement.min_value,
        replacement.max_value
    );

    printf(
        "Decimal places: %u\n",
        static_cast<unsigned>(
            replacement.decimal_places
        )
    );

    printf(
        "Active widgets: %u\n",
        static_cast<unsigned>(
            widget_manager_count()
        )
    );

    return true;
}

const std::vector<SignalId> &
dashboard_manager_active_signals()
{
    return active_signals;
}