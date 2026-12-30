#include "telemetry_simulator.hpp"
#include "telemetry_manager.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include <cmath>
#include <cstdint>


// =============================================
// Simulator configuration
// =============================================

static constexpr uint32_t UPDATE_PERIOD_MS = 50;

static constexpr uint32_t TASK_STACK_SIZE = 4096;

static constexpr UBaseType_t TASK_PRIORITY = 2;


// =============================================
// Simulator state
// =============================================

static TaskHandle_t simulator_task_handle = nullptr;

static SemaphoreHandle_t simulator_stopped = nullptr;


// =============================================
// Generate simulated telemetry
// =============================================

// =============================================
// Generate simulated telemetry
// =============================================

static void publish_sample(uint32_t tick)
{
    float phase =
        static_cast<float>(tick) * 0.08f;

    float slow_phase = phase * 0.1f;
    float fast_phase = phase * 4.0f;

    bool engine_running =
        (tick % 200) >= 15;


    // =========================================
    // Engine performance
    // =========================================

    float rpm =
        2500.0f + 1800.0f * std::sin(phase);

    float speed =
        50.0f + 25.0f * std::sin(phase);

    float load =
        50.0f + 45.0f * std::sin(phase);

    float throttle =
        45.0f + 40.0f * std::sin(phase);

    float maf =
        35.0f + 30.0f * std::sin(phase);

    float map =
        60.0f + 35.0f * std::sin(phase);

    float timing =
        15.0f + 20.0f * std::sin(phase);


    // =========================================
    // Temperatures
    // =========================================

    float coolant_temp =
        192.0f + 16.0f * std::sin(slow_phase);

    float oil_temp =
        205.0f + 20.0f * std::sin(slow_phase);

    float intake_temp =
        80.0f + 15.0f * std::sin(slow_phase);

    float ambient_temp =
        73.0f + 5.0f * std::sin(slow_phase * 0.2f);

    float cvt_temp =
        170.0f + 20.0f * std::sin(slow_phase);


    // =========================================
    // Electrical system
    // =========================================

    float voltage =
        14.2f + 0.4f * std::sin(phase);


    // =========================================
    // Fuel system
    // =========================================

    float fuel =
        100.0f - (tick % 101);

    float stft_b1 =
        8.0f * std::sin(phase);

    float ltft_b1 =
        1.0f + 4.0f * std::sin(slow_phase);

    float o2_sensor_1 =
        0.5f + 0.4f * std::sin(fast_phase);

    float o2_sensor_2 =
        0.65f + 0.1f * std::sin(slow_phase);

    float equivalence_ratio =
        1.0f + 0.03f * std::sin(phase);

    float fuel_rate =
        1.9f + 1.6f * std::sin(phase);


    // =========================================
    // Transmission
    // =========================================

    float cvt_ratio =
        1.5f - std::sin(phase);


    // =========================================
    // Diagnostic indicators
    // =========================================

    // Simulate a fault for 3 seconds
    // during every 20-second cycle

    bool mil_active =
        (tick % 400) >= 340;

    float mil_status =
        mil_active ? 1.0f : 0.0f;

    float dtc_count =
        mil_active ? 2.0f : 0.0f;


    // =========================================
    // Simulated engine-off state
    // =========================================

    if (!engine_running)
    {
        rpm = 0.0f;
        speed = 0.0f;
        load = 0.0f;
        throttle = 0.0f;
        maf = 0.0f;
        timing = 0.0f;
        fuel_rate = 0.0f;

        // Manifold pressure approaches
        // atmospheric pressure
        map = 101.3f;

        // Simulate battery voltage
        // without alternator charging
        voltage = 12.6f;
    }


    // =========================================
    // Publish engine performance
    // =========================================

    telemetry_manager_set(SignalId::ENGINE_RPM, rpm);
    telemetry_manager_set(SignalId::VEHICLE_SPEED, speed);
    telemetry_manager_set(SignalId::ENGINE_LOAD, load);
    telemetry_manager_set(SignalId::THROTTLE, throttle);
    telemetry_manager_set(SignalId::MASS_AIR_FLOW, maf);
    telemetry_manager_set(SignalId::MANIFOLD_PRESSURE, map);
    telemetry_manager_set(SignalId::TIMING_ADVANCE, timing);


    // =========================================
    // Publish temperatures
    // =========================================

    telemetry_manager_set(SignalId::COOLANT_TEMP, coolant_temp);
    telemetry_manager_set(SignalId::OIL_TEMP, oil_temp);
    telemetry_manager_set(SignalId::INTAKE_TEMP, intake_temp);
    telemetry_manager_set(SignalId::AMBIENT_TEMP, ambient_temp);
    telemetry_manager_set(SignalId::CVT_TEMP, cvt_temp);


    // =========================================
    // Publish electrical measurements
    // =========================================

    telemetry_manager_set(SignalId::BATTERY_VOLTAGE, voltage);


    // =========================================
    // Publish fuel measurements
    // =========================================

    telemetry_manager_set(SignalId::FUEL_LEVEL, fuel);
    telemetry_manager_set(SignalId::ENGINE_FUEL_RATE, fuel_rate);

    if (engine_running)
    {
        telemetry_manager_set(SignalId::STFT_B1, stft_b1);
        telemetry_manager_set(SignalId::LTFT_B1, ltft_b1);
        telemetry_manager_set(SignalId::O2_SENSOR_1_VOLTAGE, o2_sensor_1);
        telemetry_manager_set(SignalId::O2_SENSOR_2_VOLTAGE, o2_sensor_2);
        telemetry_manager_set(SignalId::COMMANDED_EQ_RATIO, equivalence_ratio);
        telemetry_manager_set(SignalId::CVT_RATIO, cvt_ratio);
    }
    else
    {
        telemetry_manager_invalidate(SignalId::STFT_B1);
        telemetry_manager_invalidate(SignalId::LTFT_B1);
        telemetry_manager_invalidate(SignalId::O2_SENSOR_1_VOLTAGE);
        telemetry_manager_invalidate(SignalId::O2_SENSOR_2_VOLTAGE);
        telemetry_manager_invalidate(SignalId::COMMANDED_EQ_RATIO);
        telemetry_manager_invalidate(SignalId::CVT_RATIO);
    }


    // =========================================
    // Publish diagnostic indicators
    // =========================================

    telemetry_manager_set(SignalId::MIL_STATUS, mil_status);
    telemetry_manager_set(SignalId::DTC_COUNT, dtc_count);
}


// =============================================
// FreeRTOS simulation task
// =============================================

static void simulator_task(void *)
{
    uint32_t tick = 0;

    while (true)
    {
        publish_sample(tick);

        tick++;

        // Wait for the next update interval
        // or a stop notification
        uint32_t notification = ulTaskNotifyTake(
            pdTRUE,
            pdMS_TO_TICKS(UPDATE_PERIOD_MS)
        );

        if (notification > 0)
        {
            break;
        }
    }

    // Confirm that telemetry generation has stopped
    xSemaphoreGive(simulator_stopped);

    // Delete this task
    vTaskDelete(nullptr);
}


// =============================================
// Start simulation
// =============================================

bool telemetry_simulator_start()
{
    // Prevent duplicate tasks
    if (simulator_task_handle != nullptr)
    {
        return true;
    }

    // Create the synchronization semaphore once
    if (simulator_stopped == nullptr)
    {
        simulator_stopped =
            xSemaphoreCreateBinary();

        if (simulator_stopped == nullptr)
        {
            return false;
        }
    }

    // Create the simulation task
    BaseType_t result = xTaskCreate(
        simulator_task,
        "telemetry_sim",
        TASK_STACK_SIZE,
        nullptr,
        TASK_PRIORITY,
        &simulator_task_handle
    );

    if (result != pdPASS)
    {
        simulator_task_handle = nullptr;

        return false;
    }

    return true;
}


// =============================================
// Stop simulation
// =============================================

void telemetry_simulator_stop()
{
    if (simulator_task_handle == nullptr)
    {
        return;
    }

    // Request a graceful shutdown
    xTaskNotifyGive(simulator_task_handle);

    // Wait until the simulator stops publishing
    xSemaphoreTake(
        simulator_stopped,
        portMAX_DELAY
    );

    simulator_task_handle = nullptr;
}


// =============================================
// Get simulator status
// =============================================

bool telemetry_simulator_is_running()
{
    return simulator_task_handle != nullptr;
}