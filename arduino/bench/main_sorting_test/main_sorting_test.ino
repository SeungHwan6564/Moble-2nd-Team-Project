#include <Arduino.h>
#include <Servo.h>
#include <avr/pgmspace.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(__AVR_ATmega2560__)
#error "Select Arduino Mega or Mega 2560 / ATmega2560."
#endif

// ===== USER SETTINGS: edit this block before uploading =====
// 2026-10-20 user-confirmed values for the current main conveyor/servo mounting.
// Loading settings NEVER starts a belt or attaches/moves a servo.
const uint8_t MAIN_IA = 2, MAIN_IB = 3, TOP_PIN = 22, SIDE_PIN = 24;
constexpr uint8_t SERVO_PINS[2] = {12, 13};
const uint8_t AUX_UNUSED_PINS[] = {5, 6, 10}; // Never drive the auxiliary module here.
const uint8_t DEFAULT_PWM = 128, PWM_LIMIT = 192;
const uint32_t DEFAULT_TOP_DELAY_MS = 670;
const uint32_t DEFAULT_SIDE_DELAY_MS = 900;
const uint32_t DEFAULT_SIDE_TO_SERVO2_MS = 2500;
const uint32_t DEFAULT_FILTER_MS = 5;
const uint32_t CLEAR_MS = 100; // Stable HIGH age; rejected raw glitches do not restart it.
constexpr int DEFAULT_HOME_DEG[2] = {180, 0};   // S1 camera / S2 MCP.
constexpr int DEFAULT_EJECT_DEG[2] = {0, 180};
constexpr uint16_t DEFAULT_SPEED_DPS[2] = {220, 220}; // Command slew, not shaft measurement.
constexpr int DEFAULT_MIN_DEG[2] = {0, 0}, DEFAULT_MAX_DEG[2] = {180, 180};
const uint32_t DEFAULT_SENSOR_TIMEOUT_MS = 5000;
const uint32_t DEFAULT_AI_TIMEOUT_MS = 120000; // Time for manual TEST verdict entry.
const uint32_t DEFAULT_SETTLE_MS = 300, DEFAULT_SERVO_HOLD_MS = 300;
const uint32_t DEFAULT_SERVO_SETTLE_MS = 300;
const char DEFAULT_BENCH_SESSION[] = "BENCH_LOCAL"; // Local TEST commands only; not a boot ID.
// Main-to-AUX transfer time is still unmeasured; SET_TRANSFER remains UNSET.
// ===== END USER SETTINGS =====
const int PULSE_MIN_US = 544, PULSE_MAX_US = 2400;
const uint32_t RESTART_GAP_MS = 1000, MAX_RUN_MS = 10000;
const uint32_t LIVE_HEARTBEAT_MS = 5000, SERVO_PHASE_LIMIT_MS = 185000;
const uint16_t LOG_SIZE = 2048, LINE_SIZE = 160;
static_assert(MAIN_IA != MAIN_IB && TOP_PIN != SIDE_PIN &&
              SERVO_PINS[0] != SERVO_PINS[1], "Duplicate pins");
static_assert(DEFAULT_PWM > 0 && DEFAULT_PWM <= PWM_LIMIT, "PWM out of range");
static_assert(DEFAULT_TOP_DELAY_MS <= 5000 && DEFAULT_SIDE_DELAY_MS <= 5000 &&
              DEFAULT_SIDE_TO_SERVO2_MS <= 5000, "Default move time out of range");
static_assert(DEFAULT_FILTER_MS >= 1 && DEFAULT_FILTER_MS <= 100, "Filter out of range");
static_assert(DEFAULT_SENSOR_TIMEOUT_MS >= 100 && DEFAULT_SENSOR_TIMEOUT_MS <= 10000 &&
              DEFAULT_AI_TIMEOUT_MS >= 100 && DEFAULT_AI_TIMEOUT_MS <= 120000, "Timeout out of range");
static_assert(DEFAULT_SETTLE_MS <= 5000 && DEFAULT_SERVO_HOLD_MS <= 5000 &&
              DEFAULT_SERVO_SETTLE_MS <= 5000, "Settle/hold time out of range");
static_assert(DEFAULT_SPEED_DPS[0] <= 360 && DEFAULT_SPEED_DPS[1] <= 360, "Servo slew out of range");
static_assert(DEFAULT_MIN_DEG[0] >= 0 && DEFAULT_MAX_DEG[0] <= 180 && DEFAULT_MIN_DEG[0] < DEFAULT_MAX_DEG[0] &&
              DEFAULT_MIN_DEG[1] >= 0 && DEFAULT_MAX_DEG[1] <= 180 && DEFAULT_MIN_DEG[1] < DEFAULT_MAX_DEG[1], "Servo range invalid");
static_assert(DEFAULT_HOME_DEG[0] >= DEFAULT_MIN_DEG[0] && DEFAULT_HOME_DEG[0] <= DEFAULT_MAX_DEG[0] &&
              DEFAULT_EJECT_DEG[0] >= DEFAULT_MIN_DEG[0] && DEFAULT_EJECT_DEG[0] <= DEFAULT_MAX_DEG[0] &&
              DEFAULT_HOME_DEG[0] != DEFAULT_EJECT_DEG[0], "S1 default angles invalid");
static_assert(DEFAULT_HOME_DEG[1] >= DEFAULT_MIN_DEG[1] && DEFAULT_HOME_DEG[1] <= DEFAULT_MAX_DEG[1] &&
              DEFAULT_EJECT_DEG[1] >= DEFAULT_MIN_DEG[1] && DEFAULT_EJECT_DEG[1] <= DEFAULT_MAX_DEG[1] &&
              DEFAULT_HOME_DEG[1] != DEFAULT_EJECT_DEG[1], "S2 default angles invalid");
static_assert(sizeof(DEFAULT_BENCH_SESSION) > 1 && sizeof(DEFAULT_BENCH_SESSION) <= 17, "Local session length invalid");

enum State : uint8_t {
  IDLE, RESTART_WAIT, SEEK_TOP, TOP_DELAY, TOP_SETTLE, WAIT_TOP_RESULT,
  SEEK_SIDE, SIDE_DELAY, SIDE_SETTLE, WAIT_SIDE_RESULT, MOVE_SERVO2,
  SERVO2_SETTLE, EJECT_OUT, EJECT_HOLD, EJECT_HOME, EJECT_SETTLE,
  WAIT_LABEL_POLICY, WAIT_ROUTE_CHOICE, WAIT_AUX_READY, TRANSFER_AUX,
  WAIT_CLEAR, STOPPED, FAULT, CAL_RESTART_WAIT, CAL_SEEK_SENSOR, CAL_STOP_DELAY, CAL_TIMED_MOVE
#if defined(MAIN_AUX_CONTINUOUS_RUN)
  , RUN_AUX_FINISH_WAIT, RUN_SENSOR_CLEAR_WAIT
#endif
};
enum Product : uint8_t { UNKNOWN_PRODUCT, CAMERA_MODULE, MCP3008 };
enum Verdict : uint8_t { NOT_RUN, PASS, DEFECT, HOLD, NOT_REQUIRED, SKIPPED };
enum Route : uint8_t { NO_ROUTE, CAMERA_OK, MCP_OK, LABEL_ROUTE, PIN_ROUTE, LENS_ROUTE, HOLD_ROUTE };
enum Move : uint8_t { TO_TOP, TO_SIDE, TO_SERVO2, TO_AUX };
enum LabelPolicy : uint8_t { POLICY_UNSET, DIRECT_AUX, INSPECT_SIDE };
enum Timing : uint8_t { T_TOP, T_SIDE, T_MOVE2, T_TRANSFER };
struct Sensor {
  bool rawLow, known, stableLow;
  uint32_t changedAt, edgeAt, confirmedAt, sequence, clearAt;
};
struct Axis {
  Servo servo;
  bool known, moving;
  int32_t output, target; // 1/1000 degree command values.
  int home, eject, minAngle, maxAngle;
  uint16_t speed;
  uint32_t lastTick, reachedAt;
};
struct Cycle {
  uint32_t id, request, topEdge, sideEdge;
  Product product;
  Verdict top, left, right;
  Route route;
  uint8_t defects; // 1=label, 2=pin, 4=lens; retain all observed types.
  bool simulated;
};

struct Calibration {
  uint32_t id, baseline, outputOnAt, edgeAt, confirmedAt, outputOffAt, delayMs;
  uint8_t target, pwm;
  bool started, detected, finished, returnStopped;
  const char *reason;
};
Sensor sensors[2];
Axis axes[2];
Cycle cycle;
Calibration calibration;
uint32_t nextCalibration = 0;
State state = IDLE;
Move pendingMove = TO_TOP;
LabelPolicy labelPolicy = POLICY_UNSET;
uint32_t timings[4] = {0, 0, 0, 0};
bool timingSet[4] = {false, false, false, false};
uint8_t pwm = DEFAULT_PWM, motorOutput = 0, ejectAxis = 0;
uint32_t filterMs = DEFAULT_FILTER_MS, sensorTimeoutMs = DEFAULT_SENSOR_TIMEOUT_MS, resultTimeoutMs = DEFAULT_AI_TIMEOUT_MS;
uint32_t settleMs = DEFAULT_SETTLE_MS, servoHoldMs = DEFAULT_SERVO_HOLD_MS, servoSettleMs = DEFAULT_SERVO_SETTLE_MS;
uint32_t stateAt = 0, motorAt = 0, motorOffAt = 0, edgeBase = 0;
uint32_t topConsumed = 0, sideBaseline = 0, nextCycle = 0, nextRequest = 0;
uint32_t lastHeartbeat = 0;
bool motorHasStopped = false, liveMode = false, heartbeatSeen = false;
bool externalSessionBound = false;
char session[17] = "";
char inputLine[LINE_SIZE];
uint8_t inputLength = 0;
bool discardLine = false;
uint32_t lastInputAt = 0;
char logBuffer[LOG_SIZE];
uint16_t logHead = 0, logTail = 0;
uint32_t droppedLogs = 0;
const char *lastReason = "BOOT";

void loadDefaultConfiguration() {
  timings[T_TOP] = DEFAULT_TOP_DELAY_MS; timingSet[T_TOP] = true;
  timings[T_SIDE] = DEFAULT_SIDE_DELAY_MS; timingSet[T_SIDE] = true;
  timings[T_MOVE2] = DEFAULT_SIDE_TO_SERVO2_MS; timingSet[T_MOVE2] = true;
  timings[T_TRANSFER] = 0; timingSet[T_TRANSFER] = false;
  pwm = DEFAULT_PWM; filterMs = DEFAULT_FILTER_MS;
  sensorTimeoutMs = DEFAULT_SENSOR_TIMEOUT_MS; resultTimeoutMs = DEFAULT_AI_TIMEOUT_MS;
  settleMs = DEFAULT_SETTLE_MS; servoHoldMs = DEFAULT_SERVO_HOLD_MS; servoSettleMs = DEFAULT_SERVO_SETTLE_MS;
  strcpy(session, DEFAULT_BENCH_SESSION); externalSessionBound = false;
  for (uint8_t i = 0; i < 2; ++i) {
    axes[i].home = DEFAULT_HOME_DEG[i]; axes[i].eject = DEFAULT_EJECT_DEG[i];
    axes[i].minAngle = DEFAULT_MIN_DEG[i]; axes[i].maxAngle = DEFAULT_MAX_DEG[i];
    axes[i].speed = DEFAULT_SPEED_DPS[i];
  }
}

uint32_t elapsedMs(uint32_t now, uint32_t since) { return now - since; }
void queueLog_P(PGM_P format, ...) {
  char line[192];
  va_list args;
  va_start(args, format);
  const int n = vsnprintf_P(line, sizeof(line), format, args);
  va_end(args);
  const uint16_t used = (logHead + LOG_SIZE - logTail) % LOG_SIZE;
  if (n < 0 || n >= (int)sizeof(line) || (uint16_t)(n + 1) > LOG_SIZE - 1 - used) {
    ++droppedLogs; return;
  }
  for (int i = 0; i < n; ++i) {
    logBuffer[logHead] = line[i]; logHead = (logHead + 1) % LOG_SIZE;
  }
  logBuffer[logHead] = '\n'; logHead = (logHead + 1) % LOG_SIZE;
}
#define LOG(format, ...) queueLog_P(PSTR(format), ##__VA_ARGS__)
void pumpLogs() {
  for (uint8_t n = 0; n < 32 && logTail != logHead; ++n) {
    if (Serial.availableForWrite() <= 0) break;
    Serial.write((uint8_t)logBuffer[logTail]); logTail = (logTail + 1) % LOG_SIZE;
  }
}
const char *stateName() {
  switch (state) {
    case IDLE: return "IDLE"; case RESTART_WAIT: return "RESTART_WAIT";
    case SEEK_TOP: return "WAIT_PRODUCT"; case TOP_DELAY: return "TOP_DELAY";
    case TOP_SETTLE: return "TOP_SETTLE"; case WAIT_TOP_RESULT: return "WAIT_TOP_RESULT";
    case SEEK_SIDE: return "SEEK_SIDE"; case SIDE_DELAY: return "SIDE_DELAY";
    case SIDE_SETTLE: return "SIDE_SETTLE"; case WAIT_SIDE_RESULT: return "WAIT_SIDE_RESULT";
    case MOVE_SERVO2: return "MOVE_SERVO2"; case SERVO2_SETTLE: return "SERVO2_SETTLE";
    case EJECT_OUT: return "EJECT_OUT"; case EJECT_HOLD: return "EJECT_HOLD";
    case EJECT_HOME: return "EJECT_HOME"; case EJECT_SETTLE: return "EJECT_SETTLE";
    case WAIT_LABEL_POLICY: return "WAIT_LABEL_POLICY";
    case WAIT_ROUTE_CHOICE: return "WAIT_ROUTE_CHOICE";
    case WAIT_AUX_READY: return "WAIT_AUX_READY"; case TRANSFER_AUX: return "TRANSFER_AUX";
    case WAIT_CLEAR: return "WAIT_CLEAR"; case STOPPED: return "STOPPED";
    case FAULT: return "FAULT";
    case CAL_RESTART_WAIT: return "CAL_RESTART_WAIT";
    case CAL_SEEK_SENSOR: return "CAL_SEEK_SENSOR";
    case CAL_STOP_DELAY: return "CAL_STOP_DELAY";
    case CAL_TIMED_MOVE: return "CAL_TIMED_MOVE";
#if defined(MAIN_AUX_CONTINUOUS_RUN)
    case RUN_AUX_FINISH_WAIT: return "RUN_AUX_FINISH_WAIT";
    case RUN_SENSOR_CLEAR_WAIT: return "RUN_SENSOR_CLEAR_WAIT";
#endif
    default: return "INVALID";
  }
}

#if defined(MAIN_AUX_S1_BEAM_GUARD)
// Integration-only guard; standalone bench keeps its original fault rules.
uint32_t lastS1IgnoredBeamSequence = 0;
bool s1BeamInterferenceWindow(uint8_t sensorIndex) {
  return sensorIndex == MainAuxSettings::S1_INTERFERENCE_SENSOR &&
         cycle.id && cycle.route == CAMERA_OK && ejectAxis == 0 && !motorOutput &&
         (state == EJECT_OUT || state == EJECT_HOLD || state == EJECT_HOME || state == EJECT_SETTLE);
}
void logS1IgnoredBeam(uint8_t sensorIndex) {
  const uint32_t seq = sensors[sensorIndex].sequence;
  if (lastS1IgnoredBeamSequence != seq) {
    lastS1IgnoredBeamSequence = seq;
    LOG("S1_BEAM_GUARD_IGNORED SENSOR=%s SEQUENCE=%lu STAGE=%s BELT_OFF=1",
        sensorIndex == 0 ? "TOP" : "SIDE", seq, stateName());
  }
}
#else
bool s1BeamInterferenceWindow(uint8_t) { return false; }
#endif

const char *productName() {
  return cycle.product == CAMERA_MODULE ? "CAMERA_MODULE" : cycle.product == MCP3008 ? "MCP3008" : "UNKNOWN";
}
const char *verdictName(Verdict v) {
  switch (v) {
    case PASS: return "PASS"; case DEFECT: return "DEFECT"; case HOLD: return "HOLD";
    case NOT_REQUIRED: return "NOT_REQUIRED"; case SKIPPED: return "SKIPPED";
    default: return "NOT_RUN";
  }
}
const char *routeName() {
  switch (cycle.route) {
    case CAMERA_OK: return "CAMERA_OK"; case MCP_OK: return "MCP_OK";
    case LABEL_ROUTE: return "MCP_LABEL_MISSING"; case PIN_ROUTE: return "MCP_PIN_MISSING";
    case LENS_ROUTE: return "CAM_LENS_MISSING"; case HOLD_ROUTE: return "HOLD";
    default: return "UNSET";
  }
}
bool processActive() { return state != IDLE && state != WAIT_CLEAR && state != STOPPED && state != FAULT; }
bool calibrationActive() { return state == CAL_RESTART_WAIT || state == CAL_SEEK_SENSOR || state == CAL_STOP_DELAY || state == CAL_TIMED_MOVE; }
bool benchEditable() { return !liveMode && !motorOutput && (state == IDLE || state == STOPPED || state == FAULT); }
bool benchMovable() { return !liveMode && !motorOutput && (state == IDLE || state == STOPPED); }
void printCalibration() {
  if (!calibration.id) return;
  LOG("CALIBRATION=%lu SENSOR=%s STARTED=%u DETECTED=%u FINISHED=%u REASON=%s", calibration.id, calibration.target == 0 ? "TOP" : calibration.target == 1 ? "SIDE" : "MOVE2", calibration.started, calibration.detected, calibration.finished, calibration.reason);
  if (calibration.started) LOG("CAL_PWM=%u OUTPUT_ON_AT_MS=%lu SET_DELAY_MS=%lu", calibration.pwm, calibration.outputOnAt, calibration.delayMs);
  if (calibration.detected) {
    const uint32_t end = calibration.finished ? calibration.outputOffAt : millis();
    LOG("CAL_EDGE_AT_MS=%lu CONFIRMED_AT_MS=%lu DETECT_ELAPSED_MS=%lu", calibration.edgeAt, calibration.confirmedAt, elapsedMs(end, calibration.edgeAt));
  }
  if (calibration.finished) LOG("CAL_OUTPUT_OFF_AT_MS=%lu PHYSICAL_STOP=UNMEASURED", calibration.outputOffAt);
}
void enter(State s) {
  state = s; stateAt = millis();
  LOG("STATE=%s SESSION=%s PASSAGE=%lu MOTOR_PWM=%u", stateName(), session, cycle.id, motorOutput);
}
void stopMotor() {
  const bool wasOn = motorOutput != 0;
  motorOutput = 0;
  analogWrite(MAIN_IA, 0); analogWrite(MAIN_IB, 0);
  if (wasOn) { motorOffAt = millis(); motorHasStopped = true; }
}
void freezeAxes(bool release) {
  for (uint8_t i = 0; i < 2; ++i) {
    Axis &a = axes[i]; a.moving = false; a.target = a.output;
    if (release) {
      if (a.servo.attached()) a.servo.detach();
      digitalWrite(SERVO_PINS[i], LOW); a.known = false;
    }
  }
}
void halt(bool fault, const char *reason, bool release = false) {
#if defined(MAIN_AUX_CONTINUOUS_RUN)
  MainAux::continuousCancel();
#endif
  stopMotor(); freezeAxes(release); lastReason = reason;
  if (calibrationActive()) {
    calibration.finished = true; calibration.reason = reason; calibration.outputOffAt = millis();
    printCalibration();
  }
  enter(fault ? FAULT : STOPPED);
  LOG("HALT REASON=%s REQUEST_INVALIDATED=%lu PHYSICAL_STOP=UNMEASURED", reason, cycle.request);
  cycle.request = 0;
  if (release) LOG("SERVO_SIGNAL=OFF holding torque may disappear");
}
void sampleSensor(uint8_t i, uint32_t now) {
  Sensor &s = sensors[i];
  const bool low = digitalRead(i == 0 ? TOP_PIN : SIDE_PIN) == LOW;
  if (s.rawLow != low) { s.rawLow = low; s.changedAt = now; }
  if (elapsedMs(now, s.changedAt) < filterMs) return;
  if (!s.known || s.stableLow != s.rawLow) {
    s.known = true; s.stableLow = s.rawLow;
    if (s.stableLow) { ++s.sequence; s.edgeAt = s.changedAt; s.confirmedAt = now; }
    else s.clearAt = s.changedAt; // Start empty confirmation only on accepted HIGH.
    LOG("SENSOR=%s LOW=%u EDGE_MS=%lu CONFIRMED_MS=%lu", i == 0 ? "TOP" : "SIDE", low, s.changedAt, now);
  }
}
bool clearSensor(uint8_t i) {
  const Sensor &s = sensors[i];
  // Use the same accepted signal as product detection. A raw LOW shorter than
  // filterMs is neither a product event nor a reason to restart empty timing.
  return s.known && !s.stableLow && elapsedMs(millis(), s.clearAt) >= CLEAR_MS;
}
void beginCalibrationOutput() {
  if (calibration.target < 2 && !clearSensor(calibration.target)) { halt(true, "CAL_TARGET_NOT_CLEAR_BEFORE_OUTPUT"); return; }
  if (calibration.target < 2) calibration.baseline = sensors[calibration.target].sequence;
  motorOutput = calibration.pwm;
  analogWrite(MAIN_IA, 0); analogWrite(MAIN_IB, 0); analogWrite(MAIN_IA, motorOutput);
  motorAt = millis(); calibration.outputOnAt = motorAt; calibration.started = true;
  enter(calibration.target == 2 ? CAL_TIMED_MOVE : CAL_SEEK_SENSOR);
  LOG("CALIBRATION_STARTED=%lu SENSOR=%s PWM=%u NO_AUTO_SERVO_NO_AI", calibration.id, calibration.target == 0 ? "TOP" : calibration.target == 1 ? "SIDE" : "MOVE2", motorOutput);
}
void requestCalibration(uint8_t target) {
  if (!benchMovable()) { LOG("ERROR TOP_SIDE STATE=%s MODE=%s: BENCH stops AUTO; RESUME acknowledges a bench fault", stateName(), liveMode ? "LIVE" : "BENCH"); return; }
  if (!timingSet[target]) { LOG("ERROR use SET_%s ms first", target == 0 ? "TOP" : "SIDE"); return; }
  if (axes[0].moving || axes[1].moving) { LOG("ERROR finish or STOP manual servo motion first"); return; }
  if (!clearSensor(target)) { LOG("ERROR TARGET_NOT_CLEAR: remove product from target sensor for 100ms"); return; }
  if (nextCalibration == 0xffffffffUL) { LOG("ERROR CALIBRATION_COUNTER_EXHAUSTED"); return; }
  const bool returnStopped = state == STOPPED || cycle.id != 0;
  calibration = Calibration{}; calibration.returnStopped = returnStopped;
  calibration.id = ++nextCalibration; calibration.target = target;
  calibration.delayMs = timings[target]; calibration.pwm = pwm; calibration.reason = "RUNNING";
  if (motorHasStopped && elapsedMs(millis(), motorOffAt) < RESTART_GAP_MS) enter(CAL_RESTART_WAIT);
  else beginCalibrationOutput();
}
void requestBenchMove2(uint32_t duration) {
  if (!benchMovable()) { LOG("ERROR MOVE2 STATE=%s: use BENCH to cancel AUTO, RESUME for bench fault", stateName()); return; }
  if (axes[0].moving || axes[1].moving) { LOG("ERROR MOVE2: wait for servo command motion to finish"); return; }
  if (nextCalibration == 0xffffffffUL) { LOG("ERROR CALIBRATION_COUNTER_EXHAUSTED"); return; }
  const bool returnStopped = state == STOPPED || cycle.id != 0;
  calibration = Calibration{}; calibration.returnStopped = returnStopped;
  calibration.id = ++nextCalibration; calibration.target = 2; calibration.delayMs = duration;
  calibration.pwm = pwm; calibration.reason = "RUNNING";
  if (!duration) {
    calibration.finished = true; calibration.outputOffAt = millis(); calibration.reason = "ZERO_MOVE_NO_OUTPUT";
    printCalibration(); return;
  }
  if (motorHasStopped && elapsedMs(millis(), motorOffAt) < RESTART_GAP_MS) enter(CAL_RESTART_WAIT);
  else beginCalibrationOutput();
}
void serviceCalibration() {
  const uint32_t now = millis();
  if (state == CAL_RESTART_WAIT) {
    if (motorOutput) { halt(true, "CAL_QUEUED_OUTPUT_MISMATCH"); return; }
    if (calibration.target < 2 && !clearSensor(calibration.target)) { halt(true, "CAL_TARGET_CHANGED_BEFORE_OUTPUT"); return; }
    if (elapsedMs(now, motorOffAt) >= RESTART_GAP_MS) beginCalibrationOutput();
    return;
  }
  if (!calibration.started || !motorOutput) { halt(true, "CAL_OUTPUT_STATE_MISMATCH"); return; }
  if (elapsedMs(now, motorAt) >= MAX_RUN_MS) { halt(true, "MOTOR_10000MS_LIMIT"); return; }
  if (state == CAL_SEEK_SENSOR) {
    if (elapsedMs(now, motorAt) >= sensorTimeoutMs) { halt(true, "CAL_SENSOR_TIMEOUT"); return; }
    const Sensor &s = sensors[calibration.target];
    if (s.sequence != calibration.baseline) {
      calibration.edgeAt = s.edgeAt; calibration.confirmedAt = s.confirmedAt; calibration.detected = true;
      enter(CAL_STOP_DELAY);
    }
  }
  const bool delayDone = state == CAL_STOP_DELAY && elapsedMs(now, calibration.edgeAt) >= calibration.delayMs;
  const bool moveDone = state == CAL_TIMED_MOVE && elapsedMs(now, calibration.outputOnAt) >= calibration.delayMs;
  if (delayDone || moveDone) {
    stopMotor(); calibration.outputOffAt = millis(); calibration.finished = true;
    calibration.reason = "DONE_OUTPUT_OFF"; lastReason = calibration.reason;
    enter(calibration.returnStopped ? STOPPED : IDLE); printCalibration();
    LOG("BENCH_OUTPUT_OFF: S1/S2 may be adjusted with product still on sensor; no CLEAR/HOME/AI required.");
  }
}
void writeAxis(uint8_t i) {
  Axis &a = axes[i];
  const int pulse = PULSE_MIN_US + (int)(a.output * (PULSE_MAX_US - PULSE_MIN_US) / 180000L);
  a.servo.writeMicroseconds(pulse); // Cache explicit first target before attach.
  if (!a.servo.attached()) a.servo.attach(SERVO_PINS[i], PULSE_MIN_US, PULSE_MAX_US);
}
void moveAxis(uint8_t i, int angle) {
  Axis &a = axes[i]; const bool first = !a.known || !a.servo.attached();
  a.target = (int32_t)angle * 1000; a.lastTick = millis(); a.known = true;
  if (first || a.speed == 0) {
    a.output = a.target; a.moving = false; a.reachedAt = millis(); writeAxis(i);
  } else {
    a.moving = a.output != a.target;
    if (!a.moving) a.reachedAt = millis();
  }
  LOG("S%u TARGET_CMD=%d SPEED_CMD_DPS=%u FIRST_TARGET=%u", i + 1, angle, a.speed, first);
  if (first) LOG("FIRST_TARGET physical start unknown; first movement cannot be speed-limited");
}
void serviceAxes() {
  for (uint8_t i = 0; i < 2; ++i) {
    Axis &a = axes[i]; if (!a.moving) continue;
    uint32_t dt = elapsedMs(millis(), a.lastTick); if (dt < 20) continue;
    a.lastTick = millis(); if (dt > 100) dt = 100;
    const int32_t step = (int32_t)a.speed * dt, distance = a.target - a.output;
    if (distance >= -step && distance <= step) { a.output = a.target; a.moving = false; a.reachedAt = millis(); }
    else a.output += distance > 0 ? step : -step;
    writeAxis(i);
    if (!a.moving) LOG("S%u COMMAND_REACHED PHYSICAL_POSITION=UNMEASURED", i + 1);
  }
}
bool homeReady(uint8_t i) {
  Axis &a = axes[i];
  return a.home >= a.minAngle && a.eject >= a.minAngle && a.home <= a.maxAngle &&
         a.eject <= a.maxAngle && a.home != a.eject && a.known && a.servo.attached() &&
         !a.moving && a.output == (int32_t)a.home * 1000 &&
         elapsedMs(millis(), a.reachedAt) >= servoSettleMs;
}
void beginMove() {
  if (!homeReady(0) || !homeReady(1)) { halt(true, "SERVOS_NOT_HOME"); return; }
  if ((pendingMove == TO_TOP && (!clearSensor(0) || !clearSensor(1))) ||
      (pendingMove == TO_SIDE && !clearSensor(1))) {
    halt(true, "TARGET_SENSOR_NOT_CLEAR_BEFORE_OUTPUT"); return;
  }
  motorOutput = pwm;
  analogWrite(MAIN_IA, 0); analogWrite(MAIN_IB, 0); analogWrite(MAIN_IA, motorOutput);
  motorAt = millis();
  if (pendingMove == TO_TOP) { topConsumed = sensors[0].sequence; sideBaseline = sensors[1].sequence; enter(SEEK_TOP); LOG("INPUT_ALLOWED=1 one product only"); }
  else if (pendingMove == TO_SIDE) { sideBaseline = sensors[1].sequence; enter(SEEK_SIDE); }
  else if (pendingMove == TO_SERVO2) enter(MOVE_SERVO2);
  else enter(TRANSFER_AUX);
  LOG("MOTOR_OUTPUT_ON_AT_MS=%lu PWM=%u TIMED_MOVE_CLOCK=OUTPUT_ON", motorAt, motorOutput);
}
void requestMove(Move move) {
  pendingMove = move;
  if (move == TO_SERVO2 && timings[T_MOVE2] == 0) { enter(SERVO2_SETTLE); return; }
  if (motorHasStopped && elapsedMs(millis(), motorOffAt) < RESTART_GAP_MS) enter(RESTART_WAIT);
  else beginMove();
}
void finishMain() {
#if defined(MAIN_AUX_CONTINUOUS_RUN)
  if (MainAux::continuousFinishMain()) return;
#endif
  stopMotor(); cycle.request = 0; enter(WAIT_CLEAR);
  LOG("MAIN_SEQUENCE_DONE PASSAGE=%lu ROUTE=%s DEFECT_BITS=%u SIMULATED=%u", cycle.id, routeName(), cycle.defects, cycle.simulated);
  LOG("PHYSICAL_EXIT=UNVERIFIED DB_SAVED=NOT_CONNECTED INPUT_ALLOWED=0; inspect empty path then CLEAR");
}
void ejectProduct(uint8_t i) {
  if (motorOutput || !homeReady(0) || !homeReady(1) ||
      (i == 0 && cycle.route != CAMERA_OK) || (i == 1 && cycle.route != MCP_OK)) {
    halt(true, "EJECT_INTERLOCK"); return;
  }
  ejectAxis = i; moveAxis(i, axes[i].eject); enter(EJECT_OUT);
#if defined(MAIN_AUX_S1_BEAM_GUARD)
  if (i == 0 && MainAuxSettings::S1_INTERFERENCE_SENSOR < 2) {
    lastS1IgnoredBeamSequence = sensors[MainAuxSettings::S1_INTERFERENCE_SENSOR].sequence;
    LOG("S1_BEAM_GUARD_ARMED SENSOR=%s BELT_OFF=1 WINDOW=EJECT_ONLY",
        MainAuxSettings::S1_INTERFERENCE_SENSOR == 0 ? "TOP" : "SIDE");
  }
#endif
}
void waitAux(Route route) {
  stopMotor(); cycle.route = route; cycle.request = 0; enter(WAIT_AUX_READY);
  LOG("AUX_PREPARE SESSION=%s PASSAGE=%lu ROUTE=%s; no AUX outputs in this sketch", session, cycle.id, routeName());
}
void askInspection(bool side) {
  if (nextRequest == 0xffffffffUL) { halt(true, "REQUEST_COUNTER_EXHAUSTED"); return; }
  cycle.request = ++nextRequest;
  if (!cycle.request) { halt(true, "REQUEST_COUNTER_EXHAUSTED"); return; }
  enter(side ? WAIT_SIDE_RESULT : WAIT_TOP_RESULT);
  LOG("INSPECT SESSION=%s PASSAGE=%lu REQUEST=%lu VIEW=%s PRODUCT=%s", session, cycle.id, cycle.request, side ? "SIDE_LEFT_RIGHT" : "TOP", productName());
}
void applyLabelPolicy() {
#if defined(MAIN_AUX_LABEL_SIDE_REQUIRED)
  // A confirmed TOP label defect fixes the route now. SIDE adds all pin evidence.
  cycle.route = LABEL_ROUTE;
  labelPolicy = INSPECT_SIDE;
  requestMove(TO_SIDE);
#else
  if (labelPolicy == POLICY_UNSET) { enter(WAIT_LABEL_POLICY); LOG("POLICY_REQUIRED: LABEL_POLICY DIRECT or SIDE (bench selection, not a team decision)"); }
  else if (labelPolicy == DIRECT_AUX) { cycle.left = cycle.right = SKIPPED; waitAux(LABEL_ROUTE); }
  else requestMove(TO_SIDE);
#endif
}
bool parseVerdict(const char *text, Verdict &v) {
  if (!strcmp(text, "PASS")) v = PASS;
  else if (!strcmp(text, "DEFECT")) v = DEFECT;
  else if (!strcmp(text, "HOLD")) v = HOLD;
  else return false;
  return true;
}
void applyTop(Product product, Verdict verdict, bool simulated) {
  if (state != WAIT_TOP_RESULT || (product == UNKNOWN_PRODUCT && verdict != HOLD)) { LOG("ERROR TOP_RESULT_STATE_OR_PRODUCT"); return; }
  cycle.product = product; cycle.top = verdict; cycle.simulated |= simulated; cycle.request = 0;
  LOG("INSPECTION_ACCEPTED VIEW=TOP PRODUCT=%s RESULT=%s SIMULATED=%u", productName(), verdictName(verdict), simulated);
  if (product == CAMERA_MODULE) cycle.left = cycle.right = NOT_REQUIRED;
  if (verdict == HOLD) { waitAux(HOLD_ROUTE); return; }
  if (product == CAMERA_MODULE) {
    if (verdict == DEFECT) { cycle.defects |= 4; waitAux(LENS_ROUTE); }
    else { cycle.route = CAMERA_OK; ejectProduct(0); }
  } else if (verdict == DEFECT) { cycle.defects |= 1; applyLabelPolicy(); }
  else requestMove(TO_SIDE);
}
void applySide(Verdict left, Verdict right, bool simulated) {
  if (state != WAIT_SIDE_RESULT || cycle.product != MCP3008) { LOG("ERROR SIDE_RESULT_STATE"); return; }
  cycle.left = left; cycle.right = right; cycle.simulated |= simulated; cycle.request = 0;
  if (left == DEFECT || right == DEFECT) cycle.defects |= 2;
  LOG("INSPECTION_ACCEPTED VIEW=SIDE LEFT=%s RIGHT=%s DEFECT_BITS=%u SIMULATED=%u", verdictName(left), verdictName(right), cycle.defects, simulated);
#if defined(MAIN_AUX_LABEL_SIDE_REQUIRED)
  // Do not discard SIDE results or reselect an already fixed LABEL destination.
  if (cycle.defects & 1) { waitAux(LABEL_ROUTE); return; }
#endif
  const bool uncertain = left == HOLD || right == HOLD;
  if ((cycle.defects & 3) == 3 || (uncertain && cycle.defects)) {
    enter(WAIT_ROUTE_CHOICE); LOG("POLICY_REQUIRED: CHOOSE <observed-defect> or HOLD; no automatic priority");
  } else if (uncertain) waitAux(HOLD_ROUTE);
  else if (cycle.defects & 1) waitAux(LABEL_ROUTE);
  else if (cycle.defects & 2) waitAux(PIN_ROUTE);
  else { cycle.route = MCP_OK; requestMove(TO_SERVO2); }
}
void serviceControl() {
  const uint32_t now = millis();
  sampleSensor(0, now); sampleSensor(1, now);
  if (calibrationActive()) { serviceCalibration(); return; }
  if (processActive() && liveMode && (!heartbeatSeen || elapsedMs(now, lastHeartbeat) >= LIVE_HEARTBEAT_MS)) {
    halt(true, "PC_HEARTBEAT_TIMEOUT"); return;
  }
  // A fresh TOP re-entry while a product is active is treated as an extra input.
  // A product placed downstream of TOP cannot be detected with these two sensors.
  if (processActive() && cycle.id && state != SEEK_TOP && sensors[0].sequence != topConsumed) {
    if (s1BeamInterferenceWindow(0)) {
#if defined(MAIN_AUX_S1_BEAM_GUARD)
      logS1IgnoredBeam(0);
#endif
    } else {
#if defined(MAIN_AUX_CONTINUOUS_RUN)
      halt(true, state == RUN_AUX_FINISH_WAIT ? "UNEXPECTED_TOP_REENTRY_DURING_AUX" : "UNEXPECTED_TOP_REENTRY");
#else
      halt(true, "UNEXPECTED_TOP_REENTRY");
#endif
      return;
    }
  }
  const bool sideTooEarly = state == SEEK_TOP || state == TOP_DELAY || state == TOP_SETTLE ||
                            state == WAIT_TOP_RESULT ||
                            ((state == EJECT_OUT || state == EJECT_HOLD || state == EJECT_HOME || state == EJECT_SETTLE) && ejectAxis == 0);
  if (processActive() && sideTooEarly && sensors[1].sequence != sideBaseline) {
    if (s1BeamInterferenceWindow(1)) {
#if defined(MAIN_AUX_S1_BEAM_GUARD)
      logS1IgnoredBeam(1);
#endif
    } else { halt(true, "UNEXPECTED_SIDE_BEFORE_SIDE_MOVE"); return; }
  }
#if defined(MAIN_AUX_CONTINUOUS_RUN)
  if (motorOutput && !MainAux::continuousEmptyMotion() && MainAux::continuousMotionAge(now) >= MAX_RUN_MS) {
    halt(true, "MOTOR_10000MS_LIMIT"); return;
  }
#else
  if (motorOutput && elapsedMs(now, motorAt) >= MAX_RUN_MS) { halt(true, "MOTOR_10000MS_LIMIT"); return; }
#endif
  const bool expectsMotor = state == SEEK_TOP || state == TOP_DELAY || state == SEEK_SIDE ||
                            state == SIDE_DELAY || state == MOVE_SERVO2 || state == TRANSFER_AUX
#if defined(MAIN_AUX_CONTINUOUS_RUN)
                            || MainAux::continuousKeepsMainOn()
#endif
                            ;
  if ((motorOutput != 0) != expectsMotor) { halt(true, "MOTOR_STATE_MISMATCH"); return; }
  if (state == IDLE || state == STOPPED || state == FAULT || state == WAIT_CLEAR) return;
  serviceAxes();
#if defined(MAIN_AUX_CONTINUOUS_RUN)
  if (state == RUN_AUX_FINISH_WAIT || state == RUN_SENSOR_CLEAR_WAIT) return;
#endif
  if (state == RESTART_WAIT) {
    if (elapsedMs(now, motorOffAt) >= RESTART_GAP_MS) beginMove();
    return;
  }
  if (state == SEEK_TOP || state == SEEK_SIDE) {
    if (
#if defined(MAIN_AUX_CONTINUOUS_RUN)
        !MainAux::continuousWaitingForInput() &&
#endif
        elapsedMs(now, motorAt) >= sensorTimeoutMs) { halt(true, "SENSOR_TIMEOUT"); return; }
    const bool top = state == SEEK_TOP; const Sensor &s = sensors[top ? 0 : 1];
    if (s.sequence != (top ? topConsumed : sideBaseline)) {
      edgeBase = s.edgeAt;
      if (top) {
        if (nextCycle == 0xffffffffUL) { halt(true, "PASSAGE_COUNTER_EXHAUSTED"); return; }
        cycle.id = ++nextCycle;
        if (!cycle.id) { halt(true, "PASSAGE_COUNTER_EXHAUSTED"); return; }
        topConsumed = s.sequence; cycle.topEdge = s.edgeAt;
        LOG("PASSAGE_STARTED SESSION=%s PASSAGE=%lu INPUT_ALLOWED=0", session, cycle.id);
      } else cycle.sideEdge = s.edgeAt;
      enter(top ? TOP_DELAY : SIDE_DELAY);
      LOG("DETECT=%s EDGE_AT_MS=%lu CONFIRMED_AT_MS=%lu SET_DELAY_MS=%lu", top ? "TOP" : "SIDE", s.edgeAt, s.confirmedAt, timings[top ? T_TOP : T_SIDE]);
    }
    if (state == SEEK_TOP || state == SEEK_SIDE) return;
  }
  if (state == TOP_DELAY || state == SIDE_DELAY) {
    const bool top = state == TOP_DELAY;
    if (elapsedMs(now, edgeBase) >= timings[top ? T_TOP : T_SIDE]) {
      stopMotor();
      LOG("DELAY_OUTPUT_OFF=%s AT_MS=%lu DETECT_ELAPSED_MS=%lu PHYSICAL_STOP=UNMEASURED", top ? "TOP" : "SIDE", millis(), elapsedMs(millis(), edgeBase));
      enter(top ? TOP_SETTLE : SIDE_SETTLE);
    }
  } else if (state == TOP_SETTLE || state == SIDE_SETTLE) {
    if (elapsedMs(now, stateAt) >= settleMs) askInspection(state == SIDE_SETTLE);
  } else if (state == WAIT_TOP_RESULT || state == WAIT_SIDE_RESULT) {
    if (elapsedMs(now, stateAt) >= resultTimeoutMs) halt(true, "INSPECTION_TIMEOUT");
  } else if (state == MOVE_SERVO2 || state == TRANSFER_AUX) {
    if (elapsedMs(now, motorAt) >= timings[state == MOVE_SERVO2 ? T_MOVE2 : T_TRANSFER]) {
      const bool toServo = state == MOVE_SERVO2;
#if defined(MAIN_AUX_CONTINUOUS_RUN)
      if (!toServo && MainAux::continuousFinishMain()) return;
#endif
      stopMotor(); LOG("TIMED_MOVE_OUTPUT_OFF AT_MS=%lu RUN_MS=%lu POSITION=TIME_ESTIMATE", millis(), elapsedMs(millis(), motorAt));
      if (toServo) enter(SERVO2_SETTLE); else finishMain();
    }
  } else if (state == SERVO2_SETTLE) {
    if (elapsedMs(now, stateAt) >= settleMs) ejectProduct(1);
  } else if (state == EJECT_OUT || state == EJECT_HOME) {
    if (elapsedMs(now, stateAt) >= SERVO_PHASE_LIMIT_MS) { halt(true, "SERVO_COMMAND_TIMEOUT"); return; }
    Axis &a = axes[ejectAxis];
    if (!a.moving) {
      if (state == EJECT_HOME) enter(EJECT_SETTLE);
      else if (elapsedMs(now, a.reachedAt) >= servoSettleMs) enter(EJECT_HOLD);
    }
  } else if (state == EJECT_HOLD) {
    if (elapsedMs(now, stateAt) >= servoHoldMs) { moveAxis(ejectAxis, axes[ejectAxis].home); enter(EJECT_HOME); }
  } else if (state == EJECT_SETTLE) {
    if (elapsedMs(now, stateAt) >= servoSettleMs) finishMain();
  } else if (state == WAIT_AUX_READY || state == WAIT_LABEL_POLICY || state == WAIT_ROUTE_CHOICE) {
    if (elapsedMs(now, stateAt) >= resultTimeoutMs) halt(true, "READY_OR_POLICY_TIMEOUT");
  } else halt(true, "INVALID_STATE");
}

bool number(const char *s, uint32_t maxValue, uint32_t &v) {
  if (!s || !*s) return false;
  v = 0;
  for (; *s; ++s) {
    if (*s < '0' || *s > '9') return false;
    const uint8_t d = *s - '0';
    if (v > maxValue / 10 || (v == maxValue / 10 && d > maxValue % 10)) return false;
    v = v * 10 + d;
  }
  return true;
}
bool canConfigure() { return state == IDLE; }
void badInput(const char *reason) {
  if (processActive()) halt(true, reason);
  else LOG("ERROR %s", reason);
}
void printStatus() {
  LOG("STATUS STATE=%s MODE=%s SESSION=%s PASSAGE=%lu REQUEST=%lu", stateName(), liveMode ? "LIVE" : "BENCH", session[0] ? session : "UNSET", cycle.id, cycle.request);
  LOG("MAIN_PWM=%u PWM_SETTING=%u INPUT_ALLOWED=%u REASON=%s LOG_DROPPED=%lu", motorOutput, pwm, state == SEEK_TOP, lastReason, droppedLogs);
  const char *keys[] = {"SET_TOP", "SET_SIDE", "SET_MOVE2", "SET_TRANSFER"};
  for (uint8_t i = 0; i < 4; ++i) {
    if (timingSet[i]) LOG("%s=%lu ms", keys[i], timings[i]); else LOG("%s=UNSET", keys[i]);
  }
  LOG("PRODUCT=%s TOP=%s LEFT=%s RIGHT=%s ROUTE=%s DEFECT_BITS=%u SIMULATED=%u", productName(), verdictName(cycle.top), verdictName(cycle.left), verdictName(cycle.right), routeName(), cycle.defects, cycle.simulated);
  LOG("SETTLE=%lu SERVO_HOLD=%lu SERVO_SETTLE=%lu FILTER=%lu SENSOR_TIMEOUT=%lu AI_TIMEOUT=%lu", settleMs, servoHoldMs, servoSettleMs, filterMs, sensorTimeoutMs, resultTimeoutMs);
  for (uint8_t i = 0; i < 2; ++i) {
    Axis &a = axes[i];
    LOG("S%u PIN=%u SIGNAL=%u KNOWN=%u TARGET_CMD=%d OUTPUT_CMD=%d MOVING=%u", i + 1, SERVO_PINS[i], a.servo.attached(), a.known, (int)(a.target / 1000), (int)(a.output / 1000), a.moving);
    LOG("S%u HOME=%d EJECT=%d RANGE=%d..%d SPEED_CMD_DPS=%u HOME_READY=%u", i + 1, a.home, a.eject, a.minAngle, a.maxAngle, a.speed, homeReady(i));
  }
  LOG("TOP_LOW=%u TOP_CLEAR=%u SIDE_LOW=%u SIDE_CLEAR=%u PHYSICAL_EXIT=UNVERIFIED", sensors[0].rawLow, clearSensor(0), sensors[1].rawLow, clearSensor(1));
  LOG("CLEAR_MS=%lu TOP_FILTERED_LOW=%u TOP_HIGH_MS=%lu SIDE_FILTERED_LOW=%u SIDE_HIGH_MS=%lu", CLEAR_MS, sensors[0].stableLow, sensors[0].known && !sensors[0].stableLow ? elapsedMs(millis(), sensors[0].clearAt) : 0UL, sensors[1].stableLow, sensors[1].known && !sensors[1].stableLow ? elapsedMs(millis(), sensors[1].clearAt) : 0UL);
  printCalibration();
}
void printHelp() {
  LOG("MAIN_SORTING_TEST v1.4 | Filtered CLEAR. HOME1 -> HOME2 -> START. 115200 + Newline.");
  LOG("TOP / SIDE: independent sensor-delay-stop calibration; no SESSION/servo/AI required");
  LOG("MOVE2 ms (0..5000) / MOVE2: manual forward timed jog; sensor may remain covered");
  LOG("BENCH cancels AUTO in place | RESUME acknowledges bench fault; neither moves equipment");
  LOG("SESSION name binds external results/LIVE; fresh 1..16 chars per boot. Local TEST needs none.");
  LOG("SET_TOP / SET_SIDE / SET_MOVE2 ms: 0..5000; boot values are in USER SETTINGS at top");
  LOG("SET_TRANSFER ms: 1..5000, optional until AUX handoff; initially UNSET");
  LOG("SET_PWM 1..192 | SET_SETTLE 0..5000 | SET_TIMEOUT 100..10000 | SET_AI_TIMEOUT 100..120000");
  LOG("SET_FILTER 1..100 | SET_SERVO_HOLD 0..5000 | SET_SERVO_SETTLE 0..5000");
  LOG("SET_HOME1/SET_EJECT1/SET_HOME2/SET_EJECT2 deg override loaded defaults");
  LOG("S1 deg / S1 +1 / S1 -5 (also S2) | HOME1 / HOME2 | V1 0..360 / V2 0..360");
  LOG("RANGE1 min max / RANGE2 min max | START: one automatic main sequence, sensor-triggered passage");
  LOG("TEST CAM_PASS | CAM_LENS_MISSING | MCP_PASS | MCP_LABEL_MISSING | TOP_HOLD");
  LOG("TEST SIDE_PASS | LEFT_PIN_MISSING | RIGHT_PIN_MISSING | SIDE_HOLD | AUX_READY (BENCH only)");
  LOG("TOP_RESULT session passage request CAMERA_MODULE/MCP3008/UNKNOWN PASS/DEFECT/HOLD");
  LOG("SIDE_RESULT session passage request PASS/DEFECT/HOLD PASS/DEFECT/HOLD");
  LOG("INSPECT_ERROR session passage request | AUX_READY session passage route");
  LOG("LABEL_POLICY DIRECT/SIDE (unset by default) | CHOOSE MCP_LABEL_MISSING/MCP_PIN_MISSING/HOLD");
  LOG("STOP or ! cancels ALL main sequence/pending moves; DETACH also releases servo signals");
  LOG("CLEAR: operator acknowledges empty path; requires both sensors clear; NO auto restart");
  LOG("MODE BENCH/LIVE | PING session (LIVE requires <5s interval) | STATUS | HELP");
  LOG("Serial changes are RAM-only; reset reloads USER SETTINGS. Physical stop/exit unmeasured.");
  LOG("No AUX actuation, actual vision, DB or automatic next-product rearming in this bench.");
}
bool matchRequest(char **t) {
  uint32_t passage, request;
  return externalSessionBound && session[0] && !strcmp(t[1], session) && number(t[2], 0xffffffffUL, passage) &&
         number(t[3], 0xffffffffUL, request) && cycle.id && passage == cycle.id &&
         cycle.request && request == cycle.request &&
         (state == WAIT_TOP_RESULT || state == WAIT_SIDE_RESULT);
}
void auxiliaryReady(bool simulated) {
  if (state != WAIT_AUX_READY) { LOG("ERROR NOT_WAITING_FOR_AUX"); return; }
  if (!timingSet[T_TRANSFER]) { LOG("ERROR SET_TRANSFER_UNSET; no movement"); return; }
  cycle.simulated |= simulated;
  LOG("AUX_READY_ACCEPTED SIMULATED=%u: readiness provided by caller, not measured here", simulated);
  requestMove(TO_AUX);
}
void handleLine(char *line) {
  for (char *p = line; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
  char *t[8]; uint8_t count = 0; char *context = NULL;
  char *part = strtok_r(line, " \t", &context);
  while (part && count < 8) { t[count++] = part; part = strtok_r(NULL, " \t", &context); }
  if (!count) return;
  if (part || count > 7) { badInput("TOO_MANY_ARGUMENTS"); return; }
  const char *cmd = t[0];
  if (count == 1 && (!strcmp(cmd, "STOP") || !strcmp(cmd, "DETACH"))) { halt(false, "USER_STOP", !strcmp(cmd, "DETACH")); return; }
  if (count == 1 && !strcmp(cmd, "STATUS")) { printStatus(); return; }
  if (count == 1 && !strcmp(cmd, "HELP")) { printHelp(); return; }
  if (count == 1 && !strcmp(cmd, "BENCH")) {
    liveMode = false; halt(false, "BENCH_MANUAL_TAKEOVER");
    LOG("BENCH_READY: product may stay in place; S1/S2, SET and TOP/SIDE/MOVE2 allowed when stopped"); return;
  }
  if (count == 1 && !strcmp(cmd, "RESUME")) {
    if (liveMode || motorOutput || processActive() || (state != STOPPED && state != FAULT)) { LOG("ERROR RESUME is a stopped BENCH acknowledgment only"); return; }
    cycle.request = 0; lastReason = "BENCH_RETRY_ACK";
    enter(cycle.id ? STOPPED : IDLE);
    LOG("BENCH_RETRY_READY: operator checked product/device; no automatic motion; old AUTO stays aborted"); return;
  }
  if (!strcmp(cmd, "MOVE2") && (count == 1 || count == 2)) {
    if (!benchMovable()) { LOG("ERROR MOVE2: STATE=%s; BENCH cancels AUTO, RESUME acknowledges bench fault", stateName()); return; }
    uint32_t duration;
    if (count == 2) {
      if (!number(t[1], 5000, duration)) { badInput("MOVE2_RANGE"); return; }
    } else {
      if (!timingSet[T_MOVE2]) { LOG("ERROR SET_MOVE2_UNSET: use MOVE2 ms or SET_MOVE2 ms"); return; }
      duration = timings[T_MOVE2];
    }
    if (axes[0].moving || axes[1].moving) { LOG("ERROR MOVE2: wait for servo command motion to finish"); return; }
    if (count == 2) { timings[T_MOVE2] = duration; timingSet[T_MOVE2] = true; }
    requestBenchMove2(duration); return;
  }
  if (count == 1 && (!strcmp(cmd, "TOP") || !strcmp(cmd, "SIDE"))) {
    requestCalibration(!strcmp(cmd, "TOP") ? 0 : 1); return;
  }
  if (count == 2 && !strcmp(cmd, "PING")) {
    if (externalSessionBound && session[0] && !strcmp(t[1], session)) { lastHeartbeat = millis(); heartbeatSeen = true; LOG("PONG SESSION=%s", session); }
    else LOG("ERROR SESSION_MISMATCH");
    return;
  }
  if (count == 1 && !strcmp(cmd, "CLEAR")) {
    if (processActive() || motorOutput || axes[0].moving || axes[1].moving || !clearSensor(0) || !clearSensor(1)) { LOG("ERROR CLEAR_REQUIRES_STOPPED_EMPTY_SENSORS"); return; }
    LOG("OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE=%lu; not an automatic exit sensor", cycle.id);
    cycle = Cycle{}; lastReason = "CLEARED_BY_OPERATOR"; enter(IDLE); return;
  }
  if (count == 1 && !strcmp(cmd, "START")) {
    if (!canConfigure()) { LOG("ERROR BUSY_OR_LATCHED; STOP then empty-path CLEAR if recovering"); return; }
    if (!session[0] || !timingSet[0] || !timingSet[1] || !timingSet[2] || !homeReady(0) || !homeReady(1) || !clearSensor(0) || !clearSensor(1)) {
      LOG("ERROR START_NOT_READY: 0=blocked; 1=ready");
      LOG("READY SESSION=%u TOP_TIME=%u SIDE_TIME=%u MOVE2_TIME=%u S1_HOME=%u S2_HOME=%u TOP_CLEAR=%u SIDE_CLEAR=%u", session[0] != 0, timingSet[0], timingSet[1], timingSet[2], homeReady(0), homeReady(1), clearSensor(0), clearSensor(1));
      return;
    }
    if (nextCycle == 0xffffffffUL || nextRequest == 0xffffffffUL) { LOG("ERROR ID_COUNTER_EXHAUSTED: new SESSION required"); return; }
    if (liveMode && !externalSessionBound) { LOG("ERROR LIVE_REQUIRES_FRESH_SESSION: SESSION name, then PING name"); return; }
    if (liveMode && (!heartbeatSeen || elapsedMs(millis(), lastHeartbeat) >= LIVE_HEARTBEAT_MS)) { LOG("ERROR LIVE_REQUIRES_FRESH_PING"); return; }
    cycle = Cycle{}; lastReason = "RUNNING"; requestMove(TO_TOP); return;
  }
  if (count == 2 && !strcmp(cmd, "SESSION")) {
    if (!canConfigure() || !*t[1] || strlen(t[1]) > 16) { LOG("ERROR SESSION_IDLE_ONLY_OR_LENGTH"); return; }
    for (const char *p = t[1]; *p; ++p) if (!(*p >= 'A' && *p <= 'Z') && !(*p >= '0' && *p <= '9') && *p != '_' && *p != '-') { LOG("ERROR SESSION_CHARACTERS"); return; }
    if (!strcmp(t[1], DEFAULT_BENCH_SESSION)) { LOG("ERROR RESERVED_LOCAL_SESSION: choose a fresh external session name"); return; }
    if (strcmp(session, t[1])) { nextCycle = nextRequest = 0; }
    strcpy(session, t[1]); heartbeatSeen = false; externalSessionBound = true;
    LOG("SESSION=%s: use a fresh non-reused session name after reset; same-session counters retained", session); return;
  }
  if (count == 2 && !strcmp(cmd, "MODE")) {
    if (!canConfigure() || (strcmp(t[1], "BENCH") && strcmp(t[1], "LIVE"))) { LOG("ERROR MODE_IDLE_ONLY_OR_VALUE"); return; }
    liveMode = !strcmp(t[1], "LIVE"); LOG("MODE=%s", liveMode ? "LIVE" : "BENCH"); return;
  }
  if (!strcmp(cmd, "TOP_RESULT") || !strcmp(cmd, "SIDE_RESULT") || !strcmp(cmd, "INSPECT_ERROR")) {
    const bool error = !strcmp(cmd, "INSPECT_ERROR"), top = !strcmp(cmd, "TOP_RESULT");
    if (count != (error ? 4 : 6)) { badInput("RESULT_ARGUMENTS"); return; }
    if (!matchRequest(t) || (!error && top != (state == WAIT_TOP_RESULT))) { LOG("REJECT STALE_OR_WRONG_INSPECTION; no output change"); return; }
    if (error) { halt(true, "INSPECTION_EXECUTION_ERROR"); return; }
    Verdict first, second;
    if (top) {
      const Product product = !strcmp(t[4], "CAMERA_MODULE") ? CAMERA_MODULE : !strcmp(t[4], "MCP3008") ? MCP3008 : UNKNOWN_PRODUCT;
      if ((product == UNKNOWN_PRODUCT && strcmp(t[4], "UNKNOWN")) || !parseVerdict(t[5], first) || (product == UNKNOWN_PRODUCT && first != HOLD)) { badInput("TOP_RESULT_VALUE"); return; }
      applyTop(product, first, false);
    } else {
      if (!parseVerdict(t[4], first) || !parseVerdict(t[5], second)) { badInput("SIDE_RESULT_VALUE"); return; }
      applySide(first, second, false);
    }
    return;
  }
  if (count == 4 && !strcmp(cmd, "AUX_READY")) {
    uint32_t passage;
    if (!externalSessionBound || !session[0] || strcmp(t[1], session) || !number(t[2], 0xffffffffUL, passage) || !cycle.id || passage != cycle.id || strcmp(t[3], routeName())) { LOG("REJECT AUX_ID_OR_ROUTE_MISMATCH"); return; }
    auxiliaryReady(false); return;
  }
  if (count == 2 && !strcmp(cmd, "TEST")) {
    if (liveMode) { LOG("ERROR TEST_DISABLED_IN_LIVE"); return; }
    if (!strcmp(t[1], "AUX_READY")) { auxiliaryReady(true); return; }
    if (state == WAIT_TOP_RESULT) {
      if (!strcmp(t[1], "CAM_PASS")) applyTop(CAMERA_MODULE, PASS, true);
      else if (!strcmp(t[1], "CAM_LENS_MISSING")) applyTop(CAMERA_MODULE, DEFECT, true);
      else if (!strcmp(t[1], "MCP_PASS")) applyTop(MCP3008, PASS, true);
      else if (!strcmp(t[1], "MCP_LABEL_MISSING")) applyTop(MCP3008, DEFECT, true);
      else if (!strcmp(t[1], "TOP_HOLD")) applyTop(UNKNOWN_PRODUCT, HOLD, true);
      else badInput("UNKNOWN_TOP_TEST");
    } else if (state == WAIT_SIDE_RESULT) {
      if (!strcmp(t[1], "SIDE_PASS")) applySide(PASS, PASS, true);
      else if (!strcmp(t[1], "LEFT_PIN_MISSING")) applySide(DEFECT, PASS, true);
      else if (!strcmp(t[1], "RIGHT_PIN_MISSING")) applySide(PASS, DEFECT, true);
      else if (!strcmp(t[1], "SIDE_HOLD")) applySide(HOLD, HOLD, true);
      else badInput("UNKNOWN_SIDE_TEST");
    } else LOG("ERROR TEST_REQUIRES_CURRENT_INSPECTION_WAIT");
    return;
  }
  if (count == 2 && !strcmp(cmd, "LABEL_POLICY")) {
    if (state != IDLE && state != WAIT_LABEL_POLICY) { LOG("ERROR LABEL_POLICY_IDLE_OR_POLICY_WAIT_ONLY"); return; }
#if defined(MAIN_AUX_LABEL_SIDE_REQUIRED)
    if (!strcmp(t[1], "DIRECT")) { LOG("ERROR LABEL_SIDE_REQUIRED; no policy or output change"); return; }
#endif
    if (strcmp(t[1], "DIRECT") && strcmp(t[1], "SIDE")) { badInput("LABEL_POLICY_VALUE"); return; }
    labelPolicy = !strcmp(t[1], "DIRECT") ? DIRECT_AUX : INSPECT_SIDE;
#if defined(MAIN_AUX_LABEL_SIDE_REQUIRED)
    LOG("LABEL_POLICY=SIDE LABEL_ROUTE_FIXED=1");
#else
    LOG("BENCH_LABEL_POLICY=%s: not a finalized team recipe", t[1]);
#endif
    if (state == WAIT_LABEL_POLICY) applyLabelPolicy(); return;
  }
  if (count == 2 && !strcmp(cmd, "CHOOSE")) {
    if (state != WAIT_ROUTE_CHOICE) { LOG("ERROR NOT_WAITING_FOR_POLICY"); return; }
    if (!strcmp(t[1], "HOLD")) waitAux(HOLD_ROUTE);
    else if (!strcmp(t[1], "MCP_LABEL_MISSING") && (cycle.defects & 1)) waitAux(LABEL_ROUTE);
    else if (!strcmp(t[1], "MCP_PIN_MISSING") && (cycle.defects & 2)) waitAux(PIN_ROUTE);
    else LOG("ERROR ROUTE_MUST_MATCH_OBSERVED_DEFECT_OR_HOLD");
    return;
  }
  // BENCH manual positioning is permitted after STOP/FAULT with the product in place.
  // No automatic cycle, belt reservation or old inspection request is resumed.
  if (!canConfigure() && !benchEditable()) { LOG("ERROR MANUAL_REQUIRES_BELT_OFF: STOP/BENCH before manual positioning"); return; }
  if (count == 2 && (!strcmp(cmd, "S1") || !strcmp(cmd, "S2"))) {
    const uint8_t i = cmd[1] - '1'; Axis &a = axes[i]; uint32_t value;
    const bool relative = t[1][0] == '+' || t[1][0] == '-';
    if (!number(t[1] + (relative ? 1 : 0), 180, value) || (relative && !a.known)) { badInput("SERVO_ANGLE_OR_UNKNOWN_START"); return; }
    const int32_t target = relative ? a.target + (t[1][0] == '-' ? -1L : 1L) * value * 1000L : (int32_t)value * 1000L;
    if (target < (int32_t)a.minAngle * 1000L || target > (int32_t)a.maxAngle * 1000L) { badInput("SERVO_RANGE"); return; }
    // Preserve fractional ramp target; public manual angles are whole degrees.
    moveAxis(i, (int)(target / 1000)); return;
  }
  if (count == 1 && (!strcmp(cmd, "HOME1") || !strcmp(cmd, "HOME2"))) {
    const uint8_t i = cmd[4] - '1';
    if (axes[i].home < 0) LOG("ERROR HOME_UNSET"); else moveAxis(i, axes[i].home);
    return;
  }
  if (count == 3 && (!strcmp(cmd, "RANGE1") || !strcmp(cmd, "RANGE2"))) {
    const uint8_t i = cmd[5] - '1'; Axis &a = axes[i]; uint32_t low, high;
    if (!number(t[1], 180, low) || !number(t[2], 180, high) || low >= high ||
        (a.known && (a.output < (int32_t)low * 1000 || a.output > (int32_t)high * 1000 || a.target < (int32_t)low * 1000 || a.target > (int32_t)high * 1000)) ||
        (a.home >= 0 && (a.home < (int)low || a.home > (int)high)) || (a.eject >= 0 && (a.eject < (int)low || a.eject > (int)high))) { badInput("RANGE_VALUE_OR_REGISTERED_TARGET_OUTSIDE"); return; }
    a.minAngle = low; a.maxAngle = high; LOG("S%u RANGE=%d..%d", i + 1, a.minAngle, a.maxAngle); return;
  }
  if (count == 2) {
    uint32_t value;
    const char *timeKeys[] = {"SET_TOP", "SET_SIDE", "SET_MOVE2", "SET_TRANSFER"};
    for (uint8_t i = 0; i < 4; ++i) if (!strcmp(cmd, timeKeys[i])) {
      if (!number(t[1], 5000, value) || (i == T_TRANSFER && !value)) { badInput("TIMING_RANGE"); return; }
      timings[i] = value; timingSet[i] = true; LOG("OK %s=%lu ms RAM_ONLY", cmd, value); return;
    }
    for (uint8_t i = 0; i < 2; ++i) {
      const char *homeKey = i == 0 ? "SET_HOME1" : "SET_HOME2", *ejectKey = i == 0 ? "SET_EJECT1" : "SET_EJECT2";
      if (!strcmp(cmd, homeKey) || !strcmp(cmd, ejectKey)) {
        if (!number(t[1], 180, value) || value < (uint32_t)axes[i].minAngle || value > (uint32_t)axes[i].maxAngle) { badInput("REGISTERED_ANGLE_RANGE"); return; }
        if (!strcmp(cmd, homeKey)) axes[i].home = value; else axes[i].eject = value;
        LOG("OK %s=%lu (registration only, no motion)", cmd, value); return;
      }
      if (!strcmp(cmd, i == 0 ? "V1" : "V2")) {
        if (!number(t[1], 360, value)) { badInput("SERVO_SPEED_RANGE"); return; }
        axes[i].speed = (uint16_t)value;
        if (!value && axes[i].moving) { axes[i].output = axes[i].target; axes[i].moving = false; axes[i].reachedAt = millis(); writeAxis(i); }
        LOG("S%u SPEED_CMD_DPS=%lu NOT_MEASURED", i + 1, value); return;
      }
    }
    const bool isPwm = !strcmp(cmd, "SET_PWM"), isFilter = !strcmp(cmd, "SET_FILTER"), isTimeout = !strcmp(cmd, "SET_TIMEOUT"), isAi = !strcmp(cmd, "SET_AI_TIMEOUT");
    const bool isSettle = !strcmp(cmd, "SET_SETTLE"), isHold = !strcmp(cmd, "SET_SERVO_HOLD"), isServoSettle = !strcmp(cmd, "SET_SERVO_SETTLE");
    if (isPwm || isFilter || isTimeout || isAi || isSettle || isHold || isServoSettle) {
      const uint32_t maximum = isPwm ? PWM_LIMIT : isFilter ? 100UL : isTimeout ? 10000UL : isAi ? 120000UL : 5000UL;
      if (!number(t[1], maximum, value) || ((isPwm || isFilter) && !value) || ((isTimeout || isAi) && value < 100)) { badInput("SETTING_RANGE"); return; }
      if (isPwm) pwm = (uint8_t)value;
      else if (isFilter) {
        filterMs = value;
        for (uint8_t i = 0; i < 2; ++i) { sensors[i].known = false; sensors[i].changedAt = millis(); }
      } else if (isTimeout) sensorTimeoutMs = value; else if (isAi) resultTimeoutMs = value;
      else if (isSettle) settleMs = value; else if (isHold) servoHoldMs = value; else servoSettleMs = value;
      LOG("OK %s=%lu RAM_ONLY", cmd, value); return;
    }
  }
  badInput("UNKNOWN_COMMAND_OR_ARGUMENTS");
}

void setup() {
  digitalWrite(MAIN_IA, LOW); pinMode(MAIN_IA, OUTPUT);
  digitalWrite(MAIN_IB, LOW); pinMode(MAIN_IB, OUTPUT); stopMotor();
  for (uint8_t i = 0; i < sizeof(AUX_UNUSED_PINS); ++i) {
    digitalWrite(AUX_UNUSED_PINS[i], LOW); pinMode(AUX_UNUSED_PINS[i], OUTPUT);
  }
  loadDefaultConfiguration();
  for (uint8_t i = 0; i < 2; ++i) {
    digitalWrite(SERVO_PINS[i], LOW); pinMode(SERVO_PINS[i], OUTPUT);
    pinMode(i == 0 ? TOP_PIN : SIDE_PIN, INPUT);
    sensors[i].rawLow = digitalRead(i == 0 ? TOP_PIN : SIDE_PIN) == LOW; sensors[i].changedAt = millis();
  }
  Serial.begin(115200); printHelp();
}
void loop() {
  serviceControl();
  if (state == IDLE || benchEditable()) serviceAxes();
  if (inputLength && elapsedMs(millis(), lastInputAt) >= 1000) {
    inputLength = 0; discardLine = true; badInput("PARTIAL_LINE_TIMEOUT");
  }
  for (uint8_t n = 0; n < 24 && Serial.available() > 0; ++n) {
    const char c = (char)Serial.read(); lastInputAt = millis();
    if (c == '!') { halt(false, "USER_BANG"); inputLength = 0; discardLine = true; }
    else if (c == '\n' || c == '\r') {
      if (!discardLine && inputLength) { inputLine[inputLength] = 0; handleLine(inputLine); }
      inputLength = 0; discardLine = false;
    } else if (!discardLine) {
      if ((c < 32 && c != '\t') || (uint8_t)c > 126 || inputLength >= LINE_SIZE - 1) {
        inputLength = 0; discardLine = true; badInput("INVALID_OR_OVERLONG_LINE");
      } else inputLine[inputLength++] = c;
    }
    serviceControl();
  }
  serviceControl(); pumpLogs();
}
