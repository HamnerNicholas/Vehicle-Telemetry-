#pragma once

#include "dashboard.hpp"
#include "lvgl.h"

#include <cstddef>

#include <vector>
#include "telemetry_types.hpp"

static constexpr std::size_t DASHBOARD_NO_SELECTION =
    static_cast<std::size_t>(-1);

using DashboardSelectionCallback =
    void (*)(std::size_t index);

// Available editing tools
enum class DashboardEditTool
{
    SELECT,
    MOVE,
    RESIZE
};

// Display a dashboard
bool dashboard_manager_show(
    lv_obj_t *parent,
    Dashboard &dashboard
);

// Remove the active dashboard
void dashboard_manager_clear();

// Refresh telemetry
void dashboard_manager_refresh();

// Enable or disable editing
void dashboard_manager_set_edit_mode(
    bool enabled,
    DashboardSelectionCallback callback = nullptr
);

bool dashboard_manager_is_editing();

// Selected widget configuration index
std::size_t dashboard_manager_selected_index();

// Editing tool controls
void dashboard_manager_set_edit_tool(
    DashboardEditTool tool
);

DashboardEditTool dashboard_manager_get_edit_tool();

// Add a widget from an existing configuration
bool dashboard_manager_add_widget(
    const Widget &config
);

// Delete the currently selected widget
bool dashboard_manager_delete_selected();

// Apply new settings to the selected widget
bool dashboard_manager_update_selected(
    const Widget &config
);

const std::vector<SignalId> &
dashboard_manager_active_signals();

