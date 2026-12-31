#include "ui.hpp"

#include "dashboard_manager.hpp"
#include "widget_manager.hpp"

#include "lvgl.h"

#include <cstdio>

#include "widget_library.hpp"

#include <cstdlib>
#include <cmath>
#include <cerrno>

#include "dashboard_library.hpp"

#include <vector>

#include "obd_telemetry.hpp"

// =============================================
// UI state
// =============================================


static lv_obj_t *dashboard_host = nullptr;

static lv_obj_t *dashboard_title = nullptr;

static lv_obj_t *dashboard_menu_button = nullptr;

static lv_obj_t *edit_button = nullptr;

static lv_obj_t *edit_button_label = nullptr;

static lv_obj_t *selection_label = nullptr;

static Dashboard *current_dashboard = nullptr;

static lv_obj_t *select_tool_button = nullptr;

static lv_obj_t *move_tool_button = nullptr;

static lv_obj_t *resize_tool_button = nullptr;

static lv_obj_t *add_tool_button = nullptr;

static lv_obj_t *delete_tool_button = nullptr;

// Editor menu state
static lv_obj_t *editor_modal = nullptr;

static lv_obj_t *editor_modal_message = nullptr;

static lv_obj_t *settings_tool_button = nullptr;

// =============================================
// Dashboard edit transaction state
// =============================================

static std::vector<DashboardWidget> edit_backup;

static DashboardId editing_dashboard_id =
    INVALID_DASHBOARD_ID;

static lv_obj_t *obd_button = nullptr;

static lv_obj_t *obd_button_label = nullptr;


// =============================================
// Widget settings menu state
// =============================================

struct WidgetSettingsUI
{
    std::size_t index = DASHBOARD_NO_SELECTION;

    lv_obj_t *form = nullptr;

    lv_obj_t *name_input = nullptr;

    lv_obj_t *gauge_dropdown = nullptr;

    lv_obj_t *accent_dropdown = nullptr;

    lv_obj_t *background_dropdown = nullptr;

    lv_obj_t *min_input = nullptr;

    lv_obj_t *max_input = nullptr;

    lv_obj_t *keyboard = nullptr;

    lv_obj_t *apply_button = nullptr;

    lv_obj_t *precision_dropdown = nullptr;
};

static WidgetSettingsUI settings;

// Dashboard naming menu
struct DashboardNameUI
{
    bool renaming = false;

    DashboardId id = INVALID_DASHBOARD_ID;

    lv_obj_t *input = nullptr;

    lv_obj_t *keyboard = nullptr;

    lv_obj_t *startup_checkbox = nullptr;
};
static DashboardNameUI dashboard_name_ui;


// Dashboard pending deletion
static DashboardId pending_delete_id =
    INVALID_DASHBOARD_ID;


// =============================================
// Decimal precision options
// =============================================

static constexpr char precision_names[] =
    "0 (123)\n"
    "1 (123.4)\n"
    "2 (123.45)\n"
    "3 (123.456)";

// =============================================
// Widget library pagination configuration
// =============================================

static constexpr std::size_t WIDGETS_PER_PAGE = 5;


// =============================================
// Widget category options
// =============================================

struct WidgetCategoryOption
{
    WidgetCategory category;

    const char *name;

    uint32_t color;
};


static constexpr WidgetCategoryOption category_options[] =
{
    {
        WidgetCategory::ENGINE_PERFORMANCE,
        "Engine Performance",
        0x38BDF8
    },

    {
        WidgetCategory::TEMPERATURE,
        "Temperatures",
        0xFB923C
    },

    {
        WidgetCategory::FUEL_SYSTEM,
        "Fuel System",
        0x4ADE80
    },

    {
        WidgetCategory::VEHICLE_HEALTH,
        "Vehicle Health",
        0xFACC15
    }
};


static constexpr std::size_t CATEGORY_COUNT =
    sizeof(category_options) /
    sizeof(category_options[0]);


// =============================================
// Reusable widget library row
// =============================================

struct WidgetMenuRow
{
    lv_obj_t *button = nullptr;

    lv_obj_t *name_label = nullptr;

    lv_obj_t *info_label = nullptr;

    lv_obj_t *action_label = nullptr;

    const Widget *widget = nullptr;

    const WidgetCategoryOption *category = nullptr;
};

// =============================================
// Widget library menu state
// =============================================

struct WidgetMenuUI
{
    lv_obj_t *modal = nullptr;

    lv_obj_t *category_label = nullptr;

    lv_obj_t *back_button = nullptr;

    lv_obj_t *previous_button = nullptr;

    lv_obj_t *next_button = nullptr;

    bool category_view = true;

    WidgetCategory selected_category =
        WidgetCategory::ENGINE_PERFORMANCE;

    std::size_t page = 0;

    std::size_t page_count = 1;

    std::size_t category_page = 0;

    WidgetMenuRow rows[WIDGETS_PER_PAGE];
};


static WidgetMenuUI widget_menu;

static void obd_button_cb(lv_event_t *)
{
    ObdTelemetryState state =
        obd_telemetry_get_state();

    switch (state)
    {
        case ObdTelemetryState::IDLE:

            obd_telemetry_start();

            break;

        case ObdTelemetryState::DISCOVERING:
        case ObdTelemetryState::LIVE:

            obd_telemetry_stop();

            break;

        default:
            break;
    }
}

static void refresh_obd_button()
{
    if (obd_button == nullptr ||
        obd_button_label == nullptr)
    {
        return;
    }

    ObdTelemetryState state =
        obd_telemetry_get_state();

    static ObdTelemetryState previous_state =
        ObdTelemetryState::IDLE;

    if (state == previous_state)
    {
        return;
    }

    previous_state = state;

    const char *text = "DISCOVER";

    uint32_t color = 0x2563EB;

    switch (state)
    {
        case ObdTelemetryState::IDLE:

            break;

        case ObdTelemetryState::DISCOVERING:

            text = "SCAN";

            color = 0xD97706;

            break;

        case ObdTelemetryState::LIVE:

            text =
                obd_telemetry_discovery_partial()
                    ? "PARTIAL"
                    : "LIVE";

            color =
                obd_telemetry_discovery_partial()
                    ? 0xD97706
                    : 0x16A34A;

            break;

        case ObdTelemetryState::STOPPED:

            text = "OFF";

            color = 0x64748B;

            lv_obj_add_state(
                obd_button,
                LV_STATE_DISABLED
            );

            break;

        case ObdTelemetryState::FAULT:

            text = obd_telemetry_get_fault_text();

            color = 0xB91C1C;

            lv_obj_add_state(
                obd_button,
                LV_STATE_DISABLED
            );

            break;
    }

    lv_label_set_text(
        obd_button_label,
        text
    );

    lv_obj_set_style_bg_color(
        obd_button,
        lv_color_hex(color),
        LV_PART_MAIN
    );
}

// =============================================
// UI refresh timer
// =============================================

static void ui_refresh_cb(lv_timer_t *)
{
    dashboard_manager_refresh();

    refresh_obd_button();
}
// =============================================
// Display selected dashboard
// =============================================

static bool show_dashboard(Dashboard &dashboard)
{
    if (dashboard_manager_is_editing())
    {
        return false;
    }

    // Already active
    if (current_dashboard == &dashboard)
    {
        return true;
    }

    Dashboard *previous = current_dashboard;

    // Load the requested dashboard
    if (!dashboard_manager_show(
        dashboard_host,
        dashboard))
    {
        current_dashboard = nullptr;

        // Attempt to restore the previous dashboard
        if (previous != nullptr &&
            dashboard_manager_show(
                dashboard_host,
                *previous))
        {
            current_dashboard = previous;

            lv_label_set_text(
                dashboard_title,
                previous->name.c_str()
            );
        }
        else
        {
            lv_label_set_text(
                dashboard_title,
                "Dashboard Error"
            );
        }

        printf(
            "Dashboard load failed: %s\n",
            dashboard.name.c_str()
        );

        return false;
    }

    current_dashboard = &dashboard;

    // Update dashboard header
    lv_label_set_text(
        dashboard_title,
        dashboard.name.c_str()
    );

    printf(
        "\nDashboard loaded: %s\n",
        dashboard.name.c_str()
    );

    printf(
        "Dashboard ID: %lu\n",
        static_cast<unsigned long>(dashboard.id)
    );

    printf(
        "Expected widgets: %u\n",
        static_cast<unsigned>(
            dashboard.widgets.size()
        )
    );

    printf(
        "Active widgets: %u\n",
        static_cast<unsigned>(
            widget_manager_count()
        )
    );

    printf(
        "Dashboard load test: %s\n",
        widget_manager_count() ==
            dashboard.widgets.size()
                ? "PASS"
                : "FAIL"
    );

    return true;
}

// =============================================
// Widget selection notification
// =============================================

static void selection_changed_cb(
    std::size_t index
)
{
    bool has_selection =
        current_dashboard != nullptr &&
        index != DASHBOARD_NO_SELECTION &&
        index < current_dashboard->widgets.size();

    // Update Delete button state
    if (delete_tool_button != nullptr)
    {
        if (has_selection)
        {
            lv_obj_clear_state(
                delete_tool_button,
                LV_STATE_DISABLED
            );
        }
        else
        {
            lv_obj_add_state(
                delete_tool_button,
                LV_STATE_DISABLED
            );
        }
    }

    // Enable Settings only when a widget is selected
    if (settings_tool_button != nullptr)
    {
        if (has_selection)
        {
            lv_obj_clear_state(
                settings_tool_button,
                LV_STATE_DISABLED
            );
        }
        else
        {
            lv_obj_add_state(
                settings_tool_button,
                LV_STATE_DISABLED
            );
        }
    }

    // Handle no selection
    if (!has_selection)
    {
        lv_label_set_text(
            selection_label,
            "Tap a widget to select"
        );

        return;
    }

    // Retrieve selected widget
    const DashboardWidget &widget =
        current_dashboard->widgets[index];

    lv_label_set_text_fmt(
        selection_label,
        "Selected: %s",
        widget.config.name.c_str()
    );

    printf(
        "Widget selected: [%u] %s\n",
        static_cast<unsigned>(index),
        widget.config.name.c_str()
    );
}

// =============================================
// Edit mode button callback
// =============================================

static void update_tool_buttons()
{
    DashboardEditTool tool =
        dashboard_manager_get_edit_tool();

    lv_obj_set_style_bg_color(
        select_tool_button,
        lv_color_hex(
            tool == DashboardEditTool::SELECT
                ? 0x2563EB
                : 0x334155
        ),
        0
    );

    lv_obj_set_style_bg_color(
        move_tool_button,
        lv_color_hex(
            tool == DashboardEditTool::MOVE
                ? 0x2563EB
                : 0x334155
        ),
        0
    );

    lv_obj_set_style_bg_color(
        resize_tool_button,
        lv_color_hex(
            tool == DashboardEditTool::RESIZE
                ? 0x2563EB
                : 0x334155
        ),
        0
    );
}

static void select_tool_cb(lv_event_t *)
{
    dashboard_manager_set_edit_tool(
        DashboardEditTool::SELECT
    );

    update_tool_buttons();

    printf("Edit tool: SELECT\n");
}


static void move_tool_cb(lv_event_t *)
{
    dashboard_manager_set_edit_tool(
        DashboardEditTool::MOVE
    );

    update_tool_buttons();

    printf("Edit tool: MOVE\n");
}


static void resize_tool_cb(lv_event_t *)
{
    dashboard_manager_set_edit_tool(
        DashboardEditTool::RESIZE
    );

    update_tool_buttons();

    printf("Edit tool: RESIZE\n");
}

static void show_editor_tools(bool visible)
{
    lv_obj_t *buttons[] =
    {
        select_tool_button,
        move_tool_button,
        resize_tool_button,
        add_tool_button,
        settings_tool_button,
        delete_tool_button
    };

    for (lv_obj_t *button : buttons)
    {
        if (visible)
        {
            lv_obj_clear_flag(
                button,
                LV_OBJ_FLAG_HIDDEN
            );
        }
        else
        {
            lv_obj_add_flag(
                button,
                LV_OBJ_FLAG_HIDDEN
            );
        }
    }

    if (visible)
    {
        update_tool_buttons();
    }
}

// =============================================
// Compare two widget configurations
// =============================================

static bool widget_configs_equal(
    const Widget &a,
    const Widget &b
)
{
    return
        a.name == b.name &&
        a.unit == b.unit &&
        a.gauge_type == b.gauge_type &&
        a.background_color == b.background_color &&
        a.accent_color == b.accent_color &&
        a.signal_id == b.signal_id &&
        a.min_value == b.min_value &&
        a.max_value == b.max_value &&
        a.decimal_places == b.decimal_places;
}

// =============================================
// Compare two dashboard widgets
// =============================================

static bool dashboard_widgets_equal(
    const DashboardWidget &a,
    const DashboardWidget &b
)
{
    return
        a.x == b.x &&
        a.y == b.y &&
        a.width == b.width &&
        a.height == b.height &&
        widget_configs_equal(
            a.config,
            b.config
        );
}

// =============================================
// Check if dashboard has been modified
// =============================================

static bool dashboard_edit_has_changes()
{
    if (current_dashboard == nullptr ||
        editing_dashboard_id !=
            current_dashboard->id)
    {
        return false;
    }

    const auto &widgets =
        current_dashboard->widgets;

    // Detect widget additions or deletions
    if (widgets.size() != edit_backup.size())
    {
        return true;
    }

    // Detect configuration or geometry changes
    for (std::size_t i = 0;
         i < widgets.size();
         i++)
    {
        if (!dashboard_widgets_equal(
            widgets[i],
            edit_backup[i]))
        {
            return true;
        }
    }

    return false;
}

static void open_finish_edit_menu();

// =============================================
// Edit / Done button callback
// =============================================

static void set_dashboard_editor_visible(
    bool editing
)
{
    show_editor_tools(editing);

    if (editing)
    {
        // Hide dashboard navigation
        lv_obj_add_flag(
            dashboard_menu_button,
            LV_OBJ_FLAG_HIDDEN
        );

        // Show selection information
        lv_obj_clear_flag(
            selection_label,
            LV_OBJ_FLAG_HIDDEN
        );

        // Change Edit button to Done
        lv_label_set_text(
            edit_button_label,
            "Done"
        );

        lv_obj_set_style_bg_color(
            edit_button,
            lv_color_hex(0x16A34A),
            0
        );
    }
    else
    {
        // Restore dashboard navigation
        lv_obj_clear_flag(
            dashboard_menu_button,
            LV_OBJ_FLAG_HIDDEN
        );

        // Hide selection information
        lv_obj_add_flag(
            selection_label,
            LV_OBJ_FLAG_HIDDEN
        );

        // Restore Edit button
        lv_label_set_text(
            edit_button_label,
            "Edit"
        );

        lv_obj_set_style_bg_color(
            edit_button,
            lv_color_hex(0x334155),
            0
        );
    }
}

// =============================================
// Begin dashboard editing transaction
// =============================================

static void begin_dashboard_edit()
{
    if (current_dashboard == nullptr ||
        dashboard_manager_is_editing())
    {
        return;
    }

    // Copy current widget configurations
    edit_backup =
        current_dashboard->widgets;

    editing_dashboard_id =
        current_dashboard->id;

    // Enable dashboard editing
    dashboard_manager_set_edit_mode(
        true,
        selection_changed_cb
    );

    set_dashboard_editor_visible(true);

    printf(
        "Dashboard edit transaction started\n"
    );

    printf(
        "Dashboard ID: %lu\n",
        static_cast<unsigned long>(
            editing_dashboard_id
        )
    );

    printf(
        "Backup widgets: %u\n",
        static_cast<unsigned>(
            edit_backup.size()
        )
    );

    printf(
        "Dashboard edit mode: ENABLED\n"
    );
}

// =============================================
// Finish dashboard editing transaction
// =============================================

static void finish_dashboard_edit(
    bool save_changes
)
{
    if (current_dashboard == nullptr ||
        !dashboard_manager_is_editing() ||
        editing_dashboard_id !=
            current_dashboard->id)
    {
        return;
    }

    bool modified =
        dashboard_edit_has_changes();

    // Disable editor before restoring anything
    dashboard_manager_set_edit_mode(false);

    // =========================================
    // Save changes
    // =========================================

    if (save_changes)
    {
        if (modified)
        {
            printf(
                "Dashboard changes saved (%s)\n",
                dashboard_library_persistence_enabled()
                    ? "SD card"
                    : "RAM only"
            );
        }
        else
        {
            printf(
                "No dashboard changes detected\n"
            );
        }
    }

    // =========================================
    // Discard changes
    // =========================================

    else if (modified)
    {
        // Restore original widget definitions
        current_dashboard->widgets.swap(
            edit_backup
        );

        printf(
            "Dashboard changes discarded\n"
        );

        printf(
            "Restored widgets: %u\n",
            static_cast<unsigned>(
                current_dashboard->widgets.size()
            )
        );

        // Rebuild graphical dashboard
        bool restored =
            dashboard_manager_show(
                dashboard_host,
                *current_dashboard
            );

        if (restored)
        {
            printf(
                "Dashboard restore test: %s\n",
                widget_manager_count() ==
                    current_dashboard->widgets.size()
                        ? "PASS"
                        : "FAIL"
            );
        }
        else
        {
            // Configuration remains restored.
            // Allow the user to reopen the dashboard.
            dashboard_manager_clear();

            current_dashboard = nullptr;

            lv_label_set_text(
                dashboard_title,
                "Dashboard Error"
            );

            printf(
                "Dashboard graphical restore failed\n"
            );
        }
    }

    // =========================================
    // End transaction
    // =========================================

    edit_backup.clear();

    editing_dashboard_id =
        INVALID_DASHBOARD_ID;

    set_dashboard_editor_visible(false);

    printf(
        "Dashboard edit transaction completed\n"
    );

    printf(
        "Dashboard edit mode: DISABLED\n"
    );
}

static void edit_button_cb(lv_event_t *)
{
    if (current_dashboard == nullptr ||
        editor_modal != nullptr)
    {
        return;
    }

    // =========================================
    // Enter edit mode
    // =========================================

    if (!dashboard_manager_is_editing())
    {
        begin_dashboard_edit();

        return;
    }

    // =========================================
    // Exit without confirmation if unchanged
    // =========================================

    if (!dashboard_edit_has_changes())
    {
        finish_dashboard_edit(true);

        return;
    }

    // =========================================
    // Confirm dashboard modifications
    // =========================================

    open_finish_edit_menu();
}


// =============================================
// Create a navigation button
// =============================================

static lv_obj_t *create_nav_button(
    lv_obj_t *parent,
    const char *text,
    lv_coord_t x,
    lv_event_cb_t callback
)
{
    lv_obj_t *button = lv_btn_create(parent);

    lv_obj_set_size(button, 150, 36);

    lv_obj_align(
        button,
        LV_ALIGN_TOP_LEFT,
        x, 4
    );

    lv_obj_set_style_radius(
        button, 6, 0
    );

    lv_obj_set_style_bg_color(
        button,
        lv_color_hex(0x334155),
        0
    );

    lv_obj_set_style_shadow_width(
        button, 0, 0
    );

    lv_obj_add_event_cb(
        button,
        callback,
        LV_EVENT_CLICKED,
        nullptr
    );

    lv_obj_t *label = lv_label_create(button);

    lv_label_set_text(label, text);

    lv_obj_set_style_text_color(
        label,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_center(label);

    return button;
}

// =============================================
// Close editor menu
// =============================================

static void close_editor_modal()
{
    if (editor_modal == nullptr)
    {
        return;
    }

    // Clear paginated widget library state
    if (editor_modal == widget_menu.modal)
    {
        widget_menu = WidgetMenuUI{};
    }

    // Disconnect dashboard naming keyboard
    if (dashboard_name_ui.keyboard != nullptr)
    {
        lv_keyboard_set_textarea(
            dashboard_name_ui.keyboard,
            nullptr
        );
    }

    // Clear dashboard menu state
    dashboard_name_ui = DashboardNameUI{};

    pending_delete_id = INVALID_DASHBOARD_ID;

    // Disconnect keyboard from its text area
    if (settings.keyboard != nullptr)
    {
        lv_keyboard_set_textarea(
            settings.keyboard,
            nullptr
        );
    }

    // Clear settings menu references
    settings = WidgetSettingsUI{};

    lv_obj_t *modal = editor_modal;

    editor_modal = nullptr;
    editor_modal_message = nullptr;

    // Hide immediately
    lv_obj_add_flag(
        modal,
        LV_OBJ_FLAG_HIDDEN
    );

    // Delete safely after the current event
    lv_obj_del_async(modal);
}


static void close_editor_modal_cb(lv_event_t *)
{
    close_editor_modal();
}

// =============================================
// Create editor menu
// =============================================

static lv_obj_t *create_editor_modal(
    const char *title_text
)
{
    if (editor_modal != nullptr)
    {
        return nullptr;
    }

    editor_modal = lv_obj_create(lv_scr_act());

    lv_obj_set_size(
        editor_modal,
        320, 480
    );

    lv_obj_center(editor_modal);

    lv_obj_set_style_bg_color(
        editor_modal,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_set_style_bg_opa(
        editor_modal,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_border_width(
        editor_modal, 0, 0
    );

    lv_obj_set_style_radius(
        editor_modal, 0, 0
    );

    lv_obj_set_style_pad_all(
        editor_modal, 0, 0
    );

    lv_obj_clear_flag(
        editor_modal,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_add_flag(
        editor_modal,
        LV_OBJ_FLAG_CLICKABLE
    );

    // Ensure the menu appears above the dashboard
    lv_obj_move_foreground(editor_modal);

    // Menu title
    lv_obj_t *title =
        lv_label_create(editor_modal);

    lv_label_set_text(
        title,
        title_text
    );

    lv_obj_set_style_text_color(
        title,
        lv_color_hex(0xFFFFFF),
        0
    );

#if LV_FONT_MONTSERRAT_24
    lv_obj_set_style_text_font(
        title,
        &lv_font_montserrat_24,
        0
    );
#endif

    lv_obj_align(
        title,
        LV_ALIGN_TOP_LEFT,
        10, 10
    );

    // Close button
    lv_obj_t *close_button =
        create_nav_button(
            editor_modal,
            "Close",
            244,
            close_editor_modal_cb
        );

    lv_obj_set_size(
        close_button,
        70, 36
    );

    lv_obj_align(
        close_button,
        LV_ALIGN_TOP_RIGHT,
        -6, 6
    );

    // Menu status message
    editor_modal_message =
        lv_label_create(editor_modal);

    lv_obj_set_width(
        editor_modal_message,
        300
    );

    lv_obj_set_style_text_align(
        editor_modal_message,
        LV_TEXT_ALIGN_CENTER,
        0
    );

    lv_obj_set_style_text_color(
        editor_modal_message,
        lv_color_hex(0x94A3B8),
        0
    );

    lv_obj_align(
        editor_modal_message,
        LV_ALIGN_BOTTOM_MID,
        0, -10
    );

    lv_label_set_text(
        editor_modal_message,
        ""
    );

    return editor_modal;
}

// =============================================
// Gauge type descriptions
// =============================================

static const char *get_gauge_type_name(
    GaugeType type
)
{
    switch (type)
    {
        case GaugeType::NUMERIC:
            return "Numeric";

        case GaugeType::CIRCULAR:
            return "Circular Gauge";

        case GaugeType::HORIZONTAL_BAR:
            return "Horizontal Bar";

        case GaugeType::VERTICAL_BAR:
            return "Vertical Bar";

        case GaugeType::LINE_GRAPH:
            return "Line Graph";

        case GaugeType::STATUS:
            return "Status Indicator";

        default:
            return "Unknown";
    }
}

// =============================================
// Count available widgets in a category
// =============================================

static std::size_t count_category_widgets(
    WidgetCategory category
)
{
    std::size_t count = 0;

    for (const Widget &widget :
         WidgetLibrary::widgets)
    {
        if (WidgetLibrary::get_category(widget) ==
            category)
        {
            count++;
        }
    }

    return count;
}

static const char *get_category_name(
    WidgetCategory category
)
{
    for (const auto &option : category_options)
    {
        if (option.category == category)
        {
            return option.name;
        }
    }

    return "Unknown Category";
}

static void set_menu_button_enabled(
    lv_obj_t *button,
    bool enabled
)
{
    if (enabled)
    {
        lv_obj_clear_state(
            button,
            LV_STATE_DISABLED
        );
    }
    else
    {
        lv_obj_add_state(
            button,
            LV_STATE_DISABLED
        );
    }
}

// =============================================
// Refresh existing widget menu rows
// =============================================

static void refresh_widget_menu()
{
    if (widget_menu.modal == nullptr)
    {
        return;
    }

    // =========================================
    // Determine total number of entries
    // =========================================

    std::size_t total_entries =
        widget_menu.category_view
            ? CATEGORY_COUNT
            : count_category_widgets(
                widget_menu.selected_category
            );

    widget_menu.page_count =
        (total_entries + WIDGETS_PER_PAGE - 1) /
        WIDGETS_PER_PAGE;

    if (widget_menu.page_count == 0)
    {
        widget_menu.page_count = 1;
    }

    // Keep page within valid bounds
    if (widget_menu.page >= widget_menu.page_count)
    {
        widget_menu.page =
            widget_menu.page_count - 1;
    }

    std::size_t start_index =
        widget_menu.page * WIDGETS_PER_PAGE;


    // =========================================
    // Reset reusable rows
    // =========================================

    for (auto &row : widget_menu.rows)
    {
        row.widget = nullptr;
        row.category = nullptr;

        lv_obj_add_flag(
            row.button,
            LV_OBJ_FLAG_HIDDEN
        );
    }


    // =========================================
    // Display category selection page
    // =========================================

    if (widget_menu.category_view)
    {
        lv_label_set_text(
            widget_menu.category_label,
            "Select a Category"
        );

        for (std::size_t i = 0;
             i < WIDGETS_PER_PAGE;
             i++)
        {
            std::size_t index = start_index + i;

            if (index >= CATEGORY_COUNT)
            {
                break;
            }

            const auto &option =
                category_options[index];

            WidgetMenuRow &row =
                widget_menu.rows[i];

            row.category = &option;

            lv_label_set_text(
                row.name_label,
                option.name
            );

            lv_obj_set_style_text_color(
                row.name_label,
                lv_color_hex(option.color),
                0
            );

            lv_label_set_text_fmt(
                row.info_label,
                "%u widgets",
                static_cast<unsigned>(
                    count_category_widgets(
                        option.category
                    )
                )
            );

            lv_label_set_text(
                row.action_label,
                ">"
            );

            lv_obj_set_style_text_color(
                row.action_label,
                lv_color_hex(option.color),
                0
            );

            lv_obj_clear_flag(
                row.button,
                LV_OBJ_FLAG_HIDDEN
            );
        }
    }


    // =========================================
    // Display individual widget templates
    // =========================================

    else
    {
        lv_label_set_text(
            widget_menu.category_label,
            get_category_name(
                widget_menu.selected_category
            )
        );

        std::size_t matching_index = 0;

        std::size_t row_index = 0;

        for (const Widget &config :
             WidgetLibrary::widgets)
        {
            // Ignore other categories
            if (WidgetLibrary::get_category(config) !=
                widget_menu.selected_category)
            {
                continue;
            }

            // Skip entries belonging to earlier pages
            if (matching_index++ < start_index)
            {
                continue;
            }

            // Stop after filling available rows
            if (row_index >= WIDGETS_PER_PAGE)
            {
                break;
            }

            WidgetMenuRow &row =
                widget_menu.rows[row_index++];

            row.widget = &config;

            lv_label_set_text(
                row.name_label,
                config.name.c_str()
            );

            lv_obj_set_style_text_color(
                row.name_label,
                lv_color_hex(0xFFFFFF),
                0
            );

            lv_label_set_text(
                row.info_label,
                get_gauge_type_name(
                    config.gauge_type
                )
            );

            lv_label_set_text(
                row.action_label,
                "+"
            );

            lv_obj_set_style_text_color(
                row.action_label,
                lv_color_hex(config.accent_color),
                0
            );

            lv_obj_clear_flag(
                row.button,
                LV_OBJ_FLAG_HIDDEN
            );
        }
    }


    // =========================================
    // Update navigation controls
    // =========================================

    if (widget_menu.category_view)
    {
        lv_obj_add_flag(
            widget_menu.back_button,
            LV_OBJ_FLAG_HIDDEN
        );
    }
    else
    {
        lv_obj_clear_flag(
            widget_menu.back_button,
            LV_OBJ_FLAG_HIDDEN
        );
    }

    set_menu_button_enabled(
        widget_menu.previous_button,
        widget_menu.page > 0
    );

    set_menu_button_enabled(
        widget_menu.next_button,
        widget_menu.page + 1 <
            widget_menu.page_count
    );


    // =========================================
    // Update page information
    // =========================================

    lv_obj_set_style_text_color(
        editor_modal_message,
        lv_color_hex(0x94A3B8),
        0
    );

    lv_label_set_text_fmt(
        editor_modal_message,
        "Page %u of %u | %u %s",
        static_cast<unsigned>(
            widget_menu.page + 1
        ),
        static_cast<unsigned>(
            widget_menu.page_count
        ),
        static_cast<unsigned>(
            total_entries
        ),
        widget_menu.category_view
            ? "categories"
            : "widgets"
    );

    printf(
        "Widget menu: %s | Page %u/%u | %u entries\n",
        widget_menu.category_view
            ? "Categories"
            : get_category_name(
                widget_menu.selected_category
            ),
        static_cast<unsigned>(
            widget_menu.page + 1
        ),
        static_cast<unsigned>(
            widget_menu.page_count
        ),
        static_cast<unsigned>(
            total_entries
        )
    );
}

// =============================================
// Previous widget library page
// =============================================

static void widget_previous_page_cb(lv_event_t *)
{
    if (widget_menu.page > 0)
    {
        widget_menu.page--;

        refresh_widget_menu();
    }
}

// =============================================
// Next widget library page
// =============================================

static void widget_next_page_cb(lv_event_t *)
{
    if (widget_menu.page + 1 <
        widget_menu.page_count)
    {
        widget_menu.page++;

        refresh_widget_menu();
    }
}

// =============================================
// Return to widget categories
// =============================================

static void widget_category_back_cb(lv_event_t *)
{
    widget_menu.category_view = true;

    widget_menu.page =
        widget_menu.category_page;

    refresh_widget_menu();
}

// =============================================
// Widget library row selected
// =============================================

static void widget_menu_row_cb(lv_event_t *event)
{
    WidgetMenuRow *row =
        static_cast<WidgetMenuRow *>(
            lv_event_get_user_data(event)
        );

    if (row == nullptr ||
        widget_menu.modal == nullptr ||
        !dashboard_manager_is_editing())
    {
        return;
    }

    // =========================================
    // Category selected
    // =========================================

    if (widget_menu.category_view)
    {
        if (row->category == nullptr)
        {
            return;
        }

        widget_menu.selected_category =
            row->category->category;

        widget_menu.category_page =
            widget_menu.page;

        widget_menu.category_view = false;

        widget_menu.page = 0;

        refresh_widget_menu();

        return;
    }


    // =========================================
    // Individual widget selected
    // =========================================

    if (row->widget == nullptr)
    {
        return;
    }

    bool added =
        dashboard_manager_add_widget(
            *row->widget
        );

    if (added)
    {
        update_tool_buttons();

        close_editor_modal();
    }
    else
    {
        lv_label_set_text(
            editor_modal_message,
            "Unable to add widget"
        );

        lv_obj_set_style_text_color(
            editor_modal_message,
            lv_color_hex(0xF87171),
            0
        );
    }
}

// =============================================
// Create one reusable widget menu row
// =============================================

static void create_widget_menu_row(
    lv_obj_t *parent,
    WidgetMenuRow &row,
    int y
)
{
    // =========================================
    // Selection button
    // =========================================

    row.button = lv_btn_create(parent);

    lv_obj_set_size(
        row.button,
        300, 54
    );

    lv_obj_align(
        row.button,
        LV_ALIGN_TOP_MID,
        0, y
    );

    lv_obj_set_style_bg_color(
        row.button,
        lv_color_hex(0x1B2836),
        0
    );

    lv_obj_set_style_radius(
        row.button,
        6, 0
    );

    lv_obj_set_style_shadow_width(
        row.button,
        0, 0
    );

    lv_obj_set_style_pad_all(
        row.button,
        0, 0
    );


    // =========================================
    // Primary label
    // =========================================

    row.name_label =
        lv_label_create(row.button);

    lv_obj_set_width(
        row.name_label,
        250
    );

    lv_label_set_long_mode(
        row.name_label,
        LV_LABEL_LONG_DOT
    );

    lv_obj_align(
        row.name_label,
        LV_ALIGN_TOP_LEFT,
        12, 7
    );

    lv_obj_set_style_text_color(
        row.name_label,
        lv_color_hex(0xFFFFFF),
        0
    );


    // =========================================
    // Secondary information label
    // =========================================

    row.info_label =
        lv_label_create(row.button);

    lv_obj_set_style_text_color(
        row.info_label,
        lv_color_hex(0x94A3B8),
        0
    );

    lv_obj_align(
        row.info_label,
        LV_ALIGN_BOTTOM_LEFT,
        12, -7
    );


    // =========================================
    // Action indicator
    // =========================================

    row.action_label =
        lv_label_create(row.button);

    lv_obj_align(
        row.action_label,
        LV_ALIGN_RIGHT_MID,
        -12, 0
    );


    // =========================================
    // Register permanent row callback
    // =========================================

    lv_obj_add_event_cb(
        row.button,
        widget_menu_row_cb,
        LV_EVENT_CLICKED,
        &row
    );

    lv_obj_add_flag(
        row.button,
        LV_OBJ_FLAG_HIDDEN
    );
}

// =============================================
// Open paginated widget library
// =============================================

static void add_tool_cb(lv_event_t *)
{
    if (!dashboard_manager_is_editing())
    {
        return;
    }

    lv_obj_t *modal =
        create_editor_modal("Add Widget");

    if (modal == nullptr)
    {
        return;
    }

    // Initialize menu state
    widget_menu = WidgetMenuUI{};

    widget_menu.modal = modal;


    // =========================================
    // Category heading
    // =========================================

    widget_menu.category_label =
        lv_label_create(modal);

    lv_obj_set_style_text_color(
        widget_menu.category_label,
        lv_color_hex(0x94A3B8),
        0
    );

    lv_obj_align(
        widget_menu.category_label,
        LV_ALIGN_TOP_MID,
        0, 52
    );


    // =========================================
    // Allocate reusable rows
    // =========================================

    for (std::size_t i = 0;
         i < WIDGETS_PER_PAGE;
         i++)
    {
        create_widget_menu_row(
            modal,
            widget_menu.rows[i],
            78 + static_cast<int>(i) * 60
        );
    }


    // =========================================
    // Back button
    // =========================================

    widget_menu.back_button =
        create_nav_button(
            modal,
            "Back",
            10,
            widget_category_back_cb
        );

    lv_obj_set_size(
        widget_menu.back_button,
        94, 40
    );

    lv_obj_align(
        widget_menu.back_button,
        LV_ALIGN_TOP_LEFT,
        10, 392
    );


    // =========================================
    // Previous page button
    // =========================================

    widget_menu.previous_button =
        create_nav_button(
            modal,
            "Previous",
            113,
            widget_previous_page_cb
        );

    lv_obj_set_size(
        widget_menu.previous_button,
        94, 40
    );

    lv_obj_align(
        widget_menu.previous_button,
        LV_ALIGN_TOP_LEFT,
        113, 392
    );

    lv_obj_set_style_pad_all(
        widget_menu.previous_button,
        0, 0
    );


    // =========================================
    // Next page button
    // =========================================

    widget_menu.next_button =
        create_nav_button(
            modal,
            "Next",
            216,
            widget_next_page_cb
        );

    lv_obj_set_size(
        widget_menu.next_button,
        94, 40
    );

    lv_obj_align(
        widget_menu.next_button,
        LV_ALIGN_TOP_LEFT,
        216, 392
    );


    // =========================================
    // Display initial category page
    // =========================================

    refresh_widget_menu();

    printf(
        "Widget library opened: %u templates\n",
        static_cast<unsigned>(
            WidgetLibrary::widgets.size()
        )
    );

    printf(
        "Allocated widget menu rows: %u\n",
        static_cast<unsigned>(
            WIDGETS_PER_PAGE
        )
    );
}

// =============================================
// Confirm selected widget deletion
// =============================================

static void confirm_delete_cb(lv_event_t *)
{
    bool removed =
        dashboard_manager_delete_selected();

    if (removed)
    {
        update_tool_buttons();

        close_editor_modal();
    }
    else
    {
        lv_label_set_text(
            editor_modal_message,
            "Widget deletion failed"
        );

        lv_obj_set_style_text_color(
            editor_modal_message,
            lv_color_hex(0xF87171),
            0
        );
    }
}

// =============================================
// Delete widget button callback
// =============================================

static void delete_tool_cb(lv_event_t *)
{
    if (!dashboard_manager_is_editing() ||
        current_dashboard == nullptr)
    {
        return;
    }

    std::size_t index =
        dashboard_manager_selected_index();

    if (index == DASHBOARD_NO_SELECTION ||
        index >= current_dashboard->widgets.size())
    {
        return;
    }

    const DashboardWidget &widget =
        current_dashboard->widgets[index];

    lv_obj_t *modal =
        create_editor_modal("Delete Widget");

    if (modal == nullptr)
    {
        return;
    }

    // Confirmation message
    lv_obj_t *message =
        lv_label_create(modal);

    lv_obj_set_width(
        message,
        280
    );

    lv_label_set_long_mode(
        message,
        LV_LABEL_LONG_WRAP
    );

    lv_label_set_text_fmt(
        message,
        "Remove %s from this dashboard?",
        widget.config.name.c_str()
    );

    lv_obj_set_style_text_color(
        message,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_set_style_text_align(
        message,
        LV_TEXT_ALIGN_CENTER,
        0
    );

    lv_obj_align(
        message,
        LV_ALIGN_TOP_MID,
        0, 100
    );

    // Confirm button
    lv_obj_t *confirm_button =
        create_nav_button(
            modal,
            "Delete Widget",
            10,
            confirm_delete_cb
        );

    lv_obj_set_size(
        confirm_button,
        280, 44
    );

    lv_obj_align(
        confirm_button,
        LV_ALIGN_TOP_MID,
        0, 200
    );

    lv_obj_set_style_bg_color(
        confirm_button,
        lv_color_hex(0xB91C1C),
        0
    );

    // Cancel button
    lv_obj_t *cancel_button =
        create_nav_button(
            modal,
            "Cancel",
            10,
            close_editor_modal_cb
        );

    lv_obj_set_size(
        cancel_button,
        280, 44
    );

    lv_obj_align(
        cancel_button,
        LV_ALIGN_TOP_MID,
        0, 254
    );
}

// =============================================
// Widget settings options
// =============================================

static constexpr GaugeType gauge_options[] =
{
    GaugeType::NUMERIC,
    GaugeType::CIRCULAR,
    GaugeType::HORIZONTAL_BAR,
    GaugeType::VERTICAL_BAR,
    GaugeType::LINE_GRAPH,
    GaugeType::STATUS
};

static constexpr char gauge_names[] =
    "Numeric\n"
    "Circular Gauge\n"
    "Horizontal Bar\n"
    "Vertical Bar\n"
    "Line Graph\n"
    "Status Indicator";


// =============================================
// Accent color options
// =============================================

static constexpr uint32_t accent_colors[] =
{
    0x38BDF8,   // Blue
    0x4ADE80,   // Green
    0xFB923C,   // Orange
    0xFACC15,   // Yellow
    0xF87171,   // Red
    0xA78BFA,   // Purple
    0xFFFFFF    // White
};

static constexpr char accent_names[] =
    "Keep Current\n"
    "Blue\n"
    "Green\n"
    "Orange\n"
    "Yellow\n"
    "Red\n"
    "Purple\n"
    "White";


// =============================================
// Background color options
// =============================================

static constexpr uint32_t background_colors[] =
{
    0x1B2836,   // Default
    0x000000,   // Black
    0x334155,   // Slate
    0x172E29,   // Dark Green
    0x302039,   // Dark Purple
    0x3C2525    // Dark Red
};

static constexpr char background_names[] =
    "Keep Current\n"
    "Default\n"
    "Black\n"
    "Slate\n"
    "Dark Green\n"
    "Dark Purple\n"
    "Dark Red";

// =============================================
// Find current color in a preset array
// =============================================

template <std::size_t N>
static uint16_t find_color_index(
    const uint32_t (&colors)[N],
    uint32_t current_color
)
{
    for (std::size_t i = 0; i < N; i++)
    {
        if (colors[i] == current_color)
        {
            // Index 0 represents Keep Current
            return static_cast<uint16_t>(i + 1);
        }
    }

    return 0;
}


// =============================================
// Retrieve selected color
// =============================================

template <std::size_t N>
static uint32_t get_selected_color(
    lv_obj_t *dropdown,
    const uint32_t (&colors)[N],
    uint32_t current_color
)
{
    uint16_t index =
        lv_dropdown_get_selected(dropdown);

    if (index == 0 || index > N)
    {
        return current_color;
    }

    return colors[index - 1];
}

// =============================================
// Hide settings keyboard
// =============================================

static void hide_settings_keyboard()
{
    if (settings.keyboard == nullptr)
    {
        return;
    }

    lv_keyboard_set_textarea(
        settings.keyboard,
        nullptr
    );

    lv_obj_add_flag(
        settings.keyboard,
        LV_OBJ_FLAG_HIDDEN
    );

    // Restore full form height
    lv_obj_set_height(
        settings.form,
        320
    );

    lv_obj_clear_flag(
        settings.apply_button,
        LV_OBJ_FLAG_HIDDEN
    );
}

static void keyboard_close_cb(lv_event_t *)
{
    hide_settings_keyboard();
}

// =============================================
// Text field selected
// =============================================

static void settings_input_cb(lv_event_t *event)
{
    if (settings.keyboard == nullptr)
    {
        return;
    }

    lv_obj_t *target =
        lv_event_get_target(event);

    bool numeric =
        target == settings.min_input ||
        target == settings.max_input;

    lv_keyboard_set_mode(
        settings.keyboard,
        numeric
            ? LV_KEYBOARD_MODE_NUMBER
            : LV_KEYBOARD_MODE_TEXT_LOWER
    );

    lv_keyboard_set_textarea(
        settings.keyboard,
        target
    );

    // Reduce form height to make room
    lv_obj_set_height(
        settings.form,
        206
    );

    lv_obj_add_flag(
        settings.apply_button,
        LV_OBJ_FLAG_HIDDEN
    );

    lv_obj_clear_flag(
        settings.keyboard,
        LV_OBJ_FLAG_HIDDEN
    );

    lv_obj_move_foreground(
        settings.keyboard
    );

    // Ensure the selected input is visible
    lv_obj_update_layout(settings.form);

    lv_obj_scroll_to_view(
        target,
        LV_ANIM_OFF
    );
}

static void create_settings_label(
    lv_obj_t *parent,
    const char *text,
    int x,
    int y
)
{
    lv_obj_t *label =
        lv_label_create(parent);

    lv_label_set_text(label, text);

    lv_obj_set_style_text_color(
        label,
        lv_color_hex(0x94A3B8),
        0
    );

    lv_obj_align(
        label,
        LV_ALIGN_TOP_LEFT,
        x, y
    );
}

static lv_obj_t *create_settings_input(
    lv_obj_t *parent,
    const char *initial_text,
    int x,
    int y,
    int width,
    bool numeric
)
{
    lv_obj_t *input =
        lv_textarea_create(parent);

    lv_textarea_set_one_line(
        input,
        true
    );

    lv_textarea_set_max_length(
        input,
        numeric ? 24 : 40
    );

    if (numeric)
    {
        lv_textarea_set_accepted_chars(
            input,
            "0123456789.-+eE"
        );
    }

    lv_textarea_set_text(
        input,
        initial_text
    );

    lv_obj_set_size(
        input,
        width, 36
    );

    lv_obj_align(
        input,
        LV_ALIGN_TOP_LEFT,
        x, y
    );

    lv_obj_set_style_bg_color(
        input,
        lv_color_hex(0x253343),
        0
    );

    lv_obj_set_style_text_color(
        input,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_set_style_border_width(
        input,
        1,
        0
    );

    lv_obj_set_style_border_color(
        input,
        lv_color_hex(0x475569),
        0
    );

    lv_obj_set_style_pad_all(
        input,
        6,
        0
    );

    lv_obj_add_event_cb(
        input,
        settings_input_cb,
        LV_EVENT_CLICKED,
        nullptr
    );

    lv_obj_add_event_cb(
        input,
        keyboard_close_cb,
        LV_EVENT_READY,
        nullptr
    );

    return input;
}

static lv_obj_t *create_settings_dropdown(
    lv_obj_t *parent,
    const char *options,
    uint16_t selected,
    int x,
    int y,
    int width
)
{
    lv_obj_t *dropdown =
        lv_dropdown_create(parent);

    lv_dropdown_set_options(
        dropdown,
        options
    );

    lv_dropdown_set_selected(
        dropdown,
        selected
    );

    lv_obj_set_size(
        dropdown,
        width, 36
    );

    lv_obj_align(
        dropdown,
        LV_ALIGN_TOP_LEFT,
        x, y
    );

    lv_obj_set_style_bg_color(
        dropdown,
        lv_color_hex(0x253343),
        0
    );

    lv_obj_set_style_text_color(
        dropdown,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_set_style_border_width(
        dropdown,
        1,
        0
    );

    lv_obj_set_style_border_color(
        dropdown,
        lv_color_hex(0x475569),
        0
    );

    return dropdown;
}

static bool parse_float(
    const char *text,
    float &value
)
{
    if (text == nullptr || *text == '\0')
    {
        return false;
    }

    char *end = nullptr;

    errno = 0;

    float parsed =
        std::strtof(text, &end);

    if (end == text ||
        *end != '\0' ||
        errno == ERANGE ||
        !std::isfinite(parsed))
    {
        return false;
    }

    value = parsed;

    return true;
}

static void settings_error(
    const char *message
)
{
    lv_label_set_text(
        editor_modal_message,
        message
    );

    lv_obj_set_style_text_color(
        editor_modal_message,
        lv_color_hex(0xF87171),
        0
    );

    printf(
        "Widget settings rejected: %s\n",
        message
    );
}

// =============================================
// Apply widget settings
// =============================================

static void apply_settings_cb(lv_event_t *)
{
    if (current_dashboard == nullptr ||
        settings.index >=
            current_dashboard->widgets.size() ||
        settings.index !=
            dashboard_manager_selected_index())
    {
        return;
    }

    const DashboardWidget &selected =
        current_dashboard->widgets[settings.index];

    // Copy original configuration
    Widget updated = selected.config;

    // =========================================
    // Retrieve display name
    // =========================================

    updated.name =
        lv_textarea_get_text(
            settings.name_input
        );

    if (updated.name.find_first_not_of(
            " \t\r\n") == std::string::npos)
    {
        settings_error("Enter a widget name");
        return;
    }

    // =========================================
    // Retrieve gauge type
    // =========================================

    uint16_t gauge_index =
        lv_dropdown_get_selected(
            settings.gauge_dropdown
        );

    constexpr std::size_t gauge_count =
        sizeof(gauge_options) /
        sizeof(gauge_options[0]);

    if (gauge_index >= gauge_count)
    {
        settings_error("Invalid gauge type");
        return;
    }

    updated.gauge_type =
        gauge_options[gauge_index];

    // =========================================
    // Retrieve colors
    // =========================================

    updated.accent_color =
        get_selected_color(
            settings.accent_dropdown,
            accent_colors,
            updated.accent_color
        );

    updated.background_color =
        get_selected_color(
            settings.background_dropdown,
            background_colors,
            updated.background_color
        );

    // =========================================
    // Retrieve measurement range
    // =========================================

    if (!parse_float(
        lv_textarea_get_text(
            settings.min_input
        ),
        updated.min_value))
    {
        settings_error("Invalid minimum value");
        return;
    }

    if (!parse_float(
        lv_textarea_get_text(
            settings.max_input
        ),
        updated.max_value))
    {
        settings_error("Invalid maximum value");
        return;
    }

    if (updated.max_value <= updated.min_value ||
        !std::isfinite(
            updated.max_value - updated.min_value))
    {
        settings_error(
            "Invalid range: max must exceed min"
        );

        return;
    }

    // =========================================
    // Verify renderer dimensions
    // =========================================

    if (!widget_manager_valid_size(
        updated.gauge_type,
        selected.width,
        selected.height))
    {
        settings_error(
            "Resize widget before changing type"
        );

        return;
    }

    // =============================================
    // Retrieve decimal precision
    // =============================================

    uint16_t precision_index =
        lv_dropdown_get_selected(
            settings.precision_dropdown
        );

    if (precision_index > WIDGET_MAX_DECIMAL_PLACES)
    {
        settings_error("Invalid decimal precision");

        return;
    }

    updated.decimal_places =
        static_cast<uint8_t>(precision_index);

    // =========================================
    // Apply new configuration
    // =========================================

    if (dashboard_manager_update_selected(updated))
    {
        update_tool_buttons();

        close_editor_modal();
    }
    else
    {
        settings_error(
            "Unable to update widget"
        );
    }
}

// =============================================
// Open widget settings
// =============================================

static void settings_tool_cb(lv_event_t *)
{
    if (!dashboard_manager_is_editing() ||
        current_dashboard == nullptr)
    {
        return;
    }

    std::size_t index =
        dashboard_manager_selected_index();

    if (index >= current_dashboard->widgets.size())
    {
        return;
    }

    const DashboardWidget &selected =
        current_dashboard->widgets[index];

    const Widget &config =
        selected.config;

    lv_obj_t *modal =
        create_editor_modal("Widget Settings");

    if (modal == nullptr)
    {
        return;
    }

    settings = WidgetSettingsUI{};

    settings.index = index;

    // =========================================
    // Scrollable settings form
    // =========================================

    settings.form = lv_obj_create(modal);

    lv_obj_set_size(
        settings.form,
        300, 320
    );

    lv_obj_align(
        settings.form,
        LV_ALIGN_TOP_MID,
        0, 54
    );

    lv_obj_set_style_bg_color(
        settings.form,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_set_style_bg_opa(
        settings.form,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_border_width(
        settings.form,
        0,
        0
    );

    lv_obj_set_style_pad_all(
        settings.form,
        0,
        0
    );

    lv_obj_add_flag(
        settings.form,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_set_scroll_dir(
        settings.form,
        LV_DIR_VER
    );

    lv_obj_set_scrollbar_mode(
        settings.form,
        LV_SCROLLBAR_MODE_AUTO
    );

    // =========================================
    // Display name
    // =========================================

    create_settings_label(
        settings.form,
        "Display Name",
        5, 0
    );

    settings.name_input =
        create_settings_input(
            settings.form,
            config.name.c_str(),
            5, 20, 290,
            false
        );

    // =========================================
    // Gauge type
    // =========================================

    uint16_t current_gauge = 0;

    constexpr std::size_t gauge_count =
        sizeof(gauge_options) /
        sizeof(gauge_options[0]);

    for (std::size_t i = 0;
         i < gauge_count;
         i++)
    {
        if (gauge_options[i] == config.gauge_type)
        {
            current_gauge =
                static_cast<uint16_t>(i);

            break;
        }
    }

    create_settings_label(
        settings.form,
        "Gauge Type",
        5, 64
    );

    settings.gauge_dropdown =
        create_settings_dropdown(
            settings.form,
            gauge_names,
            current_gauge,
            5, 84, 290
        );

    // =========================================
    // Accent color
    // =========================================

    create_settings_label(
        settings.form,
        "Accent Color",
        5, 128
    );

    settings.accent_dropdown =
        create_settings_dropdown(
            settings.form,
            accent_names,
            find_color_index(
                accent_colors,
                config.accent_color
            ),
            5, 148, 290
        );

    // =========================================
    // Background color
    // =========================================

    create_settings_label(
        settings.form,
        "Background Color",
        5, 192
    );

    settings.background_dropdown =
        create_settings_dropdown(
            settings.form,
            background_names,
            find_color_index(
                background_colors,
                config.background_color
            ),
            5, 212, 290
        );

    // =========================================
    // Measurement range
    // =========================================

    char min_text[32];
    char max_text[32];

    snprintf(
        min_text,
        sizeof(min_text),
        "%.9g",
        config.min_value
    );

    snprintf(
        max_text,
        sizeof(max_text),
        "%.9g",
        config.max_value
    );

    // Minimum
    create_settings_label(
        settings.form,
        "Minimum",
        5, 256
    );

    settings.min_input =
        create_settings_input(
            settings.form,
            min_text,
            5, 276, 140,
            true
        );

    // Maximum
    create_settings_label(
        settings.form,
        "Maximum",
        155, 256
    );

    settings.max_input =
        create_settings_input(
            settings.form,
            max_text,
            155, 276, 140,
            true
        );

    // =============================================
    // Decimal precision
    // =============================================

    create_settings_label(
        settings.form,
        "Decimal Places",
        5, 320
    );

    settings.precision_dropdown =
        create_settings_dropdown(
            settings.form,
            precision_names,
            config.decimal_places,
            5, 340, 290
        );

    // =========================================
    // Apply button
    // =========================================

    settings.apply_button =
        create_nav_button(
            modal,
            "Apply Settings",
            10,
            apply_settings_cb
        );

    lv_obj_set_size(
        settings.apply_button,
        280, 44
    );

    lv_obj_align(
        settings.apply_button,
        LV_ALIGN_TOP_MID,
        0, 386
    );

    lv_obj_set_style_bg_color(
        settings.apply_button,
        lv_color_hex(0x16A34A),
        0
    );

    // =========================================
    // Virtual keyboard
    // =========================================

    settings.keyboard =
        lv_keyboard_create(modal);

    lv_obj_set_size(
        settings.keyboard,
        320, 210
    );

    lv_obj_align(
        settings.keyboard,
        LV_ALIGN_BOTTOM_MID,
        0, 0
    );

    lv_obj_add_event_cb(
        settings.keyboard,
        keyboard_close_cb,
        LV_EVENT_READY,
        nullptr
    );

    lv_obj_add_event_cb(
        settings.keyboard,
        keyboard_close_cb,
        LV_EVENT_CANCEL,
        nullptr
    );

    lv_obj_add_flag(
        settings.keyboard,
        LV_OBJ_FLAG_HIDDEN
    );

    // =========================================
    // Menu status information
    // =========================================

    lv_label_set_text(
        editor_modal_message,
        "Apply to update widget"
    );

    printf(
        "Widget settings opened: %s\n",
        config.name.c_str()
    );
}

// =============================================
// Dashboard management button
// =============================================

static lv_obj_t *create_dashboard_action(
    lv_obj_t *parent,
    const char *text,
    int x,
    int y,
    int width,
    lv_event_cb_t callback
)
{
    lv_obj_t *button = create_nav_button(
        parent,
        text,
        x,
        callback
    );

    lv_obj_set_size(button, width, 40);

    lv_obj_align(
        button,
        LV_ALIGN_TOP_LEFT,
        x, y
    );

    lv_obj_set_style_pad_all(button, 0, 0);

    return button;
}


// =============================================
// Display dashboard menu errors
// =============================================

static void dashboard_menu_error(
    const char *message
)
{
    if (editor_modal_message == nullptr)
    {
        return;
    }

    lv_label_set_text(
        editor_modal_message,
        message
    );

    lv_obj_set_style_text_color(
        editor_modal_message,
        lv_color_hex(0xF87171),
        0
    );

    printf(
        "Dashboard operation failed: %s\n",
        message
    );
}

// =============================================
// Select an existing dashboard
// =============================================

static void dashboard_select_cb(lv_event_t *event)
{
    const Dashboard *entry =
        static_cast<const Dashboard *>(
            lv_event_get_user_data(event)
        );

    if (entry == nullptr)
    {
        return;
    }

    Dashboard *dashboard =
        dashboard_library_get(entry->id);

    if (dashboard == nullptr)
    {
        return;
    }

    if (show_dashboard(*dashboard))
    {
        close_editor_modal();
    }
    else
    {
        dashboard_menu_error(
            "Unable to load dashboard"
        );
    }
}

// =============================================
// Apply dashboard name
// =============================================

static void dashboard_name_apply_cb(lv_event_t *)
{
    if (dashboard_name_ui.input == nullptr)
    {
        return;
    }

    std::string name =
        lv_textarea_get_text(
            dashboard_name_ui.input
        );

    // =========================================
    // Update existing dashboard properties
    // =========================================

    if (dashboard_name_ui.renaming)
    {
        DashboardId id = dashboard_name_ui.id;

        bool make_startup =
            dashboard_name_ui.startup_checkbox != nullptr &&
            lv_obj_has_state(
                dashboard_name_ui.startup_checkbox,
                LV_STATE_CHECKED
            );

        if (!dashboard_library_update_properties(
                id,
                name,
                make_startup))
        {
            dashboard_menu_error(
                "Invalid name or storage save failed"
            );

            return;
        }

        // Update the active dashboard title
        if (current_dashboard != nullptr &&
            current_dashboard->id == id)
        {
            lv_label_set_text(
                dashboard_title,
                current_dashboard->name.c_str()
            );
        }

        close_editor_modal();

        return;
    }

    // =========================================
    // Create new dashboard
    // =========================================

    Dashboard *dashboard =
        dashboard_library_create(name);

    if (dashboard == nullptr)
    {
        dashboard_menu_error(
            "Enter a valid, unique name"
        );

        return;
    }

    DashboardId new_id = dashboard->id;

    // Automatically display the new dashboard
    if (!show_dashboard(*dashboard))
    {
        // Roll back the failed creation
        dashboard_library_remove(new_id);

        dashboard_menu_error(
            "Unable to load new dashboard"
        );

        return;
    }

    close_editor_modal();

    printf(
        "Total dashboards: %u\n",
        static_cast<unsigned>(
            dashboard_library_all().size()
        )
    );
}

// =============================================
// Show dashboard name keyboard
// =============================================

static void dashboard_name_input_cb(lv_event_t *)
{
    if (dashboard_name_ui.keyboard == nullptr ||
        dashboard_name_ui.input == nullptr)
    {
        return;
    }

    lv_keyboard_set_textarea(
        dashboard_name_ui.keyboard,
        dashboard_name_ui.input
    );

    lv_obj_clear_flag(
        dashboard_name_ui.keyboard,
        LV_OBJ_FLAG_HIDDEN
    );

    lv_obj_move_foreground(
        dashboard_name_ui.keyboard
    );
}


// =============================================
// Hide dashboard name keyboard
// =============================================

static void dashboard_name_keyboard_close_cb(
    lv_event_t *
)
{
    if (dashboard_name_ui.keyboard == nullptr)
    {
        return;
    }

    lv_keyboard_set_textarea(
        dashboard_name_ui.keyboard,
        nullptr
    );

    lv_obj_add_flag(
        dashboard_name_ui.keyboard,
        LV_OBJ_FLAG_HIDDEN
    );
}

// =============================================
// Open dashboard creation / rename menu
// =============================================

static void open_dashboard_name_menu(
    bool renaming
)
{
    if (renaming && current_dashboard == nullptr)
    {
        return;
    }

    // Preserve target information before
    // closing the dashboard selection menu
    DashboardId id = renaming
        ? current_dashboard->id
        : INVALID_DASHBOARD_ID;

    std::string initial_name = renaming
        ? current_dashboard->name
        : "";

    close_editor_modal();

    lv_obj_t *modal = create_editor_modal(
        renaming
            ? "Edit Dashboard"
            : "New Dashboard"
    );

    if (modal == nullptr)
    {
        return;
    }

    dashboard_name_ui.renaming = renaming;
    dashboard_name_ui.id = id;

    // =========================================
    // Name field label
    // =========================================

    create_settings_label(
        modal,
        "Dashboard Name",
        15, 65
    );

    // =========================================
    // Name input
    // =========================================

    dashboard_name_ui.input =
        lv_textarea_create(modal);

    lv_textarea_set_one_line(
        dashboard_name_ui.input,
        true
    );

    lv_textarea_set_max_length(
        dashboard_name_ui.input,
        40
    );

    lv_textarea_set_placeholder_text(
        dashboard_name_ui.input,
        "Enter dashboard name"
    );

    lv_textarea_set_text(
        dashboard_name_ui.input,
        initial_name.c_str()
    );

    lv_obj_set_size(
        dashboard_name_ui.input,
        290, 42
    );

    lv_obj_align(
        dashboard_name_ui.input,
        LV_ALIGN_TOP_MID,
        0, 90
    );

    lv_obj_set_style_bg_color(
        dashboard_name_ui.input,
        lv_color_hex(0x253343),
        0
    );

    lv_obj_set_style_text_color(
        dashboard_name_ui.input,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_add_event_cb(
        dashboard_name_ui.input,
        dashboard_name_input_cb,
        LV_EVENT_CLICKED,
        nullptr
    );

    // =========================================
    // Apply button
    // =========================================

    lv_obj_t *apply_button =
        create_dashboard_action(
            modal,
            renaming
                ? "Save Changes"
                : "Create Dashboard",
            20,
            renaming ? 185 : 155,
            280,
            dashboard_name_apply_cb
        );

    lv_obj_set_style_bg_color(
        apply_button,
        lv_color_hex(0x16A34A),
        0
    );

    // =============================================
    // Startup dashboard preference
    // =============================================

    if (renaming)
    {
        dashboard_name_ui.startup_checkbox =
            lv_checkbox_create(modal);

        lv_checkbox_set_text(
            dashboard_name_ui.startup_checkbox,
            "Set as startup dashboard"
        );

        lv_obj_set_style_text_color(
            dashboard_name_ui.startup_checkbox,
            lv_color_hex(0xFFFFFF),
            LV_PART_MAIN
        );

        lv_obj_align(
            dashboard_name_ui.startup_checkbox,
            LV_ALIGN_TOP_LEFT,
            15, 145
        );

        bool is_startup =
            id == dashboard_library_get_startup_id();

        if (is_startup)
        {
            lv_obj_add_state(
                dashboard_name_ui.startup_checkbox,
                LV_STATE_CHECKED
            );

            // Always retain one startup dashboard
            lv_obj_add_state(
                dashboard_name_ui.startup_checkbox,
                LV_STATE_DISABLED
            );
        }
    }

    // =========================================
    // Status information
    // =========================================

    lv_obj_align(
        editor_modal_message,
        LV_ALIGN_TOP_MID,
        0,
        renaming ? 235 : 210
    );

    lv_label_set_text(
        editor_modal_message,
        dashboard_library_persistence_enabled()
            ? (renaming
                ? "Edit dashboard properties"
                : "Enter a unique dashboard name")
            : "Storage unavailable - RAM only"
    );

    // =========================================
    // Virtual keyboard
    // =========================================

    dashboard_name_ui.keyboard =
        lv_keyboard_create(modal);

    lv_obj_set_size(
        dashboard_name_ui.keyboard,
        320, 210
    );

    lv_obj_align(
        dashboard_name_ui.keyboard,
        LV_ALIGN_BOTTOM_MID,
        0, 0
    );

    lv_keyboard_set_mode(
        dashboard_name_ui.keyboard,
        LV_KEYBOARD_MODE_TEXT_LOWER
    );

    lv_keyboard_set_textarea(
        dashboard_name_ui.keyboard,
        dashboard_name_ui.input
    );

    lv_obj_add_event_cb(
        dashboard_name_ui.keyboard,
        dashboard_name_keyboard_close_cb,
        LV_EVENT_READY,
        nullptr
    );

    lv_obj_add_event_cb(
        dashboard_name_ui.keyboard,
        dashboard_name_keyboard_close_cb,
        LV_EVENT_CANCEL,
        nullptr
    );

    if (renaming)
    {
        lv_keyboard_set_textarea(
            dashboard_name_ui.keyboard,
            nullptr
        );

        lv_obj_add_flag(
            dashboard_name_ui.keyboard,
            LV_OBJ_FLAG_HIDDEN
        );
    }
}

static void create_dashboard_cb(lv_event_t *)
{
    open_dashboard_name_menu(false);
}


static void rename_dashboard_cb(lv_event_t *)
{
    open_dashboard_name_menu(true);
}

// =============================================
// Confirm dashboard deletion
// =============================================

static void confirm_dashboard_delete_cb(lv_event_t *)
{
    if (dashboard_library_all().size() <= 1)
    {
        dashboard_menu_error(
            "Cannot delete the last dashboard"
        );

        return;
    }

    DashboardId delete_id = pending_delete_id;

    Dashboard *victim =
        dashboard_library_get(delete_id);

    if (victim == nullptr)
    {
        dashboard_menu_error(
            "Dashboard not found"
        );

        return;
    }

    // =========================================
    // Switch away from the dashboard first
    // =========================================

    if (current_dashboard == victim)
    {
        Dashboard *replacement = nullptr;

        for (const Dashboard &dashboard :
             dashboard_library_all())
        {
            if (dashboard.id != delete_id)
            {
                replacement =
                    dashboard_library_get(
                        dashboard.id
                    );

                break;
            }
        }

        if (replacement == nullptr ||
            !show_dashboard(*replacement))
        {
            dashboard_menu_error(
                "Unable to switch dashboard"
            );

            return;
        }
    }

    // =========================================
    // Delete stored dashboard configuration
    // =========================================

    if (!dashboard_library_remove(delete_id))
    {
        dashboard_menu_error(
            "Dashboard deletion failed"
        );

        return;
    }

    close_editor_modal();

    printf(
        "Total dashboards: %u\n",
        static_cast<unsigned>(
            dashboard_library_all().size()
        )
    );
}

// =============================================
// Delete dashboard menu
// =============================================

static void delete_dashboard_cb(lv_event_t *)
{
    if (current_dashboard == nullptr ||
        dashboard_library_all().size() <= 1)
    {
        return;
    }

    DashboardId id = current_dashboard->id;

    std::string name = current_dashboard->name;

    close_editor_modal();

    lv_obj_t *modal =
        create_editor_modal("Delete Dashboard");

    if (modal == nullptr)
    {
        return;
    }

    pending_delete_id = id;

    // Confirmation message
    lv_obj_t *message =
        lv_label_create(modal);

    lv_obj_set_width(message, 280);

    lv_label_set_long_mode(
        message,
        LV_LABEL_LONG_WRAP
    );

    lv_label_set_text_fmt(
        message,
        "Delete %s and all of its widgets?",
        name.c_str()
    );

    lv_obj_set_style_text_color(
        message,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_set_style_text_align(
        message,
        LV_TEXT_ALIGN_CENTER,
        0
    );

    lv_obj_align(
        message,
        LV_ALIGN_TOP_MID,
        0, 100
    );

    // Delete button
    lv_obj_t *confirm_button =
        create_dashboard_action(
            modal,
            "Delete Dashboard",
            20, 200,
            280,
            confirm_dashboard_delete_cb
        );

    lv_obj_set_style_bg_color(
        confirm_button,
        lv_color_hex(0xB91C1C),
        0
    );

    // Cancel button
    create_dashboard_action(
        modal,
        "Cancel",
        20, 250,
        280,
        close_editor_modal_cb
    );
}

// =============================================
// Open dashboard management menu
// =============================================

static void dashboard_menu_cb(lv_event_t *)
{
    if (dashboard_manager_is_editing())
    {
        return;
    }

    lv_obj_t *modal =
        create_editor_modal("My Dashboards");

    if (modal == nullptr)
    {
        return;
    }

    // =========================================
    // Scrollable dashboard list
    // =========================================

    lv_obj_t *list = lv_obj_create(modal);

    lv_obj_set_size(list, 300, 282);

    lv_obj_align(
        list,
        LV_ALIGN_TOP_MID,
        0, 54
    );

    lv_obj_set_style_bg_color(
        list,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_set_style_bg_opa(
        list,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_border_width(
        list, 0, 0
    );

    lv_obj_set_style_pad_all(
        list, 0, 0
    );

    lv_obj_add_flag(
        list,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_set_scroll_dir(
        list,
        LV_DIR_VER
    );

    lv_obj_set_scrollbar_mode(
        list,
        LV_SCROLLBAR_MODE_AUTO
    );

    // =========================================
    // Create dashboard selection buttons
    // =========================================

    int y = 4;

    for (const Dashboard &dashboard :
         dashboard_library_all())
    {
        bool active =
            current_dashboard != nullptr &&
            dashboard.id == current_dashboard->id;

        bool startup =
            dashboard.id ==
                dashboard_library_get_startup_id();

        lv_obj_t *button = lv_btn_create(list);

        lv_obj_set_size(
            button,
            280, 54
        );

        lv_obj_align(
            button,
            LV_ALIGN_TOP_MID,
            0, y
        );

        lv_obj_set_style_bg_color(
            button,
            lv_color_hex(
                active ? 0x1E3A50 : 0x1B2836
            ),
            0
        );

        lv_obj_set_style_radius(
            button,
            6,
            0
        );

        lv_obj_set_style_shadow_width(
            button,
            0,
            0
        );

        lv_obj_set_style_pad_all(
            button,
            0,
            0
        );

        // Active dashboard border
        lv_obj_set_style_border_width(
            button,
            active ? 2 : 0,
            0
        );

        lv_obj_set_style_border_color(
            button,
            lv_color_hex(0x38BDF8),
            0
        );

        // =====================================
        // Dashboard name
        // =====================================

        lv_obj_t *name_label =
            lv_label_create(button);

        lv_label_set_text(
            name_label,
            dashboard.name.c_str()
        );

        lv_obj_set_width(
            name_label,
            250
        );

        lv_label_set_long_mode(
            name_label,
            LV_LABEL_LONG_DOT
        );

        lv_obj_set_style_text_color(
            name_label,
            lv_color_hex(0xFFFFFF),
            0
        );

        lv_obj_align(
            name_label,
            LV_ALIGN_TOP_LEFT,
            12, 7
        );

        // =====================================
        // Dashboard information
        // =====================================

        lv_obj_t *info_label =
            lv_label_create(button);

        lv_label_set_text_fmt(
            info_label,
            "%u widgets%s%s",
            static_cast<unsigned>(
                dashboard.widgets.size()
            ),
            active ? " | Active" : "",
            startup ? " | Startup" : ""
        );

        lv_obj_set_style_text_color(
            info_label,
            lv_color_hex(
                startup ? 0xFACC15 :
                active  ? 0x4ADE80 :
                        0x94A3B8
            ),
            0
        );

        lv_obj_align(
            info_label,
            LV_ALIGN_BOTTOM_LEFT,
            12, -7
        );

        // Associate the button with its
        // corresponding dashboard definition
        lv_obj_add_event_cb(
            button,
            dashboard_select_cb,
            LV_EVENT_CLICKED,
            const_cast<Dashboard *>(&dashboard)
        );

        y += 62;
    }

    // =========================================
    // Create dashboard button
    // =========================================

    lv_obj_t *create_button =
        create_dashboard_action(
            modal,
            "Create Dashboard",
            10, 346,
            145,
            create_dashboard_cb
        );

    lv_obj_set_style_bg_color(
        create_button,
        lv_color_hex(0x16A34A),
        0
    );

    // =========================================
    // Rename active dashboard
    // =========================================

    lv_obj_t *rename_button =
        create_dashboard_action(
            modal,
            "Edit Active",
            165, 346,
            145,
            rename_dashboard_cb
        );

    // =========================================
    // Delete active dashboard
    // =========================================

    lv_obj_t *delete_button =
        create_dashboard_action(
            modal,
            "Delete Active Dashboard",
            10, 394,
            300,
            delete_dashboard_cb
        );

    lv_obj_set_style_bg_color(
        delete_button,
        lv_color_hex(0x7F1D1D),
        0
    );

    // Disable actions without an active dashboard
    if (current_dashboard == nullptr)
    {
        lv_obj_add_state(
            rename_button,
            LV_STATE_DISABLED
        );

        lv_obj_add_state(
            delete_button,
            LV_STATE_DISABLED
        );
    }

    // Prevent deletion of the final dashboard
    if (dashboard_library_all().size() <= 1)
    {
        lv_obj_add_state(
            delete_button,
            LV_STATE_DISABLED
        );
    }

    lv_label_set_text(
        editor_modal_message,
        "Tap a dashboard to open it"
    );
}

// =============================================
// Save dashboard modifications
// =============================================

static void save_dashboard_changes_cb(
    lv_event_t *
)
{
    if (current_dashboard == nullptr ||
        !dashboard_manager_is_editing())
    {
        return;
    }

    // Persist changes before ending the transaction
    if (!dashboard_library_save())
    {
        lv_label_set_text(
            editor_modal_message,
            "Storage save failed. Please retry."
        );

        lv_obj_set_style_text_color(
            editor_modal_message,
            lv_color_hex(0xEF4444),
            0
        );

        return;
    }

    close_editor_modal();

    finish_dashboard_edit(true);
}

// =============================================
// Discard dashboard modifications
// =============================================

static void discard_dashboard_changes_cb(
    lv_event_t *
)
{
    close_editor_modal();

    finish_dashboard_edit(false);
}

// =============================================
// Finish editing confirmation menu
// =============================================

static void open_finish_edit_menu()
{
    if (!dashboard_manager_is_editing() ||
        current_dashboard == nullptr)
    {
        return;
    }

    lv_obj_t *modal =
        create_editor_modal("Finish Editing");

    if (modal == nullptr)
    {
        return;
    }

    // =========================================
    // Confirmation message
    // =========================================

    lv_obj_t *message =
        lv_label_create(modal);

    lv_obj_set_width(
        message,
        280
    );

    lv_label_set_long_mode(
        message,
        LV_LABEL_LONG_WRAP
    );

    lv_label_set_text(
        message,
        "Would you like to keep your "
        "dashboard changes?"
    );

    lv_obj_set_style_text_color(
        message,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_set_style_text_align(
        message,
        LV_TEXT_ALIGN_CENTER,
        0
    );

    lv_obj_align(
        message,
        LV_ALIGN_TOP_MID,
        0, 85
    );

    // =========================================
    // Save Changes
    // =========================================

    lv_obj_t *save_button =
        create_dashboard_action(
            modal,
            "Save Changes",
            20, 180,
            280,
            save_dashboard_changes_cb
        );

    lv_obj_set_height(
        save_button,
        48
    );

    lv_obj_set_style_bg_color(
        save_button,
        lv_color_hex(0x16A34A),
        0
    );

    // =========================================
    // Discard Changes
    // =========================================

    lv_obj_t *discard_button =
        create_dashboard_action(
            modal,
            "Discard Changes",
            20, 240,
            280,
            discard_dashboard_changes_cb
        );

    lv_obj_set_height(
        discard_button,
        48
    );

    lv_obj_set_style_bg_color(
        discard_button,
        lv_color_hex(0x7F1D1D),
        0
    );

    // =========================================
    // Continue Editing
    // =========================================

    lv_obj_t *continue_button =
        create_dashboard_action(
            modal,
            "Continue Editing",
            20, 300,
            280,
            close_editor_modal_cb
        );

    lv_obj_set_height(
        continue_button,
        48
    );

    // =========================================
    // Status information
    // =========================================

    lv_label_set_text(
        editor_modal_message,

        dashboard_library_persistence_enabled()
            ? "Dashboard has unsaved changes"
            : "Storage unavailable - RAM only"
    );

    printf(
        "Dashboard has unsaved changes\n"
    );
}

// =============================================
// UI initialization
// =============================================

void ui_init()
{
    lv_obj_t *screen = lv_scr_act();

    lv_obj_set_style_bg_color(
        screen,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_set_style_bg_opa(
        screen,
        LV_OPA_COVER,
        0
    );

    lv_obj_clear_flag(
        screen,
        LV_OBJ_FLAG_SCROLLABLE
    );


    // =========================================
    // Fixed header
    // =========================================

    lv_obj_t *header = lv_obj_create(screen);

    lv_obj_set_size(header, 320, 36);

    lv_obj_align(
        header,
        LV_ALIGN_TOP_MID,
        0, 0
    );

    lv_obj_set_style_bg_color(
        header,
        lv_color_hex(0x253343),
        0
    );

    lv_obj_set_style_bg_opa(
        header, LV_OPA_COVER, 0
    );

    lv_obj_set_style_border_width(
        header, 0, 0
    );

    lv_obj_set_style_radius(
        header, 0, 0
    );

    lv_obj_set_style_pad_all(
        header, 0, 0
    );

    lv_obj_clear_flag(
        header,
        LV_OBJ_FLAG_SCROLLABLE
    );

    // Dashboard name
    dashboard_title = lv_label_create(header);

    lv_obj_set_width(
        dashboard_title,
        155
    );

    lv_label_set_long_mode(
        dashboard_title,
        LV_LABEL_LONG_DOT
    );

    lv_label_set_text(
        dashboard_title,
        "Dashboard"
    );

    lv_obj_set_style_text_color(
        dashboard_title,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_align(
        dashboard_title,
        LV_ALIGN_LEFT_MID,
        10, 0
    );

    

    // =============================================
    // OBD connection control
    // =============================================

    obd_button = lv_btn_create(header);

    lv_obj_set_size(
        obd_button,
        78, 28
    );

    lv_obj_align(
        obd_button,
        LV_ALIGN_RIGHT_MID,
        -72, 0
    );

    lv_obj_set_style_bg_color(
        obd_button,
        lv_color_hex(0x2563EB),
        0
    );

    lv_obj_set_style_radius(
        obd_button,
        5, 0
    );

    lv_obj_set_style_pad_all(
        obd_button,
        0, 0
    );

    lv_obj_set_style_shadow_width(
        obd_button,
        0, 0
    );

    obd_button_label =
        lv_label_create(obd_button);

    lv_label_set_text(
        obd_button_label,
        "DISCOVER"
    );

    lv_obj_set_style_text_color(
        obd_button_label,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_center(obd_button_label);

    lv_obj_add_event_cb(
        obd_button,
        obd_button_cb,
        LV_EVENT_CLICKED,
        nullptr
    );

    // =========================================
    // Edit dashboard button
    // =========================================

    edit_button = lv_btn_create(header);

    lv_obj_set_size(
        edit_button,
        58, 28
    );

    lv_obj_align(
        edit_button,
        LV_ALIGN_RIGHT_MID,
        -6, 0
    );

    lv_obj_set_style_radius(
        edit_button,
        5,
        0
    );

    lv_obj_set_style_shadow_width(
        edit_button,
        0,
        0
    );

    lv_obj_set_style_bg_color(
        edit_button,
        lv_color_hex(0x334155),
        0
    );

    lv_obj_add_event_cb(
        edit_button,
        edit_button_cb,
        LV_EVENT_CLICKED,
        nullptr
    );

    edit_button_label =
        lv_label_create(edit_button);

    lv_label_set_text(
        edit_button_label,
        "Edit"
    );

    lv_obj_set_style_text_color(
        edit_button_label,
        lv_color_hex(0xFFFFFF),
        0
    );

    lv_obj_center(edit_button_label);


    // =========================================
    // Dashboard host container
    // =========================================

    dashboard_host = lv_obj_create(screen);

    lv_obj_set_size(
        dashboard_host,
        320, 384
    );

    lv_obj_align(
        dashboard_host,
        LV_ALIGN_TOP_MID,
        0, 36
    );

    lv_obj_set_style_bg_color(
        dashboard_host,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_set_style_bg_opa(
        dashboard_host,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_border_width(
        dashboard_host, 0, 0
    );

    lv_obj_set_style_radius(
        dashboard_host, 0, 0
    );

    lv_obj_set_style_pad_all(
        dashboard_host, 0, 0
    );

    // The host stays fixed.
    // Only the active dashboard scrolls.
    lv_obj_clear_flag(
        dashboard_host,
        LV_OBJ_FLAG_SCROLLABLE
    );


    // =========================================
    // Fixed navigation footer
    // =========================================

    lv_obj_t *footer = lv_obj_create(screen);

    lv_obj_set_size(
        footer,
        320, 60
    );

    lv_obj_align(
        footer,
        LV_ALIGN_BOTTOM_MID,
        0, 0
    );

    lv_obj_set_style_bg_color(
        footer,
        lv_color_hex(0x253343),
        0
    );

    lv_obj_set_style_bg_opa(
        footer,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_border_width(
        footer, 0, 0
    );

    lv_obj_set_style_radius(
        footer, 0, 0
    );

    lv_obj_set_style_pad_all(
        footer, 0, 0
    );

    lv_obj_clear_flag(
        footer,
        LV_OBJ_FLAG_SCROLLABLE
    );

   // =========================================
    // Dashboard management navigation
    // =========================================

    dashboard_menu_button = create_nav_button(
        footer,
        "My Dashboards",
        10,
        dashboard_menu_cb
    );

    lv_obj_set_size(
        dashboard_menu_button,
        300, 40
    );

    lv_obj_align(
        dashboard_menu_button,
        LV_ALIGN_CENTER,
        0, 0
    );

    lv_obj_set_style_bg_color(
        dashboard_menu_button,
        lv_color_hex(0x334155),
        0
    );

    // =========================================
    // Edit mode selection information
    // =========================================

    selection_label = lv_label_create(footer);

    lv_label_set_text(
        selection_label,
        "Tap a widget to select"
    );

    lv_obj_set_width(
        selection_label,
        300
    );

    lv_label_set_long_mode(
        selection_label,
        LV_LABEL_LONG_DOT
    );

    lv_obj_set_style_text_align(
        selection_label,
        LV_TEXT_ALIGN_CENTER,
        0
    );

    lv_obj_set_style_text_color(
        selection_label,
        lv_color_hex(0x7DD3FC),
        0
    );

    lv_obj_align(
        selection_label,
        LV_ALIGN_TOP_MID,
        0, 2
    );

    // Hidden during normal viewing
    lv_obj_add_flag(
        selection_label,
        LV_OBJ_FLAG_HIDDEN
    );

    // =============================================
    // Dashboard editing tools
    // =============================================

    auto create_editor_button =
        [footer](
            const char *text,
            lv_coord_t x,
            lv_event_cb_t callback
        ) -> lv_obj_t *
    {
        lv_obj_t *button =
            create_nav_button(
                footer,
                text,
                x,
                callback
            );

        lv_obj_set_size(
            button,
            50, 36
        );

        lv_obj_align(
            button,
            LV_ALIGN_TOP_LEFT,
            x, 20
        );

        lv_obj_set_style_pad_all(
            button,
            0, 0
        );

        return button;
    };


    // =============================================
    // Editor tools
    // =============================================

    // Select
    select_tool_button = create_editor_button(
        "Select",
        3,
        select_tool_cb
    );

    // Move
    move_tool_button = create_editor_button(
        "Move",
        56,
        move_tool_cb
    );

    // Resize
    resize_tool_button = create_editor_button(
        "Resize",
        109,
        resize_tool_cb
    );

    // Add
    add_tool_button = create_editor_button(
        "Add",
        162,
        add_tool_cb
    );

    // Settings
    settings_tool_button = create_editor_button(
        "Setup",
        215,
        settings_tool_cb
    );

    // Delete
    delete_tool_button = create_editor_button(
        "Delete",
        268,
        delete_tool_cb
    );

    lv_obj_set_style_bg_color(
        delete_tool_button,
        lv_color_hex(0x7F1D1D),
        0
    );

    // Initially no widget is selected
    lv_obj_add_state(
        settings_tool_button,
        LV_STATE_DISABLED
    );

    lv_obj_add_state(
        delete_tool_button,
        LV_STATE_DISABLED
    );

    // Initially hidden
    show_editor_tools(false);

    // =========================================
    // Initialize dashboard library
    // =========================================

    dashboard_library_init();


    // =============================================
    // Load configured startup dashboard
    // =============================================

    Dashboard *initial_dashboard =
        dashboard_library_get_startup();

    if (initial_dashboard != nullptr)
    {
        printf(
            "Opening startup dashboard: [%lu] %s\n",
            static_cast<unsigned long>(
                initial_dashboard->id
            ),
            initial_dashboard->name.c_str()
        );

        if (!show_dashboard(*initial_dashboard))
        {
            // Attempt another dashboard if rendering fails
            for (const Dashboard &dashboard :
                dashboard_library_all())
            {
                if (dashboard.id == initial_dashboard->id)
                {
                    continue;
                }

                Dashboard *fallback =
                    dashboard_library_get(dashboard.id);

                if (fallback != nullptr &&
                    show_dashboard(*fallback))
                {
                    printf("Fallback dashboard loaded\n");
                    break;
                }
            }
        }
    }

    // Temporary display performance test mode
    lv_label_set_text(
        obd_button_label,
        "SIM"
    );

    lv_obj_set_style_bg_color(
        obd_button,
        lv_color_hex(0xD97706),
        0
    );

    lv_obj_clear_flag(
        obd_button,
        LV_OBJ_FLAG_CLICKABLE
    );

    // =========================================
    // Start graphical refresh timer
    // =========================================

    lv_timer_create(
        ui_refresh_cb,
        50,
        nullptr
    );
}