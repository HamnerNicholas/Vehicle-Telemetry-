#pragma once

#include "dashboard.hpp"

#include <list>
#include <string>


// =============================================
// Dashboard library management
// =============================================

void dashboard_library_init();

Dashboard *dashboard_library_create(
    const std::string &name
);

Dashboard *dashboard_library_get(
    DashboardId id
);

bool dashboard_library_rename(
    DashboardId id,
    const std::string &name
);

bool dashboard_library_remove(
    DashboardId id
);

const std::list<Dashboard> &
dashboard_library_all();


// =============================================
// Dashboard persistence
// =============================================

using DashboardSaveCallback = bool (*)(
    const std::list<Dashboard> &dashboards,
    DashboardId next_id,
    DashboardId startup_id
);

void dashboard_library_set_save_callback(
    DashboardSaveCallback callback
);

bool dashboard_library_persistence_enabled();

bool dashboard_library_save();

bool dashboard_library_validate_collection(
    const std::list<Dashboard> &collection,
    DashboardId next_id,
    DashboardId startup_id
);

bool dashboard_library_restore(
    std::list<Dashboard> collection,
    DashboardId next_id,
    DashboardId startup_id
);


// =============================================
// Startup dashboard management
// =============================================

DashboardId dashboard_library_get_startup_id();

Dashboard *dashboard_library_get_startup();

bool dashboard_library_update_properties(
    DashboardId id,
    const std::string &name,
    bool make_startup
);