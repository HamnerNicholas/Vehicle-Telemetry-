#pragma once

#include "dashboard.hpp"

#include <string>
#include <cstdint>

// =============================================
// Storage schema
// =============================================

static constexpr uint32_t DASHBOARD_SCHEMA_VERSION = 1;


// =============================================
// JSON conversion
// =============================================

bool dashboard_storage_serialize(
    const Dashboard &dashboard,
    std::string &json
);

bool dashboard_storage_deserialize(
    const std::string &json,
    Dashboard &dashboard
);


// =============================================
// File operations
// =============================================

bool dashboard_storage_save(
    const Dashboard &dashboard,
    const char *path
);

bool dashboard_storage_load(
    const char *path,
    Dashboard &dashboard
);


// =============================================
// Storage verification
// =============================================

bool dashboard_storage_test();

// Initialize persistent dashboard library
bool dashboard_storage_init();