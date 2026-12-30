#pragma once

#include "dashboard.hpp"

#include <list>
#include <string>

// Initialize default dashboards
void dashboard_library_init();

// Create an empty dashboard
Dashboard *dashboard_library_create(
    const std::string &name
);

// Retrieve a dashboard by ID
Dashboard *dashboard_library_get(
    DashboardId id
);

// Rename a dashboard
bool dashboard_library_rename(
    DashboardId id,
    const std::string &name
);

// Remove a dashboard
bool dashboard_library_remove(
    DashboardId id
);

// Retrieve all dashboard definitions
const std::list<Dashboard> &
dashboard_library_all();