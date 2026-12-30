#include "dashboard_library.hpp"

#include <cstdio>


// =============================================
// Dashboard storage
// =============================================

static std::list<Dashboard> dashboards;

static DashboardId next_dashboard_id = 1;

static constexpr std::size_t MAX_NAME_LENGTH = 40;


// =============================================
// Normalize dashboard names
// =============================================

static std::string normalize_name(
    const std::string &name
)
{
    std::size_t start =
        name.find_first_not_of(" \t\r\n");

    if (start == std::string::npos)
    {
        return "";
    }

    std::size_t end =
        name.find_last_not_of(" \t\r\n");

    return name.substr(start, end - start + 1);
}


// =============================================
// Validate dashboard names
// =============================================

static bool valid_name(
    const std::string &name,
    DashboardId exclude_id = INVALID_DASHBOARD_ID
)
{
    if (name.empty() ||
        name.size() > MAX_NAME_LENGTH)
    {
        return false;
    }

    for (const Dashboard &dashboard : dashboards)
    {
        if (dashboard.id != exclude_id &&
            dashboard.name == name)
        {
            return false;
        }
    }

    return true;
}


// =============================================
// Create dashboard
// =============================================

Dashboard *dashboard_library_create(
    const std::string &name
)
{
    std::string normalized = normalize_name(name);

    if (!valid_name(normalized) ||
        next_dashboard_id == INVALID_DASHBOARD_ID)
    {
        return nullptr;
    }

    dashboards.push_back(
        Dashboard
        {
            normalized,
            {},
            next_dashboard_id++
        }
    );

    Dashboard &dashboard = dashboards.back();

    printf(
        "Dashboard created: [%lu] %s\n",
        static_cast<unsigned long>(dashboard.id),
        dashboard.name.c_str()
    );

    return &dashboard;
}


// =============================================
// Find dashboard
// =============================================

Dashboard *dashboard_library_get(DashboardId id)
{
    for (Dashboard &dashboard : dashboards)
    {
        if (dashboard.id == id)
        {
            return &dashboard;
        }
    }

    return nullptr;
}


// =============================================
// Rename dashboard
// =============================================

bool dashboard_library_rename(
    DashboardId id,
    const std::string &name
)
{
    Dashboard *dashboard =
        dashboard_library_get(id);

    if (dashboard == nullptr)
    {
        return false;
    }

    std::string normalized = normalize_name(name);

    if (!valid_name(normalized, id))
    {
        return false;
    }

    dashboard->name = normalized;

    printf(
        "Dashboard renamed: [%lu] %s\n",
        static_cast<unsigned long>(id),
        dashboard->name.c_str()
    );

    return true;
}


// =============================================
// Remove dashboard
// =============================================

bool dashboard_library_remove(DashboardId id)
{
    // Always retain at least one dashboard
    if (dashboards.size() <= 1)
    {
        return false;
    }

    for (auto it = dashboards.begin();
         it != dashboards.end();
         ++it)
    {
        if (it->id == id)
        {
            printf(
                "Dashboard deleted: [%lu] %s\n",
                static_cast<unsigned long>(id),
                it->name.c_str()
            );

            dashboards.erase(it);

            return true;
        }
    }

    return false;
}


// =============================================
// Retrieve dashboard collection
// =============================================

const std::list<Dashboard> &
dashboard_library_all()
{
    return dashboards;
}


// =============================================
// Initialize default dashboards
// =============================================

void dashboard_library_init()
{
    if (!dashboards.empty())
    {
        return;
    }

    // =========================================
    // Default Performance dashboard
    // =========================================

    Dashboard *performance =
        dashboard_library_create("Performance");

    if (performance != nullptr)
    {
        performance->widgets =
        {
            {
                {
                    "Engine RPM",
                    "RPM",
                    GaugeType::CIRCULAR,
                    0x1B2836,
                    0x38BDF8,
                    SignalId::ENGINE_RPM,
                    0.0f,
                    6500.0f
                },
                10, 10,
                300, 190
            },

            {
                {
                    "Vehicle Speed",
                    "MPH",
                    GaugeType::NUMERIC,
                    0x1B2836,
                    0x38BDF8,
                    SignalId::VEHICLE_SPEED,
                    0.0f,
                    120.0f
                },
                10, 210,
                146, 120
            },

            {
                {
                    "Engine Load",
                    "%",
                    GaugeType::HORIZONTAL_BAR,
                    0x1B2836,
                    0x4ADE80,
                    SignalId::ENGINE_LOAD,
                    0.0f,
                    100.0f
                },
                164, 210,
                146, 120
            },

            {
                {
                    "Engine RPM History",
                    "RPM",
                    GaugeType::LINE_GRAPH,
                    0x1B2836,
                    0x38BDF8,
                    SignalId::ENGINE_RPM,
                    0.0f,
                    6500.0f
                },
                10, 340,
                300, 170
            }
        };
    }

    // =========================================
    // Default Vehicle Health dashboard
    // =========================================

    Dashboard *health =
        dashboard_library_create("Vehicle Health");

    if (health != nullptr)
    {
        health->widgets =
        {
            {
                {
                    "Fuel Level",
                    "%",
                    GaugeType::VERTICAL_BAR,
                    0x1B2836,
                    0x4ADE80,
                    SignalId::FUEL_LEVEL,
                    0.0f,
                    100.0f
                },
                10, 10,
                146, 180
            },

            {
                {
                    "Engine Running",
                    "",
                    GaugeType::STATUS,
                    0x1B2836,
                    0x4ADE80,
                    SignalId::ENGINE_RPM,
                    0.0f,
                    1.0f
                },
                164, 10,
                146, 180
            },

            {
                {
                    "Coolant Temp",
                    "F",
                    GaugeType::NUMERIC,
                    0x1B2836,
                    0xFB923C,
                    SignalId::COOLANT_TEMP,
                    0.0f,
                    260.0f
                },
                10, 200,
                146, 120
            },

            {
                {
                    "CVT Temp",
                    "F",
                    GaugeType::NUMERIC,
                    0x1B2836,
                    0xFACC15,
                    SignalId::CVT_TEMP,
                    0.0f,
                    260.0f
                },
                164, 200,
                146, 120
            }
        };
    }

    printf(
        "Dashboard library initialized: %u dashboards\n",
        static_cast<unsigned>(dashboards.size())
    );
}