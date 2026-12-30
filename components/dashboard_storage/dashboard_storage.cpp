#include "dashboard_storage.hpp"
#include "sd_card.hpp"

#include "cJSON.h"

#include <cstdio>
#include <cmath>
#include <cerrno>
#include <memory>
#include <limits>
#include <utility>

#include "dashboard_library.hpp"
#include "widget_library.hpp"

#include <list>
#include <unistd.h>

// =============================================
// Storage configuration
// =============================================

static constexpr std::size_t MAX_JSON_SIZE =
    64 * 1024;

static constexpr std::size_t MAX_WIDGETS = 64;

static constexpr int DASHBOARD_WIDTH = 320;

static constexpr int MAX_DASHBOARD_HEIGHT = 1200;


// =============================================
// Automatic JSON memory management
// =============================================

using JsonPtr = std::unique_ptr<
    cJSON,
    decltype(&cJSON_Delete)
>;

// =============================================
// Validate an individual dashboard widget
// =============================================

static bool validate_widget(
    const DashboardWidget &widget
)
{
    const Widget &config = widget.config;

    // Validate display name and unit
    if (config.name.find_first_not_of(
            " \t\r\n") == std::string::npos ||
        config.name.size() > 128 ||
        config.unit.size() > 32)
    {
        return false;
    }

    // Validate measurement range
    if (!std::isfinite(config.min_value) ||
        !std::isfinite(config.max_value) ||
        config.max_value <= config.min_value ||
        !std::isfinite(
            config.max_value - config.min_value))
    {
        return false;
    }

    // Validate decimal precision
    if (config.decimal_places >
        WIDGET_MAX_DECIMAL_PLACES)
    {
        return false;
    }

    // Validate RGB colors
    if (config.background_color > 0xFFFFFF ||
        config.accent_color > 0xFFFFFF)
    {
        return false;
    }

    // Validate renderer type and dimensions
    int min_width;
    int min_height;

    switch (config.gauge_type)
    {
        case GaugeType::NUMERIC:
            min_width = 120;
            min_height = 90;
            break;

        case GaugeType::CIRCULAR:
            min_width = 180;
            min_height = 170;
            break;

        case GaugeType::HORIZONTAL_BAR:
            min_width = 140;
            min_height = 110;
            break;

        case GaugeType::VERTICAL_BAR:
            min_width = 140;
            min_height = 150;
            break;

        case GaugeType::LINE_GRAPH:
            min_width = 180;
            min_height = 150;
            break;

        case GaugeType::STATUS:
            min_width = 120;
            min_height = 120;
            break;

        default:
            return false;
    }

    if (widget.width < min_width ||
        widget.height < min_height)
    {
        return false;
    }

    // Validate dashboard boundaries
    if (widget.x + widget.width >
            DASHBOARD_WIDTH ||
        widget.y + widget.height >
            MAX_DASHBOARD_HEIGHT)
    {
        return false;
    }

    return true;
}


// =============================================
// Validate an entire dashboard
// =============================================

static bool validate_dashboard(
    const Dashboard &dashboard
)
{
    if (dashboard.id == INVALID_DASHBOARD_ID ||
        dashboard.name.find_first_not_of(
            " \t\r\n") == std::string::npos ||
        dashboard.name.size() > 40 ||
        dashboard.widgets.size() > MAX_WIDGETS)
    {
        return false;
    }

    for (std::size_t i = 0;
         i < dashboard.widgets.size();
         i++)
    {
        const DashboardWidget &a =
            dashboard.widgets[i];

        if (!validate_widget(a))
        {
            return false;
        }

        // Check for overlapping widgets
        for (std::size_t j = 0; j < i; j++)
        {
            const DashboardWidget &b =
                dashboard.widgets[j];

            bool overlap =
                a.x < b.x + b.width &&
                a.x + a.width > b.x &&
                a.y < b.y + b.height &&
                a.y + a.height > b.y;

            if (overlap)
            {
                return false;
            }
        }
    }

    return true;
}

// =============================================
// Serialize an individual widget
// =============================================

static cJSON *serialize_widget(
    const DashboardWidget &widget
)
{
    JsonPtr object(
        cJSON_CreateObject(),
        cJSON_Delete
    );

    if (!object)
    {
        return nullptr;
    }

    cJSON *obj = object.get();

    const Widget &config = widget.config;

    if (!cJSON_AddStringToObject(
            obj, "name", config.name.c_str()) ||

        !cJSON_AddStringToObject(
            obj, "unit", config.unit.c_str()) ||

        !cJSON_AddNumberToObject(
            obj, "gauge_type",
            static_cast<unsigned>(config.gauge_type)) ||

        !cJSON_AddNumberToObject(
            obj, "signal_id",
            static_cast<unsigned>(config.signal_id)) ||

        !cJSON_AddNumberToObject(
            obj, "background_color",
            config.background_color) ||

        !cJSON_AddNumberToObject(
            obj, "accent_color",
            config.accent_color) ||

        !cJSON_AddNumberToObject(
            obj, "min_value", config.min_value) ||

        !cJSON_AddNumberToObject(
            obj, "max_value", config.max_value) ||

        !cJSON_AddNumberToObject(
            obj, "decimal_places",
            config.decimal_places) ||

        !cJSON_AddNumberToObject(
            obj, "x", widget.x) ||

        !cJSON_AddNumberToObject(
            obj, "y", widget.y) ||

        !cJSON_AddNumberToObject(
            obj, "width", widget.width) ||

        !cJSON_AddNumberToObject(
            obj, "height", widget.height))
    {
        return nullptr;
    }

    return object.release();
}

// =============================================
// Serialize an entire dashboard
// =============================================

bool dashboard_storage_serialize(
    const Dashboard &dashboard,
    std::string &json
)
{
    if (!validate_dashboard(dashboard))
    {
        printf("Invalid dashboard configuration\n");
        return false;
    }

    JsonPtr root(
        cJSON_CreateObject(),
        cJSON_Delete
    );

    if (!root)
    {
        return false;
    }

    if (!cJSON_AddNumberToObject(
            root.get(),
            "schema_version",
            DASHBOARD_SCHEMA_VERSION) ||

        !cJSON_AddNumberToObject(
            root.get(),
            "id",
            dashboard.id) ||

        !cJSON_AddStringToObject(
            root.get(),
            "name",
            dashboard.name.c_str()))
    {
        return false;
    }

    cJSON *widgets = cJSON_AddArrayToObject(
        root.get(),
        "widgets"
    );

    if (widgets == nullptr)
    {
        return false;
    }

    for (const DashboardWidget &widget :
         dashboard.widgets)
    {
        JsonPtr object(
            serialize_widget(widget),
            cJSON_Delete
        );

        if (!object)
        {
            return false;
        }

        if (!cJSON_AddItemToArray(
                widgets,
                object.get()))
        {
            return false;
        }

        // Ownership transfers to the JSON array
        object.release();
    }

    // Generate readable JSON
    std::unique_ptr<char, decltype(&cJSON_free)>
        output(
            cJSON_Print(root.get()),
            cJSON_free
        );

    if (!output)
    {
        return false;
    }

    std::string result(output.get());

    if (result.size() > MAX_JSON_SIZE)
    {
        return false;
    }

    json = std::move(result);

    return true;
}

// =============================================
// Read an unsigned JSON integer
// =============================================

static bool read_uint(
    const cJSON *object,
    const char *key,
    uint32_t maximum,
    uint32_t &value
)
{
    const cJSON *item =
        cJSON_GetObjectItemCaseSensitive(
            object, key
        );

    if (!cJSON_IsNumber(item))
    {
        return false;
    }

    double number = item->valuedouble;

    if (!std::isfinite(number) ||
        number < 0.0 ||
        number > maximum ||
        std::floor(number) != number)
    {
        return false;
    }

    value = static_cast<uint32_t>(number);

    return true;
}


// =============================================
// Read a floating-point JSON value
// =============================================

static bool read_float(
    const cJSON *object,
    const char *key,
    float &value
)
{
    const cJSON *item =
        cJSON_GetObjectItemCaseSensitive(
            object, key
        );

    if (!cJSON_IsNumber(item))
    {
        return false;
    }

    double number = item->valuedouble;

    if (!std::isfinite(number) ||
        std::fabs(number) >
            std::numeric_limits<float>::max())
    {
        return false;
    }

    value = static_cast<float>(number);

    return true;
}


// =============================================
// Read a JSON string
// =============================================

static bool read_string(
    const cJSON *object,
    const char *key,
    std::string &value
)
{
    const cJSON *item =
        cJSON_GetObjectItemCaseSensitive(
            object, key
        );

    if (!cJSON_IsString(item) ||
        item->valuestring == nullptr)
    {
        return false;
    }

    value = item->valuestring;

    return true;
}

// =============================================
// Deserialize an individual widget
// =============================================

static bool deserialize_widget(
    const cJSON *object,
    DashboardWidget &widget
)
{
    if (!cJSON_IsObject(object))
    {
        return false;
    }

    DashboardWidget result{};

    Widget &config = result.config;

    uint32_t gauge_type;
    uint32_t signal_id;
    uint32_t precision;

    uint32_t x;
    uint32_t y;
    uint32_t width;
    uint32_t height;

    if (!read_string(
            object, "name", config.name) ||

        !read_string(
            object, "unit", config.unit) ||

        !read_uint(
            object, "gauge_type",
            255, gauge_type) ||

        !read_uint(
            object, "signal_id",
            65535, signal_id) ||

        !read_uint(
            object, "background_color",
            0xFFFFFF, config.background_color) ||

        !read_uint(
            object, "accent_color",
            0xFFFFFF, config.accent_color) ||

        !read_float(
            object, "min_value",
            config.min_value) ||

        !read_float(
            object, "max_value",
            config.max_value) ||

        !read_uint(
            object, "decimal_places",
            WIDGET_MAX_DECIMAL_PLACES,
            precision) ||

        !read_uint(
            object, "x", 65535, x) ||

        !read_uint(
            object, "y", 65535, y) ||

        !read_uint(
            object, "width", 65535, width) ||

        !read_uint(
            object, "height", 65535, height))
    {
        return false;
    }

    config.gauge_type =
        static_cast<GaugeType>(gauge_type);

    config.signal_id =
        static_cast<SignalId>(signal_id);

    config.decimal_places =
        static_cast<uint8_t>(precision);

    result.x = static_cast<uint16_t>(x);
    result.y = static_cast<uint16_t>(y);

    result.width =
        static_cast<uint16_t>(width);

    result.height =
        static_cast<uint16_t>(height);

    if (!validate_widget(result))
    {
        return false;
    }

    widget = std::move(result);

    return true;
}

// =============================================
// Deserialize an entire dashboard
// =============================================

bool dashboard_storage_deserialize(
    const std::string &json,
    Dashboard &dashboard
)
{
    if (json.empty() ||
        json.size() > MAX_JSON_SIZE ||
        json.find('\0') != std::string::npos)
    {
        return false;
    }

    JsonPtr root(
        cJSON_ParseWithLengthOpts(
            json.c_str(),
            json.size() + 1,
            nullptr,
            true
        ),
        cJSON_Delete
    );

    if (!root ||
        !cJSON_IsObject(root.get()))
    {
        printf("Invalid dashboard JSON\n");
        return false;
    }

    uint32_t schema_version;

    if (!read_uint(
            root.get(),
            "schema_version",
            UINT32_MAX,
            schema_version) ||

        schema_version != DASHBOARD_SCHEMA_VERSION)
    {
        printf("Unsupported dashboard schema\n");
        return false;
    }

    // Build a temporary configuration
    Dashboard result{};

    if (!read_uint(
            root.get(),
            "id",
            UINT32_MAX,
            result.id) ||

        !read_string(
            root.get(),
            "name",
            result.name))
    {
        return false;
    }

    const cJSON *widgets =
        cJSON_GetObjectItemCaseSensitive(
            root.get(),
            "widgets"
        );

    if (!cJSON_IsArray(widgets))
    {
        return false;
    }

    int count = cJSON_GetArraySize(widgets);

    if (count < 0 ||
        static_cast<std::size_t>(count) >
            MAX_WIDGETS)
    {
        return false;
    }

    result.widgets.reserve(count);

    const cJSON *item = nullptr;

    cJSON_ArrayForEach(item, widgets)
    {
        DashboardWidget widget{};

        if (!deserialize_widget(item, widget))
        {
            printf("Invalid stored widget\n");
            return false;
        }

        result.widgets.push_back(
            std::move(widget)
        );
    }

    if (!validate_dashboard(result))
    {
        printf("Stored dashboard rejected\n");
        return false;
    }

    // Only replace output after complete validation
    dashboard = std::move(result);

    return true;
}

// =============================================
// Save dashboard to SD card
// =============================================

bool dashboard_storage_save(
    const Dashboard &dashboard,
    const char *path
)
{
    if (!sd_card_is_mounted() ||
        path == nullptr ||
        path[0] == '\0')
    {
        return false;
    }

    std::string json;

    if (!dashboard_storage_serialize(
            dashboard, json))
    {
        return false;
    }

    FILE *file = std::fopen(path, "wb");

    if (file == nullptr)
    {
        printf(
            "Unable to open dashboard file: %s\n",
            path
        );

        return false;
    }

    std::size_t written = std::fwrite(
        json.data(),
        1,
        json.size(),
        file
    );

    bool success = written == json.size();

    if (std::fflush(file) != 0)
    {
        success = false;
    }

    if (std::fclose(file) != 0)
    {
        success = false;
    }

    if (!success)
    {
        printf("Dashboard write failed\n");
        return false;
    }

    printf(
        "Dashboard saved: %s\n",
        dashboard.name.c_str()
    );

    printf("Path: %s\n", path);

    printf(
        "Bytes written: %u\n",
        static_cast<unsigned>(written)
    );

    return true;
}

// =============================================
// Load dashboard from SD card
// =============================================

bool dashboard_storage_load(
    const char *path,
    Dashboard &dashboard
)
{
    if (!sd_card_is_mounted() ||
        path == nullptr ||
        path[0] == '\0')
    {
        return false;
    }

    FILE *file = std::fopen(path, "rb");

    if (file == nullptr)
    {
        printf(
            "Unable to read dashboard file: %s\n",
            path
        );

        return false;
    }

    // Determine file size
    if (std::fseek(file, 0, SEEK_END) != 0)
    {
        std::fclose(file);
        return false;
    }

    long size = std::ftell(file);

    if (size <= 0 ||
        static_cast<std::size_t>(size) >
            MAX_JSON_SIZE)
    {
        std::fclose(file);

        printf("Invalid dashboard file size\n");

        return false;
    }

    if (std::fseek(file, 0, SEEK_SET) != 0)
    {
        std::fclose(file);
        return false;
    }

    // Allocate file buffer on the heap
    std::string json(
        static_cast<std::size_t>(size),
        '\0'
    );

    std::size_t bytes_read = std::fread(
        json.data(),
        1,
        json.size(),
        file
    );

    bool success =
        bytes_read == json.size() &&
        !std::ferror(file);

    if (std::fclose(file) != 0)
    {
        success = false;
    }

    if (!success)
    {
        printf("Dashboard read failed\n");
        return false;
    }

    if (!dashboard_storage_deserialize(
            json, dashboard))
    {
        printf("Dashboard deserialization failed\n");
        return false;
    }

    printf(
        "Dashboard loaded: %s\n",
        dashboard.name.c_str()
    );

    printf(
        "Dashboard ID: %u\n",
        static_cast<unsigned>(dashboard.id)
    );

    printf(
        "Widgets loaded: %u\n",
        static_cast<unsigned>(
            dashboard.widgets.size()
        )
    );

    printf(
        "Bytes read: %u\n",
        static_cast<unsigned>(bytes_read)
    );

    return true;
}

// =============================================
// Dashboard storage verification
// =============================================

bool dashboard_storage_test()
{
    if (!sd_card_is_mounted())
    {
        printf("Dashboard storage unavailable\n");
        return false;
    }

    printf("\n");
    printf("=====================================\n");
    printf("Dashboard storage test\n");
    printf("=====================================\n");

    // Create a temporary test dashboard
    Dashboard original{};

    original.id = 99;
    original.name = "Storage Test";

    // Numeric voltage widget
    original.widgets.push_back(
        {
            {
                "Control Module Voltage",
                "V",
                GaugeType::NUMERIC,
                0x1B2836,
                0xFACC15,
                SignalId::BATTERY_VOLTAGE,
                8.0f,
                16.0f,
                2
            },
            10, 10,
            146, 120
        }
    );

    // Fuel trim line graph
    original.widgets.push_back(
        {
            {
                "Short-Term Fuel Trim B1",
                "%",
                GaugeType::LINE_GRAPH,
                0x1B2836,
                0x4ADE80,
                SignalId::STFT_B1,
                -25.5f,
                25.5f,
                1
            },
            10, 140,
            300, 170
        }
    );

    // =========================================
    // Test serialization
    // =========================================

    std::string original_json;

    if (!dashboard_storage_serialize(
            original,
            original_json))
    {
        printf("JSON serialization: FAIL\n");
        return false;
    }

    printf("JSON serialization: PASS\n");

    printf(
        "Generated JSON:\n%s\n",
        original_json.c_str()
    );

    // =========================================
    // Determine test file path
    // =========================================

    std::string path =
        std::string(sd_card_get_mount_path()) +
        "/dbtest.json";

    FILE *existing =
        std::fopen(path.c_str(), "rb");

    if (existing != nullptr)
    {
        std::fclose(existing);

        printf("Existing dashboard file found\n");
    }
    else
    {
        if (errno != ENOENT)
        {
            printf("Unable to access test file\n");
            return false;
        }

        // Only create the file if it is missing
        if (!dashboard_storage_save(
                original,
                path.c_str()))
        {
            printf("Dashboard write test: FAIL\n");
            return false;
        }

        printf("Dashboard write test: PASS\n");
    }

    // =========================================
    // Test deserialization
    // =========================================

    Dashboard restored{};

    if (!dashboard_storage_load(
            path.c_str(),
            restored))
    {
        printf("Dashboard load test: FAIL\n");
        return false;
    }

    printf("Dashboard load test: PASS\n");

    // =========================================
    // Verify complete round-trip
    // =========================================

    std::string restored_json;

    if (!dashboard_storage_serialize(
            restored,
            restored_json))
    {
        printf("Restored serialization: FAIL\n");
        return false;
    }

    if (original_json != restored_json)
    {
        printf("Dashboard round-trip: FAIL\n");
        return false;
    }

    printf("Dashboard round-trip: PASS\n");

    // Print reconstructed widgets
    for (const DashboardWidget &widget :
         restored.widgets)
    {
        printf(
            "\nRestored widget: %s\n",
            widget.config.name.c_str()
        );

        printf(
            "Signal ID: %u\n",
            static_cast<unsigned>(
                widget.config.signal_id
            )
        );

        printf(
            "Range: %.2f to %.2f\n",
            widget.config.min_value,
            widget.config.max_value
        );

        printf(
            "Decimal places: %u\n",
            static_cast<unsigned>(
                widget.config.decimal_places
            )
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

    printf("\nDashboard storage test: PASS\n");

    return true;
}

// =============================================
// Dashboard catalog configuration
// =============================================

static constexpr uint32_t CATALOG_SCHEMA_VERSION = 1;

static constexpr std::size_t MAX_CATALOG_SIZE =
    64 * 1024;

static constexpr std::size_t MAX_DASHBOARDS = 16;


// =============================================
// Persistent catalog state
// =============================================

struct DashboardCatalog
{
    uint32_t generation = 0;

    DashboardId next_id = 1;

    DashboardId startup_id =
        INVALID_DASHBOARD_ID;

    std::list<Dashboard> dashboards;
};
enum class CatalogResult
{
    MISSING,
    INVALID,
    VALID
};

// -1 indicates no catalog has been saved yet
static int active_catalog_slot = -1;

static uint32_t active_generation = 0;


// =============================================
// Generate catalog filesystem path
// =============================================

static std::string catalog_path(int slot)
{
    return
        std::string(sd_card_get_mount_path()) +
        (slot == 0
            ? "/dashboards_a.json"
            : "/dashboards_b.json");
}

// =============================================
// Check whether a signal is recognized
// =============================================

static bool catalog_signal_known(SignalId signal)
{
    if (signal == SignalId::CVT_RATIO)
    {
        return true;
    }

    for (const Widget &widget : WidgetLibrary::widgets)
    {
        if (widget.signal_id == signal)
        {
            return true;
        }
    }

    return false;
}


// =============================================
// Validate catalog signal definitions
// =============================================

static bool catalog_signals_valid(
    const std::list<Dashboard> &collection
)
{
    for (const Dashboard &dashboard : collection)
    {
        for (const DashboardWidget &widget :
             dashboard.widgets)
        {
            if (!catalog_signal_known(
                    widget.config.signal_id))
            {
                return false;
            }
        }
    }

    return true;
}

// =============================================
// Serialize dashboard catalog
// =============================================

static bool serialize_catalog(
    const std::list<Dashboard> &collection,
    DashboardId next_id,
    DashboardId startup_id,
    uint32_t generation,
    std::string &json
)
{
    if (collection.size() > MAX_DASHBOARDS ||
        generation == 0 ||
        !dashboard_library_validate_collection(
            collection,
            next_id,
            startup_id) ||
        !catalog_signals_valid(collection))
    {
        return false;
    }

    std::string result =
        "{\n"
        "\"schema_version\": " +
        std::to_string(CATALOG_SCHEMA_VERSION) +
        ",\n\"generation\": " +
        std::to_string(generation) +
        ",\n\"next_dashboard_id\": " +
        std::to_string(next_id) +
        ",\n\"startup_dashboard_id\": " +
        std::to_string(startup_id) +
        ",\n\"dashboards\": [\n";
        bool first = true;

    for (const Dashboard &dashboard : collection)
    {
        std::string dashboard_json;

        if (!dashboard_storage_serialize(
                dashboard, dashboard_json))
        {
            return false;
        }

        if (!first)
        {
            result += ",\n";
        }

        result += dashboard_json;

        first = false;

        if (result.size() > MAX_CATALOG_SIZE)
        {
            return false;
        }
    }

    result += "\n]\n}\n";

    if (result.size() > MAX_CATALOG_SIZE)
    {
        return false;
    }

    json = std::move(result);

    return true;
}

// =============================================
// Deserialize dashboard catalog
// =============================================

static bool deserialize_catalog(
    const std::string &json,
    DashboardCatalog &catalog
)
{
    if (json.empty() ||
        json.size() > MAX_CATALOG_SIZE ||
        json.find('\0') != std::string::npos)
    {
        return false;
    }

    JsonPtr root(
        cJSON_ParseWithLengthOpts(
            json.c_str(),
            json.size() + 1,
            nullptr,
            true
        ),
        cJSON_Delete
    );

    if (!root || !cJSON_IsObject(root.get()))
    {
        return false;
    }

    DashboardCatalog result{};

    uint32_t schema_version;

    if (!read_uint(
            root.get(),
            "schema_version",
            UINT32_MAX,
            schema_version) ||

        schema_version != CATALOG_SCHEMA_VERSION ||

        !read_uint(
            root.get(),
            "generation",
            UINT32_MAX,
            result.generation) ||

        result.generation == 0 ||

        !read_uint(
            root.get(),
            "next_dashboard_id",
            UINT32_MAX,
            result.next_id))
    {
        return false;
    }

    const cJSON *array =
        cJSON_GetObjectItemCaseSensitive(
            root.get(),
            "dashboards"
        );

    if (!cJSON_IsArray(array))
    {
        return false;
    }

    int count = cJSON_GetArraySize(array);

    if (count <= 0 ||
        static_cast<std::size_t>(count) >
            MAX_DASHBOARDS)
    {
        return false;
    }

    const cJSON *item = nullptr;

    cJSON_ArrayForEach(item, array)
    {
        std::unique_ptr<
            char,
            decltype(&cJSON_free)
        > dashboard_json(
            cJSON_PrintUnformatted(item),
            cJSON_free
        );

        if (!dashboard_json)
        {
            return false;
        }

        Dashboard dashboard{};

        if (!dashboard_storage_deserialize(
                dashboard_json.get(),
                dashboard))
        {
            return false;
        }

        result.dashboards.push_back(
            std::move(dashboard)
        );
    }

    // =============================================
    // Restore startup dashboard preference
    // =============================================

    const cJSON *startup_item =
        cJSON_GetObjectItemCaseSensitive(
            root.get(),
            "startup_dashboard_id"
        );

    if (startup_item == nullptr)
    {
        // Backward compatibility with older catalogs
        if (result.dashboards.empty())
        {
            return false;
        }

        result.startup_id =
            result.dashboards.front().id;

        printf(
            "Legacy catalog: defaulting startup ID to %lu\n",
            static_cast<unsigned long>(result.startup_id)
        );
    }
    else
    {
        if (!read_uint(
                root.get(),
                "startup_dashboard_id",
                UINT32_MAX,
                result.startup_id))
        {
            return false;
        }
    }


    // =============================================
    // Validate complete catalog
    // =============================================

    if (!dashboard_library_validate_collection(
            result.dashboards,
            result.next_id,
            result.startup_id) ||
        !catalog_signals_valid(result.dashboards))
    {
        return false;
    }

    catalog = std::move(result);

    return true;
}
// =============================================
// Read catalog file contents
// =============================================

static CatalogResult read_catalog_file(
    int slot,
    std::string &json
)
{
    std::string path = catalog_path(slot);

    FILE *file = std::fopen(path.c_str(), "rb");

    if (file == nullptr)
    {
        return errno == ENOENT
            ? CatalogResult::MISSING
            : CatalogResult::INVALID;
    }

    if (std::fseek(file, 0, SEEK_END) != 0)
    {
        std::fclose(file);

        return CatalogResult::INVALID;
    }

    long size = std::ftell(file);

    if (size <= 0 ||
        static_cast<std::size_t>(size) >
            MAX_CATALOG_SIZE)
    {
        std::fclose(file);

        return CatalogResult::INVALID;
    }

    if (std::fseek(file, 0, SEEK_SET) != 0)
    {
        std::fclose(file);

        return CatalogResult::INVALID;
    }

    std::string result(
        static_cast<std::size_t>(size),
        '\0'
    );

    std::size_t bytes_read = std::fread(
        result.data(),
        1,
        result.size(),
        file
    );

    bool success =
        bytes_read == result.size() &&
        !std::ferror(file);

    if (std::fclose(file) != 0)
    {
        success = false;
    }

    if (!success)
    {
        return CatalogResult::INVALID;
    }

    json = std::move(result);

    return CatalogResult::VALID;
}


// =============================================
// Load and validate catalog slot
// =============================================

static CatalogResult load_catalog_slot(
    int slot,
    DashboardCatalog &catalog
)
{
    std::string json;

    CatalogResult status =
        read_catalog_file(slot, json);

    if (status != CatalogResult::VALID)
    {
        return status;
    }

    if (!deserialize_catalog(json, catalog))
    {
        printf("Catalog slot %d rejected\n", slot);

        return CatalogResult::INVALID;
    }

    printf(
        "Catalog slot %d valid: generation %lu\n",
        slot,
        static_cast<unsigned long>(
            catalog.generation
        )
    );

    return CatalogResult::VALID;
}

// =============================================
// Persist dashboard catalog
// =============================================

static bool save_catalog(
    const std::list<Dashboard> &collection,
    DashboardId next_id,
    DashboardId startup_id
)
{
    if (!sd_card_is_mounted() ||
        active_generation == UINT32_MAX)
    {
        return false;
    }

    uint32_t generation = active_generation + 1;

    // Always write to the inactive slot
    int target_slot =
        active_catalog_slot == 0 ? 1 : 0;

    std::string json;

    if (!serialize_catalog(
        collection,
        next_id,
        startup_id,  // NEW
        generation,
        json))
    {
        printf("Catalog serialization failed\n");

        return false;
    }

    std::string path = catalog_path(target_slot);

    FILE *file = std::fopen(path.c_str(), "wb");

    if (file == nullptr)
    {
        printf("Catalog file open failed\n");

        return false;
    }

    std::size_t written = std::fwrite(
        json.data(),
        1,
        json.size(),
        file
    );

    bool success = written == json.size();

    // Flush standard library buffers
    if (std::fflush(file) != 0)
    {
        success = false;
    }

    // Synchronize filesystem data
    if (success && fsync(fileno(file)) != 0)
    {
        success = false;
    }

    if (std::fclose(file) != 0)
    {
        success = false;
    }

    // Verify the newly written file
    if (success)
    {
        std::string verification;

        success =
            read_catalog_file(
                target_slot,
                verification
            ) == CatalogResult::VALID &&
            verification == json;
    }

    if (!success)
    {
        printf("Catalog write verification failed\n");

        // Only remove the failed inactive copy
        if (std::remove(path.c_str()) != 0)
        {
            printf(
                "Warning: inactive catalog cleanup failed\n"
            );
        }

        return false;
    }

    // Commit the new active slot only after verification
    active_catalog_slot = target_slot;

    active_generation = generation;

    printf(
        "Dashboard catalog saved: generation %lu\n",
        static_cast<unsigned long>(active_generation)
    );

    printf("Path: %s\n", path.c_str());

    printf(
        "Dashboards saved: %u\n",
        static_cast<unsigned>(collection.size())
    );

    printf(
        "Bytes written: %u\n",
        static_cast<unsigned>(written)
    );

    printf(
        "Startup dashboard ID: %lu\n",
        static_cast<unsigned long>(startup_id)
    );

    return true;
}

// =============================================
// Initialize persistent dashboard library
// =============================================

bool dashboard_storage_init()
{
    // Disable persistence during initialization
    dashboard_library_set_save_callback(nullptr);

    active_catalog_slot = -1;
    active_generation = 0;

    // Fall back to RAM without an SD card
    if (!sd_card_is_mounted())
    {
        dashboard_library_init();

        printf("Dashboard storage unavailable: RAM mode\n");

        return false;
    }

    DashboardCatalog catalog_a{};
    DashboardCatalog catalog_b{};

    CatalogResult result_a =
        load_catalog_slot(0, catalog_a);

    CatalogResult result_b =
        load_catalog_slot(1, catalog_b);

    bool valid_a =
        result_a == CatalogResult::VALID;

    bool valid_b =
        result_b == CatalogResult::VALID;


    // =========================================
    // Restore the newest valid catalog
    // =========================================

    if (valid_a || valid_b)
    {
        int selected_slot;

        if (valid_a && valid_b)
        {
            selected_slot =
                catalog_a.generation >=
                catalog_b.generation
                    ? 0 : 1;
        }
        else
        {
            selected_slot = valid_a ? 0 : 1;
        }

        DashboardCatalog &selected =
            selected_slot == 0
                ? catalog_a
                : catalog_b;

        if (!dashboard_library_restore(
            std::move(selected.dashboards),
            selected.next_id,
            selected.startup_id))
        {
            dashboard_library_init();

            printf("Dashboard library restore failed\n");

            return false;
        }

        active_catalog_slot = selected_slot;

        active_generation = selected.generation;

        dashboard_library_set_save_callback(
            save_catalog
        );

        printf(
            "Loaded dashboard catalog: generation %lu\n",
            static_cast<unsigned long>(
                active_generation
            )
        );

        return true;
    }


    // =========================================
    // Initialize factory dashboards
    // =========================================

    dashboard_library_init();


    // =========================================
    // First-time storage initialization
    // =========================================

    if (result_a == CatalogResult::MISSING &&
        result_b == CatalogResult::MISSING)
    {
        printf("No saved dashboards found\n");

        dashboard_library_set_save_callback(
            save_catalog
        );

        if (!dashboard_library_save())
        {
            dashboard_library_set_save_callback(
                nullptr
            );

            printf("Initial catalog creation failed\n");

            return false;
        }

        printf("Factory dashboards saved\n");

        return true;
    }


    // =========================================
    // Corrupted or inaccessible storage
    // =========================================

    printf("No valid dashboard catalog found\n");
    printf("Factory dashboards loaded in RAM\n");
    printf("Existing catalog files preserved\n");

    return false;
}

