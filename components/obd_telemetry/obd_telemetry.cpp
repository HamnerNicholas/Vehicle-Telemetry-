#include "obd_telemetry.hpp"

#include "obd_driver.hpp"
#include "can_driver.hpp"
#include "telemetry_manager.hpp"

#include "esp_timer.h"

#include <cstdio>


// =============================================
// Polling configuration
// =============================================

static constexpr int64_t REQUEST_INTERVAL_US =
    100000;

static constexpr uint8_t MAX_SAMPLE_FAILURES = 3;

static constexpr std::size_t MAX_ECUS = 8;

using S = SignalId;


// =============================================
// PID decoding table
// =============================================

struct PidDefinition
{
    uint8_t pid;

    SignalId signal;

    uint8_t data_length;

    uint32_t period_ms;

    float scale;

    float offset;
};


static constexpr PidDefinition pid_table[] =
{
    // PID, Signal, Bytes, Period, Scale, Offset

    // Vehicle health -- special bitmap decoder
    {0x01, S::MIL_STATUS,
        4, 2000, 0, 0},

    // Engine performance
    {0x04, S::ENGINE_LOAD,
        1, 200, 100.0f / 255.0f, 0},

    {0x0C, S::ENGINE_RPM,
        2, 100, 0.25f, 0},

    {0x0D, S::VEHICLE_SPEED,
        1, 100, 0.621371f, 0},

    {0x11, S::THROTTLE,
        1, 200, 100.0f / 255.0f, 0},

    {0x0B, S::MANIFOLD_PRESSURE,
        1, 200, 1, 0},

    {0x0E, S::TIMING_ADVANCE,
        1, 200, 0.5f, -64},

    {0x10, S::MASS_AIR_FLOW,
        2, 200, 0.01f, 0},

    {0x43, S::ABS_ENGINE_LOAD,
        2, 200, 100.0f / 255.0f, 0},

    {0x45, S::RELATIVE_THROTTLE,
        1, 200, 100.0f / 255.0f, 0},

    {0x49, S::ACCEL_PEDAL_D,
        1, 200, 100.0f / 255.0f, 0},

    // Temperatures in Fahrenheit
    {0x05, S::COOLANT_TEMP,
        1, 1000, 1.8f, -40},

    {0x0F, S::INTAKE_TEMP,
        1, 1000, 1.8f, -40},

    {0x46, S::AMBIENT_TEMP,
        1, 2000, 1.8f, -40},

    {0x5C, S::OIL_TEMP,
        1, 1000, 1.8f, -40},

    // Fuel system
    {0x06, S::STFT_B1,
        1, 200, 100.0f / 128.0f, -100},

    {0x07, S::LTFT_B1,
        1, 1000, 100.0f / 128.0f, -100},

    {0x08, S::STFT_B2,
        1, 200, 100.0f / 128.0f, -100},

    {0x09, S::LTFT_B2,
        1, 1000, 100.0f / 128.0f, -100},

    {0x2F, S::FUEL_LEVEL,
        1, 2000, 100.0f / 255.0f, 0},

    {0x52, S::ETHANOL_PERCENT,
        1, 2000, 100.0f / 255.0f, 0},

    // Other measurements
    {0x33, S::BAROMETRIC_PRESSURE,
        1, 2000, 1, 0},

    {0x42, S::BATTERY_VOLTAGE,
        2, 1000, 0.001f, 0},

    {0x1F, S::ENGINE_RUN_TIME,
        2, 2000, 1, 0}
};


static constexpr std::size_t PID_COUNT =
    sizeof(pid_table) /
    sizeof(pid_table[0]);


// =============================================
// ECU capability database
// =============================================

struct EcuCapabilities
{
    bool present = false;

    uint32_t response_id = 0;

    // Eight 32-bit PID ranges:
    // 00, 20, 40, 60, 80, A0, C0, E0
    uint32_t bitmaps[8] = {};

    bool range_known[8] = {};

    // Zero indicates discovery is finished.
    uint8_t next_base = 0;
};


static EcuCapabilities ecus[MAX_ECUS];


// =============================================
// Polling state
// =============================================

struct PollJob
{
    int64_t next_due_us = 0;

    uint8_t failures = 0;
};


static PollJob jobs[PID_COUNT];


// =============================================
// Request tracking
// =============================================

enum class RequestKind : uint8_t
{
    NONE,
    ROOT_DISCOVERY,
    RANGE_DISCOVERY,
    SENSOR
};


static ObdTelemetryState state =
    ObdTelemetryState::IDLE;

static RequestKind pending_kind =
    RequestKind::NONE;

static std::size_t pending_index = 0;

static uint32_t pending_ecu = 0;

static int64_t next_request_us = 0;

static bool root_discovered = false;

static bool partial_discovery = false;

static bool can_started = false;

// =============================================
// Store a supported-PID bitmap
// =============================================

static bool store_bitmap(
    EcuCapabilities &ecu,
    uint8_t base,
    const ObdResponse &response
)
{
    if (response.negative ||
        response.data_length != 4 ||
        (base % 32) != 0)
    {
        return false;
    }

    std::size_t range = base / 32;

    uint32_t bitmap =
        (static_cast<uint32_t>(
            response.data[0]) << 24) |
        (static_cast<uint32_t>(
            response.data[1]) << 16) |
        (static_cast<uint32_t>(
            response.data[2]) << 8) |
         static_cast<uint32_t>(
            response.data[3]);

    ecu.bitmaps[range] = bitmap;

    ecu.range_known[range] = true;

    printf(
        "ECU %03lX | PID %02X | Bitmap %08lX\n",
        static_cast<unsigned long>(
            ecu.response_id),
        static_cast<unsigned>(base),
        static_cast<unsigned long>(bitmap)
    );

    // LSB advertises the next discovery range.
    if ((bitmap & 1U) && base < 0xE0)
    {
        ecu.next_base =
            static_cast<uint8_t>(base + 0x20);
    }
    else
    {
        ecu.next_base = 0;
    }

    return true;
}


// =============================================
// Check whether an ECU supports a PID
// =============================================

bool obd_telemetry_pid_supported(
    uint32_t ecu_id,
    uint8_t pid
)
{
    if (pid == 0 ||
        ecu_id < 0x7E8 ||
        ecu_id > 0x7EF)
    {
        return false;
    }

    const EcuCapabilities &ecu =
        ecus[ecu_id - 0x7E8];

    std::size_t range = (pid - 1) / 32;

    uint8_t bit =
        31 - ((pid - 1) % 32);

    if (!ecu.present ||
        !ecu.range_known[range])
    {
        return false;
    }

    return
        (ecu.bitmaps[range] &
        (uint32_t{1} << bit)) != 0;
}


// =============================================
// Choose an ECU for a given PID
// =============================================

static uint32_t select_ecu(uint8_t pid)
{
    // Prefer the lowest responding ECU address.
    // Typically, 0x7E8 is the engine ECU.
    for (const EcuCapabilities &ecu : ecus)
    {
        if (ecu.present &&
            obd_telemetry_pid_supported(
                ecu.response_id,
                pid))
        {
            return ecu.response_id;
        }
    }

    return 0;
}


static bool matches_signal(
    const PidDefinition &definition,
    SignalId signal
)
{
    if (definition.signal == signal)
    {
        return true;
    }

    // PID 01 publishes both health signals.
    return definition.pid == 0x01 &&
           signal == S::DTC_COUNT;
}


bool obd_telemetry_signal_supported(
    SignalId signal
)
{
    for (const PidDefinition &definition :
         pid_table)
    {
        if (matches_signal(definition, signal) &&
            select_ecu(definition.pid) != 0)
        {
            return true;
        }
    }

    return false;
}


std::size_t obd_telemetry_ecu_count()
{
    std::size_t count = 0;

    for (const EcuCapabilities &ecu : ecus)
    {
        if (ecu.present)
        {
            count++;
        }
    }

    return count;
}


bool obd_telemetry_discovery_partial()
{
    return partial_discovery;
}

// =============================================
// Decode a sensor response
// =============================================

static bool publish_response(
    const PidDefinition &definition,
    const ObdResponse &response
)
{
    if (response.negative ||
        response.pid != definition.pid ||
        response.data_length !=
            definition.data_length)
    {
        return false;
    }

    // =========================================
    // MIL status and DTC count
    // =========================================

    if (definition.pid == 0x01)
    {
        uint8_t a = response.data[0];

        telemetry_manager_set(
            S::MIL_STATUS,
            (a & 0x80) ? 1.0f : 0.0f
        );

        telemetry_manager_set(
            S::DTC_COUNT,
            static_cast<float>(a & 0x7F)
        );

        return true;
    }

    // =========================================
    // Standard linear conversions
    // =========================================

    uint32_t raw = 0;

    for (uint8_t i = 0;
         i < response.data_length;
         i++)
    {
        raw = (raw << 8) |
            response.data[i];
    }

    float value =
        static_cast<float>(raw) *
        definition.scale +
        definition.offset;

    return telemetry_manager_set(
        definition.signal,
        value
    );
}


// =============================================
// Invalidate an unavailable measurement
// =============================================

static void invalidate_sample(
    const PidDefinition &definition
)
{
    telemetry_manager_invalidate(
        definition.signal
    );

    if (definition.pid == 0x01)
    {
        telemetry_manager_invalidate(
            S::DTC_COUNT
        );
    }
}

// =============================================
// Connection lifecycle
// =============================================

static bool stop_requested = false;

static const char *fault_text = "FAULT";


static void shutdown_can()
{
    if (can_started)
    {
        esp_err_t result = can_stop();

        if (result != ESP_OK)
        {
            printf(
                "CAN stop: %s\n",
                esp_err_to_name(result)
            );
        }

        can_started = false;
    }

    pending_kind = RequestKind::NONE;

    telemetry_manager_invalidate_all();
}


static void enter_fault(const char *reason)
{
    fault_text = reason;

    printf("OBD telemetry fault: %s\n", reason);

    shutdown_can();

    state = ObdTelemetryState::FAULT;
}


static bool check_can_health()
{
    twai_status_info_t status = {};

    if (can_get_status(status) != ESP_OK)
    {
        enter_fault("CAN ERR");

        return false;
    }

    if (status.state != TWAI_STATE_RUNNING ||
        status.bus_error_count != 0 ||
        status.tx_failed_count != 0 ||
        status.rx_missed_count != 0 ||
        status.rx_overrun_count != 0)
    {
        printf(
            "CAN health failure:\n"
            "Bus errors: %lu\n"
            "TX failed: %lu\n"
            "TEC: %lu\n"
            "REC: %lu\n",
            static_cast<unsigned long>(
                status.bus_error_count),
            static_cast<unsigned long>(
                status.tx_failed_count),
            static_cast<unsigned long>(
                status.tx_error_counter),
            static_cast<unsigned long>(
                status.rx_error_counter)
        );

        enter_fault("BUS ERR");

        return false;
    }

    return true;
}


// =============================================
// Start vehicle communication
// =============================================

bool obd_telemetry_start()
{
    if (state != ObdTelemetryState::IDLE)
    {
        return false;
    }

    telemetry_manager_invalidate_all();

    esp_err_t result = can_init();

    if (result == ESP_OK)
    {
        result = can_start();
    }

    if (result != ESP_OK)
    {
        printf(
            "CAN initialization failed: %s\n",
            esp_err_to_name(result)
        );

        enter_fault("CAN INIT");

        return false;
    }

    can_started = true;

    state = ObdTelemetryState::DISCOVERING;

    next_request_us =
        esp_timer_get_time() +
        REQUEST_INTERVAL_US;

    printf("Starting vehicle discovery\n");

    return true;
}


// =============================================
// Stop vehicle communication
// =============================================

void obd_telemetry_stop()
{
    if (state != ObdTelemetryState::DISCOVERING &&
        state != ObdTelemetryState::LIVE)
    {
        return;
    }

    // Allow an outstanding transaction to finish,
    // but do not initiate any further requests.
    stop_requested = true;

    telemetry_manager_invalidate_all();
}


ObdTelemetryState obd_telemetry_get_state()
{
    return state;
}


const char *obd_telemetry_get_fault_text()
{
    return fault_text;
}

// =============================================
// Find a positive response from a specific ECU
// =============================================

static const ObdResponse *find_response(
    const ObdResult &result,
    uint32_t ecu_id
)
{
    for (std::size_t i = 0;
         i < result.response_count;
         i++)
    {
        const ObdResponse &response =
            result.responses[i];

        if (response.ecu_id == ecu_id &&
            !response.negative)
        {
            return &response;
        }
    }

    return nullptr;
}


// =============================================
// Process completed discovery and sensor requests
// =============================================

static void process_result(
    const ObdResult &result
)
{
    RequestKind kind = pending_kind;

    pending_kind = RequestKind::NONE;

    if (result.status != ObdStatus::COMPLETE &&
        result.status != ObdStatus::NO_RESPONSE)
    {
        enter_fault("TX FAIL");

        return;
    }

    switch (kind)
    {
        // =====================================
        // Initial functional discovery
        // =====================================

        case RequestKind::ROOT_DISCOVERY:
        {
            for (std::size_t i = 0;
                 i < result.response_count;
                 i++)
            {
                const ObdResponse &response =
                    result.responses[i];

                if (response.ecu_id < 0x7E8 ||
                    response.ecu_id > 0x7EF)
                {
                    continue;
                }

                EcuCapabilities &ecu =
                    ecus[response.ecu_id - 0x7E8];

                ecu.response_id =
                    response.ecu_id;

                if (store_bitmap(
                        ecu, 0x00, response))
                {
                    ecu.present = true;
                }
                else
                {
                    partial_discovery = true;
                }
            }

            root_discovered = true;

            if (obd_telemetry_ecu_count() == 0)
            {
                enter_fault("NO ECU");
            }

            break;
        }

        // =====================================
        // Additional supported PID ranges
        // =====================================

        case RequestKind::RANGE_DISCOVERY:
        {
            EcuCapabilities &ecu =
                ecus[pending_index];

            const ObdResponse *response =
                find_response(
                    result,
                    ecu.response_id
                );

            if (response == nullptr ||
                !store_bitmap(
                    ecu,
                    result.pid,
                    *response))
            {
                // Preserve previously confirmed
                // PIDs, mark this scan incomplete.
                ecu.next_base = 0;

                partial_discovery = true;

                printf(
                    "Incomplete ECU discovery\n"
                );
            }

            break;
        }

        // =====================================
        // Sensor acquisition
        // =====================================

        case RequestKind::SENSOR:
        {
            const PidDefinition &definition =
                pid_table[pending_index];

            PollJob &job = jobs[pending_index];

            const ObdResponse *response =
                find_response(
                    result,
                    pending_ecu
                );

            if (response != nullptr &&
                publish_response(
                    definition,
                    *response))
            {
                job.failures = 0;
            }
            else
            {
                invalidate_sample(definition);

                job.failures++;

                printf(
                    "PID %02X sample unavailable\n",
                    static_cast<unsigned>(
                        definition.pid)
                );

                if (job.failures >=
                    MAX_SAMPLE_FAILURES)
                {
                    enter_fault("NO DATA");

                    return;
                }
            }

            // Back off unsuccessful measurements.
            uint32_t delay_ms =
                job.failures == 0
                    ? definition.period_ms
                    : 2000;

            job.next_due_us =
                esp_timer_get_time() +
                static_cast<int64_t>(
                    delay_ms) * 1000;

            break;
        }

        default:
            break;
    }
}

// =============================================
// Submit a diagnostic transaction
// =============================================

static bool submit_request(
    RequestKind kind,
    uint8_t pid,
    uint32_t request_id,
    std::size_t index = 0
)
{
    if (!obd_driver_request(pid, request_id))
    {
        enter_fault("REQ FAIL");

        return false;
    }

    pending_kind = kind;

    pending_index = index;

    pending_ecu =
        request_id == OBD_FUNCTIONAL_ID
            ? 0
            : request_id + 8;

    next_request_us =
        esp_timer_get_time() +
        REQUEST_INTERVAL_US;

    return true;
}


// =============================================
// Discovery scheduler
// =============================================

static void schedule_discovery()
{
    if (!root_discovered)
    {
        submit_request(
            RequestKind::ROOT_DISCOVERY,
            0x00,
            OBD_FUNCTIONAL_ID
        );

        return;
    }

    // Query additional ranges on individual ECUs.
    for (std::size_t i = 0;
         i < MAX_ECUS;
         i++)
    {
        EcuCapabilities &ecu = ecus[i];

        if (!ecu.present ||
            ecu.next_base == 0)
        {
            continue;
        }

        submit_request(
            RequestKind::RANGE_DISCOVERY,
            ecu.next_base,
            ecu.response_id - 8,
            i
        );

        return;
    }

    // No additional ranges remain.
    state = ObdTelemetryState::LIVE;

    printf(
        "\nVehicle discovery %s\n",
        partial_discovery
            ? "partial"
            : "complete"
    );

    printf(
        "Responding ECUs: %u\n",
        static_cast<unsigned>(
            obd_telemetry_ecu_count())
    );

    for (const PidDefinition &definition :
         pid_table)
    {
        uint32_t ecu_id =
            select_ecu(definition.pid);

        if (ecu_id != 0)
        {
            printf(
                "Available PID %02X at ECU %03lX\n",
                static_cast<unsigned>(
                    definition.pid),
                static_cast<unsigned long>(
                    ecu_id)
            );
        }
    }
}


// =============================================
// Check whether a PID is currently needed
// =============================================

static bool signal_requested(
    const PidDefinition &definition,
    const SignalId *signals,
    std::size_t signal_count
)
{
    for (std::size_t i = 0;
         i < signal_count;
         i++)
    {
        if (matches_signal(
                definition,
                signals[i]))
        {
            return true;
        }
    }

    return false;
}


// =============================================
// Select the next sensor to poll
// =============================================

static void schedule_sensor(
    const SignalId *signals,
    std::size_t signal_count
)
{
    int64_t now = esp_timer_get_time();

    std::size_t selected = PID_COUNT;

    uint32_t selected_ecu = 0;

    for (std::size_t i = 0;
         i < PID_COUNT;
         i++)
    {
        const PidDefinition &definition =
            pid_table[i];

        // Only poll signals required by
        // the active dashboard.
        if (!signal_requested(
                definition,
                signals,
                signal_count))
        {
            continue;
        }

        uint32_t ecu_id =
            select_ecu(definition.pid);

        // Never poll an unconfirmed PID.
        if (ecu_id == 0)
        {
            continue;
        }

        if (jobs[i].next_due_us > now)
        {
            continue;
        }

        // Select the most overdue measurement.
        if (selected == PID_COUNT ||
            jobs[i].next_due_us <
                jobs[selected].next_due_us)
        {
            selected = i;

            selected_ecu = ecu_id;
        }
    }

    if (selected == PID_COUNT)
    {
        return;
    }

    submit_request(
        RequestKind::SENSOR,
        pid_table[selected].pid,
        selected_ecu - 8,
        selected
    );
}


// =============================================
// Main telemetry processing function
// =============================================

void obd_telemetry_poll(
    const SignalId *signals,
    std::size_t signal_count
)
{
    if (state != ObdTelemetryState::DISCOVERING &&
        state != ObdTelemetryState::LIVE)
    {
        return;
    }

    // Sole owner of OBD receive processing.
    obd_driver_poll();

    if (!check_can_health())
    {
        return;
    }

    if (stop_requested)
    {
        if (!obd_driver_busy())
        {
            shutdown_can();

            state = ObdTelemetryState::STOPPED;
        }

        return;
    }

    // Never overlap diagnostic requests.
    if (obd_driver_busy())
    {
        return;
    }

    if (pending_kind != RequestKind::NONE)
    {
        process_result(
            obd_driver_get_result()
        );

        if (state == ObdTelemetryState::FAULT)
        {
            return;
        }
    }

    if (esp_timer_get_time() <
        next_request_us)
    {
        return;
    }

    if (state == ObdTelemetryState::DISCOVERING)
    {
        schedule_discovery();
    }
    else if (state == ObdTelemetryState::LIVE)
    {
        schedule_sensor(
            signals,
            signal_count
        );
    }
}

