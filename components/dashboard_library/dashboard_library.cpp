#include "dashboard_library.hpp"

#include <cstdio>

#include <utility>

// =============================================
// Dashboard storage
// =============================================

static std::list<Dashboard> dashboards;

static DashboardId next_dashboard_id = 1;

static DashboardId startup_dashboard_id =
    INVALID_DASHBOARD_ID;

static DashboardSaveCallback save_callback = nullptr;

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
// Configure dashboard persistence
// =============================================

void dashboard_library_set_save_callback(
    DashboardSaveCallback callback
)
{
    save_callback = callback;
}

bool dashboard_library_persistence_enabled()
{
    return save_callback != nullptr;
}


// =============================================
// Save dashboard collection
// =============================================

bool dashboard_library_save()
{
    if (save_callback == nullptr)
    {
        printf("Dashboard changes saved in RAM only\n");

        return true;
    }

    return save_callback(
        dashboards,
        next_dashboard_id,
        startup_dashboard_id
    );
}


// =============================================
// Validate stored dashboard collection
// =============================================

bool dashboard_library_validate_collection(
    const std::list<Dashboard> &collection,
    DashboardId next_id,
    DashboardId startup_id
)
{
    if (collection.empty() ||
        next_id == INVALID_DASHBOARD_ID ||
        startup_id == INVALID_DASHBOARD_ID)
    {
        return false;
    }

    bool startup_found = false;

    for (auto a = collection.begin();
         a != collection.end();
         ++a)
    {
        if (a->id == INVALID_DASHBOARD_ID ||
            a->id >= next_id ||
            a->name.empty() ||
            a->name.size() > MAX_NAME_LENGTH ||
            normalize_name(a->name) != a->name)
        {
            return false;
        }

        if (a->id == startup_id)
        {
            startup_found = true;
        }

        // Check for duplicate IDs and names
        for (auto b = collection.begin();
             b != a;
             ++b)
        {
            if (a->id == b->id ||
                a->name == b->name)
            {
                return false;
            }
        }
    }

    return startup_found;
}


// =============================================
// Restore dashboard collection
// =============================================

bool dashboard_library_restore(
    std::list<Dashboard> collection,
    DashboardId next_id,
    DashboardId startup_id
)
{
    if (!dashboards.empty())
    {
        return false;
    }

    if (!dashboard_library_validate_collection(
            collection,
            next_id,
            startup_id))
    {
        return false;
    }

    dashboards.swap(collection);

    next_dashboard_id = next_id;

    startup_dashboard_id = startup_id;

    printf(
        "Dashboard library restored: %u dashboards\n",
        static_cast<unsigned>(dashboards.size())
    );

    printf(
        "Next dashboard ID: %lu\n",
        static_cast<unsigned long>(next_dashboard_id)
    );

    printf(
        "Startup dashboard ID: %lu\n",
        static_cast<unsigned long>(startup_dashboard_id)
    );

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
        next_dashboard_id == INVALID_DASHBOARD_ID ||
        next_dashboard_id == UINT32_MAX)
    {
        return nullptr;
    }

    DashboardId previous_startup_id =
        startup_dashboard_id;

    dashboards.push_back(
        Dashboard
        {
            normalized,
            {},
            next_dashboard_id++
        }
    );

    // First dashboard becomes the startup dashboard
    if (startup_dashboard_id == INVALID_DASHBOARD_ID)
    {
        startup_dashboard_id = dashboards.back().id;
    }

    if (!dashboard_library_save())
    {
        dashboards.pop_back();

        next_dashboard_id--;

        startup_dashboard_id =
            previous_startup_id;

        printf("Dashboard creation save failed\n");

        return nullptr;
    }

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
// Retrieve startup dashboard
// =============================================

DashboardId dashboard_library_get_startup_id()
{
    return startup_dashboard_id;
}


Dashboard *dashboard_library_get_startup()
{
    Dashboard *dashboard =
        dashboard_library_get(startup_dashboard_id);

    if (dashboard != nullptr)
    {
        return dashboard;
    }

    // Defensive fallback
    if (!dashboards.empty())
    {
        return &dashboards.front();
    }

    return nullptr;
}

// =============================================
// Rename dashboard
// =============================================

// =============================================
// Update dashboard properties
// =============================================

bool dashboard_library_update_properties(
    DashboardId id,
    const std::string &name,
    bool make_startup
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

    DashboardId proposed_startup_id =
        make_startup
            ? id
            : startup_dashboard_id;

    // Avoid unnecessary SD card writes
    if (dashboard->name == normalized &&
        startup_dashboard_id == proposed_startup_id)
    {
        return true;
    }

    // Preserve existing properties
    std::string previous_name = dashboard->name;

    DashboardId previous_startup_id =
        startup_dashboard_id;

    // Apply proposed changes
    dashboard->name = normalized;

    startup_dashboard_id =
        proposed_startup_id;

    // Persist both properties together
    if (!dashboard_library_save())
    {
        dashboard->name.swap(previous_name);

        startup_dashboard_id =
            previous_startup_id;

        printf("Dashboard properties save failed\n");

        return false;
    }

    printf(
        "Dashboard properties updated: [%lu] %s\n",
        static_cast<unsigned long>(id),
        dashboard->name.c_str()
    );

    printf(
        "Startup dashboard ID: %lu\n",
        static_cast<unsigned long>(startup_dashboard_id)
    );

    return true;
}


// =============================================
// Rename dashboard
// =============================================

bool dashboard_library_rename(
    DashboardId id,
    const std::string &name
)
{
    return dashboard_library_update_properties(
        id,
        name,
        false
    );
}


// =============================================
// Remove dashboard
// =============================================

bool dashboard_library_remove(DashboardId id)
{
    if (dashboards.size() <= 1)
    {
        return false;
    }

    for (auto it = dashboards.begin();
         it != dashboards.end();
         ++it)
    {
        if (it->id != id)
        {
            continue;
        }

        DashboardId previous_startup_id =
            startup_dashboard_id;

        auto next = it;
        ++next;

        std::list<Dashboard> removed;

        removed.splice(
            removed.begin(),
            dashboards,
            it
        );

        // Assign another startup dashboard
        // if the existing one was removed
        if (startup_dashboard_id == id)
        {
            startup_dashboard_id =
                dashboards.front().id;
        }

        if (!dashboard_library_save())
        {
            dashboards.splice(
                next,
                removed,
                removed.begin()
            );

            startup_dashboard_id =
                previous_startup_id;

            printf("Dashboard deletion save failed\n");

            return false;
        }

        printf(
            "Dashboard deleted: [%lu] %s\n",
            static_cast<unsigned long>(id),
            removed.front().name.c_str()
        );

        printf(
            "Startup dashboard ID: %lu\n",
            static_cast<unsigned long>(startup_dashboard_id)
        );

        return true;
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