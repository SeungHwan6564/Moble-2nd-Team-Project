#pragma once
#include <Arduino.h>

// Integration-only settings. Original main and auxiliary presets are NOT changed.
// 0 = UNSET. Measure each origin separately before entering a nonzero duration.
namespace MainAuxSettings {
// Two-wire normally closed dry contact: D26 to common GND when released.
// HIGH (pressed/disconnected) latches software STOP; power is not cut here.
constexpr uint8_t ESTOP_INPUT_PIN = 26;
static_assert(ESTOP_INPUT_PIN == 26, "Review physical NC emergency-stop input wiring before changes");
// Environment monitoring is independent from product routing and STOP recovery.
// Newly reserved wiring: DHT11 DATA D18, passive piezo buzzer D8.
constexpr uint8_t ENV_DHT_PIN = 18, ENV_BUZZER_PIN = 8;
constexpr bool ENV_BUZZER_ENABLED = true;
constexpr uint32_t ENV_SAMPLE_MS = 2000, ENV_REPORT_MS = 2000, ENV_STALE_MS = 7000;
static_assert(ENV_DHT_PIN == 18 && ENV_BUZZER_PIN == 8,
              "Review environment interrupt pin, wiring and timer allocation before changes");
constexpr uint32_t TRANSFER_TOP_MS = 8000;
constexpr uint32_t TRANSFER_SIDE_MS = 4500;
constexpr uint32_t MAX_TRANSFER_MS = 9000; // User-requested TOP transfer 8000 ms; MAIN max continuous run 10000 ms.
// After the MAIN PWM actually turns on, delay AUX start to give product >=6s on AUX after arrival.
constexpr uint32_t TOP_AUX_START_DELAY_MS = 6000;
constexpr uint32_t SIDE_AUX_START_DELAY_MS = 1000;
constexpr uint32_t MIN_AUX_BEFORE_ARRIVAL_MS = 500;
// New LIVE-only readiness wait; no existing transport/inspection preset changes.
constexpr uint32_t CONTINUOUS_READY_TIMEOUT_MS = 5000;
// S1 arm crosses a fixed optical beam during CAMERA_OK ejection.
// 0=TOP (default near S1), 1=SIDE, 2=OFF. Confirm REASON on hardware before changing.
// Only that sensor's unexpected-edge fault is suppressed during S1 EJECT_OUT/HOLD/HOME/SETTLE.
// NEVER allow another product onto the belt while S1 ejects: beam alone cannot distinguish it.
constexpr uint8_t S1_INTERFERENCE_SENSOR = 0;
static_assert(S1_INTERFERENCE_SENSOR <= 2, "S1 guard sensor must be TOP, SIDE, or OFF");
// Tested bench default sorting: LABEL->LEFT, PIN->END, LENS->RIGHT.
// Explicit MAP commands still override these in RAM until reboot.
constexpr int8_t LABEL_DESTINATION = 0;
constexpr int8_t PIN_DESTINATION = 2;
constexpr int8_t LENS_DESTINATION = 1;
// Confirmed policy: label defects still require LEFT/RIGHT inspection.
// The LABEL destination is fixed at TOP; SIDE adds evidence, not a new route.
constexpr bool DEFAULT_LABEL_DIRECT = false;
static_assert(!DEFAULT_LABEL_DIRECT, "MCP label defects require SIDE inspection");
static_assert(TRANSFER_TOP_MS <= MAX_TRANSFER_MS && TRANSFER_SIDE_MS <= MAX_TRANSFER_MS,
              "Transfer duration exceeds integration limit");
static_assert(TOP_AUX_START_DELAY_MS + MIN_AUX_BEFORE_ARRIVAL_MS < TRANSFER_TOP_MS &&
              SIDE_AUX_START_DELAY_MS + MIN_AUX_BEFORE_ARRIVAL_MS < TRANSFER_SIDE_MS,
              "AUX must turn on before product reaches conveyor");
static_assert(LABEL_DESTINATION >= -1 && LABEL_DESTINATION <= 2 &&
              PIN_DESTINATION >= -1 && PIN_DESTINATION <= 2 &&
              LENS_DESTINATION >= -1 && LENS_DESTINATION <= 2, "Invalid destination");
}
