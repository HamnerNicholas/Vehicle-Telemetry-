#pragma once

#include "widget.hpp"

#include <cstdint>
#include <string>
#include <vector>

using DashboardId = uint32_t;

static constexpr DashboardId INVALID_DASHBOARD_ID = 0;


struct DashboardWidget
{
    Widget config;

    uint16_t x;
    uint16_t y;

    uint16_t width;
    uint16_t height;
};


struct Dashboard
{
    std::string name;

    std::vector<DashboardWidget> widgets;

    DashboardId id = INVALID_DASHBOARD_ID;
};