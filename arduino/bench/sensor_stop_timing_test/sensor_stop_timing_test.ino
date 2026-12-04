#include <Arduino.h>
#include <avr/pgmspace.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(__AVR_ATmega2560__)
#error "Select Arduino Mega or Mega 2560 / ATmega2560."
#endif

// Motor pins and output polarity extracted from guide_belt_test v2.
const uint8_t MAIN_IA = 2, MAIN_IB = 3;
const uint8_t TOP_PIN = 22, SIDE_PIN = 24;
const uint8_t INACTIVE_OUTPUT_PINS[] = {5, 6, 10, 12, 13};
const uint8_t DEFAULT_PWM = 128, PWM_LIMIT = 192;
// These are software test limits, NOT measured conveyor timings.
const unsigned long RESTART_GAP_MS = 1000UL, MAX_RUN_MS = 10000UL;
const unsigned long MAX_DELAY_MS = 5000UL, CLEAR_STABLE_MS = 100UL;
const unsigned long DEFAULT_SENSOR_TIMEOUT_MS = 5000UL;
const unsigned long DEFAULT_FILTER_MS = 10UL, LINE_TIMEOUT_MS = 1000UL;
const uint8_t LINE_SIZE = 64, RX_BUDGET = 16, TX_BUDGET = 16;
const uint16_t LOG_SIZE = 2048;
static_assert(TOP_PIN != SIDE_PIN && TOP_PIN != MAIN_IA && TOP_PIN != MAIN_IB &&
              SIDE_PIN != MAIN_IA && SIDE_PIN != MAIN_IB, "Pin conflict");

enum TestState : uint8_t { IDLE, WAIT_RESTART_GAP, SEEK_SENSOR, STOP_DELAY };
enum TestResult : uint8_t { NONE, RUNNING, DONE_OUTPUT_OFF, STOPPED, FAILED };
struct Sensor {
  uint8_t pin;
  bool rawLow, known, stableLow;
  unsigned long rawChangedAt, edgeAt, confirmedAt;
  uint32_t lowSequence;
};
struct BeltState {
  uint8_t output;
  bool hasStopped;
  unsigned long startedAt, stoppedAt;
};
struct Trial {
  uint32_t id;
  uint8_t target, pwm;
  bool started, detected, off;
  unsigned long delayMs, timeoutMs, filterMs;
  unsigned long outputOnAt, edgeAt, confirmedAt, stopRequestAt, outputOffAt;
  uint32_t baselineSequence;
  TestResult result;
  const char *reason;
};
Sensor sensors[2];
BeltState mainMotor;
Trial trial;
TestState state = IDLE;
uint32_t nextTrialId = 0;
unsigned long stopDelayMs[2] = {0, 0};
bool delayIsSet[2] = {false, false};
uint8_t configuredPwm = DEFAULT_PWM;
unsigned long sensorTimeoutMs = DEFAULT_SENSOR_TIMEOUT_MS;
unsigned long filterMs = DEFAULT_FILTER_MS;
char inputLine[LINE_SIZE];
uint8_t inputLength = 0;
bool discardLine = false;
unsigned long lastInputAt = 0;
char logBuffer[LOG_SIZE];
uint16_t logHead = 0, logTail = 0;
uint32_t droppedLogs = 0;

unsigned long elapsedMs(unsigned long now, unsigned long since) {
  return (uint32_t)(now - since); // Also wrap-safe in the host simulation.
}

// Formatting and buffering only: NEVER wait for the UART/PC to accept bytes.
void queueLog_P(PGM_P format, ...) {
  char line[192];
  va_list args;
  va_start(args, format);
  const int length = vsnprintf_P(line, sizeof(line), format, args);
  va_end(args);
  const uint16_t used = (logHead + LOG_SIZE - logTail) % LOG_SIZE;
  if (length < 0 || length >= (int)sizeof(line) ||
      (uint16_t)(length + 1) > LOG_SIZE - 1 - used) {
    ++droppedLogs;
    return; // Last trial fields remain available through STATUS.
  }
  for (int i = 0; i < length; ++i) {
    logBuffer[logHead] = line[i];
    logHead = (logHead + 1) % LOG_SIZE;
  }
  logBuffer[logHead] = '\n';
  logHead = (logHead + 1) % LOG_SIZE;
}
#define LOG(format, ...) queueLog_P(PSTR(format), ##__VA_ARGS__)

void pumpLogs() {
  for (uint8_t n = 0; n < TX_BUDGET && logTail != logHead; ++n) {
    if (Serial.availableForWrite() <= 0) break;
    Serial.write((uint8_t)logBuffer[logTail]);
    logTail = (logTail + 1) % LOG_SIZE;
  }
}

const char *levelName(bool low) { return low ? "LOW" : "HIGH"; }
const char *kindName(uint8_t index) { return index == 0 ? "TOP" : index == 1 ? "SIDE" : "NONE"; }
const char *stateName() {
  switch (state) {
    case IDLE: return "IDLE";
    case WAIT_RESTART_GAP: return "WAIT_RESTART_GAP";
    case SEEK_SENSOR: return "SEEK_SENSOR";
    case STOP_DELAY: return "STOP_DELAY";
    default: return "INVALID";
  }
}
const char *resultName() {
  switch (trial.result) {
    case NONE: return "NONE";
    case RUNNING: return "RUNNING";
    case DONE_OUTPUT_OFF: return "DONE_OUTPUT_OFF";
    case STOPPED: return "STOPPED";
    case FAILED: return "FAILED";
    default: return "INVALID";
  }
}
bool testActive() { return state != IDLE; }

// Same analogWrite pattern as the existing writeBelt(): clear both first.
// This isolated test only permits the original main forward polarity.
void writeBelt() {
  analogWrite(MAIN_IA, 0);
  analogWrite(MAIN_IB, 0);
  if (mainMotor.output != 0) analogWrite(MAIN_IA, mainMotor.output);
}
void stopBelt() {
  const bool wasOn = mainMotor.output != 0;
  mainMotor.output = 0;
  writeBelt();
  if (wasOn) {
    mainMotor.hasStopped = true;
    mainMotor.stoppedAt = millis();
  }
}
void startBelt(uint8_t pwm) {
  mainMotor.output = pwm;
  writeBelt();
  mainMotor.startedAt = millis(); // PWM applied, NOT a measured shaft start.
}

void sampleSensor(uint8_t index, unsigned long now) {
  Sensor &s = sensors[index];
  const bool low = digitalRead(s.pin) == LOW;
  if (low != s.rawLow) {
    s.rawLow = low;
    s.rawChangedAt = now;
  }
  if (elapsedMs(now, s.rawChangedAt) < filterMs) return;
  if (!s.known || s.stableLow != s.rawLow) {
    const bool first = !s.known;
    s.known = true;
    s.stableLow = s.rawLow;
    if (s.stableLow) {
      ++s.lowSequence;
      s.edgeAt = s.rawChangedAt;
      s.confirmedAt = now;
    }
    LOG("SENSOR %s D%u=%s EDGE_MS=%lu CONFIRMED_MS=%lu INIT=%u",
        kindName(index), s.pin, levelName(s.stableLow), s.rawChangedAt, now, first ? 1 : 0);
  }
}
bool clearForStart(uint8_t index, unsigned long now) {
  const Sensor &s = sensors[index];
  return !s.rawLow && s.known && !s.stableLow &&
         elapsedMs(now, s.rawChangedAt) >= CLEAR_STABLE_MS;
}

void printTrial() {
  if (trial.id == 0) { LOG("TRIAL NONE"); return; }
  LOG("TRIAL %lu %s RESULT=%s REASON=%s", (unsigned long)trial.id,
      kindName(trial.target), resultName(), trial.reason);
  if (trial.started) LOG("OUTPUT_ON_AT_MS=%lu PWM=%u", trial.outputOnAt, trial.pwm);
  else LOG("OUTPUT_ON_AT_MS=NA");
  if (trial.detected) {
    const unsigned long end = trial.off ? trial.outputOffAt : millis();
    const unsigned long elapsed = elapsedMs(end, trial.edgeAt);
    LOG("EDGE_AT_MS=%lu CONFIRMED_AT_MS=%lu SET_DELAY_MS=%lu FILTER_MS=%lu",
        trial.edgeAt, trial.confirmedAt, trial.delayMs, trial.filterMs);
    LOG("DETECT_ELAPSED_MS=%lu LATE_MS=%lu", elapsed,
        elapsed > trial.delayMs ? elapsed - trial.delayMs : 0UL);
  } else LOG("EDGE_AT_MS=NA DETECT_ELAPSED_MS=NA SET_DELAY_MS=%lu", trial.delayMs);
  if (trial.off) LOG("STOP_REQUEST_AT_MS=%lu OUTPUT_OFF_AT_MS=%lu PHYSICAL_STOP=UNMEASURED",
                     trial.stopRequestAt, trial.outputOffAt);
  else LOG("STOP_REQUEST_AT_MS=NA OUTPUT_OFF_AT_MS=NA");
}
void finishTrial(TestResult result, const char *reason) {
  trial.stopRequestAt = millis();
  stopBelt(); // Output OFF before any formatting/logging.
  trial.outputOffAt = millis();
  trial.off = true;
  trial.result = result;
  trial.reason = reason;
  state = IDLE;
  printTrial();
  LOG("NEXT_START=EXPLICIT_COMMAND TARGET_RAW=%s; target must clear HIGH for %lu ms",
      trial.target < 2 ? levelName(sensors[trial.target].rawLow) : "UNKNOWN", CLEAR_STABLE_MS);
}
void beginOutput() {
  if (!clearForStart(trial.target, millis())) {
    finishTrial(FAILED, "TARGET_NOT_CLEAR_BEFORE_OUTPUT");
    return;
  }
  trial.baselineSequence = sensors[trial.target].lowSequence;
  startBelt(trial.pwm);
  trial.outputOnAt = mainMotor.startedAt;
  trial.started = true;
  state = SEEK_SENSOR;
  LOG("TRIAL %lu %s MOTOR_OUTPUT_ON_AT_MS=%lu PWM=%u SENSOR_TIMEOUT_MS=%lu",
      (unsigned long)trial.id, kindName(trial.target), trial.outputOnAt,
      trial.pwm, trial.timeoutMs);
}
void requestTrial(uint8_t target) {
  if (testActive()) { LOG("ERROR BUSY: STOP current trial first; timer unchanged"); return; }
  if (!delayIsSet[target]) {
    LOG("ERROR DELAY_UNSET: use SET_%s ms first; motor remains OFF", kindName(target));
    return;
  }
  if (!clearForStart(target, millis())) {
    LOG("ERROR TARGET_NOT_CLEAR D%u RAW=%s: require stable HIGH %lu ms; no auto start",
        sensors[target].pin, levelName(sensors[target].rawLow), CLEAR_STABLE_MS);
    return;
  }
  trial = Trial{};
  trial.id = ++nextTrialId;
  if (trial.id == 0) trial.id = ++nextTrialId;
  trial.target = target;
  trial.pwm = configuredPwm;
  trial.delayMs = stopDelayMs[target];
  trial.timeoutMs = sensorTimeoutMs;
  trial.filterMs = filterMs;
  trial.result = RUNNING;
  trial.reason = "IN_PROGRESS";
  if (mainMotor.hasStopped && elapsedMs(millis(), mainMotor.stoppedAt) < RESTART_GAP_MS) {
    state = WAIT_RESTART_GAP;
    LOG("TRIAL %lu %s QUEUED motor=OFF; waiting 1000ms output-off gap",
        (unsigned long)trial.id, kindName(target));
  } else beginOutput();
}

void serviceControl() {
  unsigned long now = millis();
  sampleSensor(0, now);
  sampleSensor(1, now);
  if (state == IDLE) {
    if (mainMotor.output != 0) finishTrial(FAILED, "OUTPUT_ON_IN_IDLE");
    return;
  }
  if (trial.target >= 2) {
    finishTrial(FAILED, "INVALID_TARGET");
    return;
  }
  if (state == WAIT_RESTART_GAP) {
    if (!clearForStart(trial.target, now)) {
      finishTrial(FAILED, "TARGET_CHANGED_BEFORE_OUTPUT");
    } else if (elapsedMs(now, mainMotor.stoppedAt) >= RESTART_GAP_MS) beginOutput();
    return;
  }
  if (state != SEEK_SENSOR && state != STOP_DELAY) {
    finishTrial(FAILED, "UNEXPECTED_STATE");
    return;
  }
  if (!trial.started || mainMotor.output == 0) {
    finishTrial(FAILED, "OUTPUT_STATE_MISMATCH");
    return;
  }
  now = millis();
  if (elapsedMs(now, trial.outputOnAt) >= MAX_RUN_MS) {
    finishTrial(FAILED, "MAX_RUN_10000MS");
    return;
  }
  if (state == SEEK_SENSOR) {
    if (elapsedMs(now, trial.outputOnAt) >= trial.timeoutMs) {
      finishTrial(FAILED, "SENSOR_TIMEOUT");
      return;
    }
    const Sensor &s = sensors[trial.target];
    if (s.lowSequence != trial.baselineSequence) {
      trial.edgeAt = s.edgeAt;
      trial.confirmedAt = s.confirmedAt;
      trial.detected = true;
      state = STOP_DELAY; // Latch ONCE; further edges cannot restart the timer.
      LOG("TRIAL %lu %s DETECT edge=%lu confirmed=%lu DELAY_MS=%lu",
          (unsigned long)trial.id, kindName(trial.target), trial.edgeAt,
          trial.confirmedAt, trial.delayMs);
    }
  }
  if (state == STOP_DELAY && elapsedMs(millis(), trial.edgeAt) >= trial.delayMs) {
    finishTrial(DONE_OUTPUT_OFF, "DELAY_REACHED");
  }
}

void printStatus() {
  LOG("STATUS STATE=%s MOTOR_OUTPUT_PWM=%u LOG_DROPPED=%lu", stateName(),
      mainMotor.output, (unsigned long)droppedLogs);
  for (uint8_t i = 0; i < 2; ++i) {
    const Sensor &s = sensors[i];
    LOG("%s D%u RAW=%s FILTERED=%s CLEAR_READY=%u", kindName(i), s.pin,
        levelName(s.rawLow), s.known ? levelName(s.stableLow) : "UNKNOWN",
        clearForStart(i, millis()) ? 1 : 0);
    if (delayIsSet[i]) LOG("SET_%s=%lu ms", kindName(i), stopDelayMs[i]);
    else LOG("SET_%s=UNSET", kindName(i));
  }
  LOG("PWM=%u SEEK_TIMEOUT_MS=%lu FILTER_MS=%lu MAX_RUN_MS=%lu RESTART_GAP_MS=%lu",
      configuredPwm, sensorTimeoutMs, filterMs, MAX_RUN_MS, RESTART_GAP_MS);
  printTrial();
}
void printHelp() {
  LOG("SENSOR_STOP_TIMING v1: Mega MAIN=D2/D3 TOP=D22 SIDE=D24 active=LOW");
  LOG("115200 baud + Newline. No servo/aux motion, no AI. Settings RAM-only.");
  LOG("SET_TOP ms / SET_SIDE ms: 0..5000, both initially UNSET");
  LOG("TOP / SIDE: one independent forward-and-stop trial; target must start clear HIGH");
  LOG("STOP or !: cancel trial/queued start, output OFF; next TOP/SIDE is explicit new start");
  LOG("SET_PWM n: 1..192, default128 (output setting, not measured speed)");
  LOG("SET_TIMEOUT ms:100..10000, default5000; motor hard run limit=10000ms");
  LOG("SET_FILTER ms:1..100, default10; require stable HIGH100ms before each trial");
  LOG("STATUS / HELP. Invalid input cancels an active trial; valid SET commands rejected while busy.");
  LOG("Delay clock starts at first LOW sample of a validated edge, not confirmation or queued time.");
  LOG("Delay<filter: output OFF only after confirmation; see actual elapsed/LATE_MS.");
  LOG("Software STOP/PWM OFF is NOT physical emergency stop or confirmed belt standstill.");
}
void inputError(const char *reason) {
  if (testActive()) finishTrial(FAILED, reason);
  else stopBelt();
  LOG("ERROR %s: command rejected, no automatic retry", reason);
}
bool parseUnsigned(const char *text, unsigned long maximum, unsigned long &value) {
  if (!text || !*text) return false;
  value = 0;
  for (const char *p = text; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    const unsigned long digit = (unsigned long)(*p - '0');
    if (value > maximum / 10UL ||
        (value == maximum / 10UL && digit > maximum % 10UL)) return false;
    value = value * 10UL + digit;
  }
  return true;
}
void handleLine(char *line) {
  char *context = NULL;
  char *cmd = strtok_r(line, " \t", &context);
  if (!cmd) return;
  char *arg = strtok_r(NULL, " \t", &context);
  if (strtok_r(NULL, " \t", &context)) { inputError("TOO_MANY_ARGUMENTS"); return; }
  for (char *p = cmd; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
  if (!strcmp(cmd, "STOP") && !arg) {
    if (testActive()) finishTrial(STOPPED, "USER_STOP");
    else { stopBelt(); LOG("STOP_IDLE: output OFF, previous trial retained"); }
    return;
  }
  if (!strcmp(cmd, "STATUS") && !arg) { printStatus(); return; }
  if (!strcmp(cmd, "HELP") && !arg) { printHelp(); return; }
  if ((!strcmp(cmd, "TOP") || !strcmp(cmd, "SIDE")) && !arg) {
    requestTrial(!strcmp(cmd, "TOP") ? 0 : 1); return;
  }
  const bool top = !strcmp(cmd, "SET_TOP"), side = !strcmp(cmd, "SET_SIDE");
  const bool pwm = !strcmp(cmd, "SET_PWM"), timeout = !strcmp(cmd, "SET_TIMEOUT");
  const bool filter = !strcmp(cmd, "SET_FILTER");
  if ((top || side || pwm || timeout || filter) && arg) {
    const unsigned long maximum = pwm ? PWM_LIMIT : filter ? 100UL :
                                  timeout ? MAX_RUN_MS : MAX_DELAY_MS;
    unsigned long value = 0;
    if (!parseUnsigned(arg, maximum, value) || ((pwm || filter) && value == 0) ||
        (timeout && value < 100UL)) { inputError("INVALID_SETTING_OR_RANGE"); return; }
    if (testActive()) { LOG("ERROR BUSY: settings unchanged; STOP before reconfiguration"); return; }
    if (top || side) {
      const uint8_t i = top ? 0 : 1;
      stopDelayMs[i] = value;
      delayIsSet[i] = true;
    } else if (pwm) configuredPwm = (uint8_t)value;
    else if (timeout) sensorTimeoutMs = value;
    else {
      filterMs = value;
      for (uint8_t i = 0; i < 2; ++i) {
        sensors[i].rawLow = digitalRead(sensors[i].pin) == LOW;
        sensors[i].known = false;
        sensors[i].rawChangedAt = millis();
      }
    }
    LOG("OK %s=%lu (RAM; not a measured calibration result)", cmd, value);
    return;
  }
  inputError("UNKNOWN_COMMAND_OR_ARGUMENTS");
}

void setup() {
  // Establish known inactive outputs first; no Servo library or pulse output.
  digitalWrite(MAIN_IA, LOW); pinMode(MAIN_IA, OUTPUT);
  digitalWrite(MAIN_IB, LOW); pinMode(MAIN_IB, OUTPUT);
  stopBelt();
  for (uint8_t i = 0; i < sizeof(INACTIVE_OUTPUT_PINS); ++i) {
    digitalWrite(INACTIVE_OUTPUT_PINS[i], LOW);
    pinMode(INACTIVE_OUTPUT_PINS[i], OUTPUT);
  }
  sensors[0].pin = TOP_PIN; sensors[1].pin = SIDE_PIN;
  for (uint8_t i = 0; i < 2; ++i) {
    pinMode(sensors[i].pin, INPUT); // External module signal, no assumed pull-up.
    sensors[i].rawLow = digitalRead(sensors[i].pin) == LOW;
    sensors[i].rawChangedAt = millis();
  }
  trial.reason = "NO_TRIAL";
  Serial.begin(115200);
  printHelp();
  printStatus();
}
void loop() {
  serviceControl();
  if (inputLength && elapsedMs(millis(), lastInputAt) >= LINE_TIMEOUT_MS) {
    inputLength = 0;
    discardLine = true; // Quarantine the stale suffix until a newline, without repeated errors.
    inputError("PARTIAL_LINE_TIMEOUT");
  }
  for (uint8_t n = 0; n < RX_BUDGET && Serial.available() > 0; ++n) {
    const char c = (char)Serial.read();
    lastInputAt = millis();
    if (c == '!') {
      if (testActive()) finishTrial(STOPPED, "USER_BANG");
      else { stopBelt(); LOG("STOP_IDLE: ! output OFF"); }
      inputLength = 0; discardLine = true;
    } else if (c == '\r' || c == '\n') {
      if (!discardLine && inputLength) {
        inputLine[inputLength] = '\0';
        handleLine(inputLine);
      }
      inputLength = 0; discardLine = false;
    } else if (!discardLine) {
      if ((c < 32 && c != '\t') || (uint8_t)c > 126 || inputLength >= LINE_SIZE - 1) {
        inputLength = 0; discardLine = true;
        inputError("INVALID_OR_OVERLONG_LINE");
      } else inputLine[inputLength++] = c;
    }
    serviceControl(); // Control deadlines do not wait for a complete serial line.
  }
  serviceControl();
  pumpLogs();
}
