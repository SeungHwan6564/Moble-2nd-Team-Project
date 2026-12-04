#include <Arduino.h>
#include <Servo.h>
#include <avr/pgmspace.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

#if !defined(__AVR_ATmega2560__)
#error "Select Arduino Mega / Mega2560."
#endif

// Set ONLY after checking the single guide's actual signal wiring.
// -1 compiles, but guide movement stays disabled. D10 is an old bench pin,
// NOT a confirmation of the current single-guide wiring.
#ifndef AUX_GUIDE_PIN
#define AUX_GUIDE_PIN (-1)
#endif
const uint8_t AUX_IA = 5, AUX_IB = 6; // Existing AUX mapping; check actual wiring.
const uint8_t UNUSED_MAIN_OUTPUTS[] = {2, 3, 12, 13};
const bool AUX_INVERT_OUTPUT = false; // Electrical +/- are not verified bin directions.
const int GUIDE_MIN_DEG = 0, GUIDE_MAX_DEG = 180;
const uint16_t DEFAULT_SPEED_DPS = 60, MAX_SPEED_DPS = 360;
const int PWM_LIMIT = 192;
const uint32_t MAX_RUN_MS = 10000UL, RESTART_GAP_MS = 1000UL;
const uint32_t SERVO_TICK_MS = 20UL, MAX_STEP_MS = 100UL;
const uint32_t LINE_TIMEOUT_MS = 1000UL;
const uint8_t LINE_SIZE = 64, RX_BUDGET = 16, TX_BUDGET = 16;
const uint16_t LOG_SIZE = 1536;
// Software test limits above are NOT physical stop/speed/position guarantees.

struct BeltState {
  int output, pending;
  bool hasStopped;
  uint32_t startedAt, stoppedAt;
};
struct GuideState {
  Servo servo;
  bool pinValid, known, moving;
  int minDeg, maxDeg;
  int32_t target, output; // Milli command-degrees, not measured shaft position.
  uint32_t lastTick;
};
enum Slot : uint8_t { CENTER_SLOT, LEFT_SLOT, RIGHT_SLOT, SLOT_COUNT };
BeltState belt;
GuideState guide;
int32_t positions[SLOT_COUNT] = {-1, -1, -1}; // RAM only, explicit registration.
uint16_t speedDps = DEFAULT_SPEED_DPS;
bool stopLatched = false;
char inputLine[LINE_SIZE];
uint8_t inputLength = 0;
bool discardLine = false;
uint32_t lastInputAt = 0;
char logBuffer[LOG_SIZE];
uint16_t logHead = 0, logTail = 0;
uint32_t droppedLogs = 0;

uint32_t elapsedMs(uint32_t now, uint32_t since) { return now - since; }

// Same bounded, nonblocking logging pattern as sensor_stop_timing_test.
// A whole line is dropped if full; device timers never wait for PC output.
void queueLog_P(PGM_P format, ...) {
  char line[192];
  va_list args;
  va_start(args, format);
  const int length = vsnprintf_P(line, sizeof(line), format, args);
  va_end(args);
  const uint16_t used = (logHead + LOG_SIZE - logTail) % LOG_SIZE;
  if (length < 0 || length >= (int)sizeof(line) ||
      (uint16_t)(length + 1) > LOG_SIZE - 1 - used) {
    ++droppedLogs; return;
  }
  for (int i = 0; i < length; ++i) {
    logBuffer[logHead] = line[i]; logHead = (logHead + 1) % LOG_SIZE;
  }
  logBuffer[logHead] = '\n'; logHead = (logHead + 1) % LOG_SIZE;
}
#define LOG(format, ...) queueLog_P(PSTR(format), ##__VA_ARGS__)

void pumpLogs() {
  for (uint8_t n = 0; n < TX_BUDGET && logTail != logHead; ++n) {
    if (Serial.availableForWrite() <= 0) break;
    Serial.write((uint8_t)logBuffer[logTail]);
    logTail = (logTail + 1) % LOG_SIZE;
  }
}
bool beltIdle() { return belt.output == 0 && belt.pending == 0; }
bool guideConfigValid() {
  return guide.pinValid && guide.minDeg >= 0 &&
         guide.minDeg < guide.maxDeg && guide.maxDeg <= 180;
}
bool guidePinAllowed(int pin) {
  if (pin < 2 || pin >= NUM_DIGITAL_PINS) return false;
  // Reserve project motor/main-servo/TOP/SIDE signals and USB Serial.
  const uint8_t reserved[] = {2, 3, 5, 6, 12, 13, 22, 24};
  for (uint8_t i = 0; i < sizeof(reserved); ++i)
    if (pin == reserved[i]) return false;
  return true;
}
void writeBelt() {
  analogWrite(AUX_IA, 0); analogWrite(AUX_IB, 0);
  const int value = AUX_INVERT_OUTPUT ? -belt.output : belt.output;
  if (value > 0) analogWrite(AUX_IA, value);
  else if (value < 0) analogWrite(AUX_IB, -value);
}
void stopBelt() {
  const bool wasOn = belt.output != 0;
  belt.output = belt.pending = 0;
  writeBelt();
  if (wasOn) { belt.hasStopped = true; belt.stoppedAt = (uint32_t)millis(); }
}
void startBelt(int value) {
  belt.output = value; belt.pending = 0;
  writeBelt();
  belt.startedAt = (uint32_t)millis(); // Actual PWM application, not measured motion.
  LOG("AUX OUTPUT_ON PWM=%d AT_MS=%lu", value, (unsigned long)belt.startedAt);
}
void haltGuide(bool release) {
  guide.moving = false;
  if (guide.known) guide.target = guide.output;
  if (release) {
    if (guide.servo.attached()) guide.servo.detach();
    if (guide.pinValid) digitalWrite((uint8_t)AUX_GUIDE_PIN, LOW);
    guide.known = false;
  }
}
void stopAll(bool release) {
  stopBelt(); stopLatched = true; haltGuide(release);
  LOG("STOP_LATCH=1 OUTPUT_OFF AT_MS=%lu PHYSICAL_STOP=UNMEASURED",
      (unsigned long)(uint32_t)millis());
  if (release) LOG("DETACHED: guide signal OFF; holding torque may disappear");
  LOG("Send resume, then a NEW command. Old movement will not restart.");
}
void inputError(const char *reason) {
  stopAll(false);
  LOG("INPUT_ERROR=%s; software STOP only, not hardware emergency stop", reason);
}
void requestBelt(int value) {
  if (value == 0) { stopBelt(); LOG("AUX OUTPUT_OFF: requested; pending canceled"); return; }
  if (stopLatched) { LOG("REJECT: stop latched; resume then NEW b command"); return; }
  if (guide.moving) { LOG("REJECT: guide command ramp active; belt unchanged"); return; }
  if (belt.output && ((belt.output > 0) == (value > 0))) {
    belt.output = value; writeBelt();
    LOG("AUX PWM_CHANGED=%d; run deadline NOT extended", value); return;
  }
  if (belt.output) stopBelt();
  if (belt.hasStopped && elapsedMs((uint32_t)millis(), belt.stoppedAt) < RESTART_GAP_MS) {
    belt.pending = value;
    LOG("AUX QUEUED PWM=%d: 1000ms output-OFF gap; b0/stop cancels", value);
  } else startBelt(value);
}
void serviceBelt() {
  if (stopLatched) return;
  const uint32_t now = (uint32_t)millis();
  if (belt.output && elapsedMs(now, belt.startedAt) >= MAX_RUN_MS) {
    stopBelt(); LOG("AUX OUTPUT_OFF: 10s run limit; NEW request required");
  } else if (!belt.output && belt.pending &&
             elapsedMs(now, belt.stoppedAt) >= RESTART_GAP_MS) {
    const int value = belt.pending;
    if (guide.moving) { stopBelt(); LOG("AUX QUEUE_CANCELED: guide moving"); }
    else startBelt(value);
  }
}
void writeGuide() {
  const int pulse = MIN_PULSE_WIDTH +
      (int)(guide.output * (MAX_PULSE_WIDTH - MIN_PULSE_WIDTH) / 180000L);
  // Explicit target cached BEFORE attach, matching the preserved manual bench.
  guide.servo.writeMicroseconds(pulse);
  if (!guide.servo.attached())
    guide.servo.attach(AUX_GUIDE_PIN, MIN_PULSE_WIDTH, MAX_PULSE_WIDTH);
}
bool requestGuide(int32_t target) {
  if (stopLatched) { LOG("REJECT: stop latched; resume then NEW guide command"); return false; }
  if (!guideConfigValid()) { LOG("REJECT: guide pin UNSET/reserved or invalid range"); return false; }
  if (!beltIdle()) { LOG("REJECT: b0 first; guide must not change while AUX running/queued"); return false; }
  if (target < (int32_t)guide.minDeg * 1000L ||
      target > (int32_t)guide.maxDeg * 1000L) {
    LOG("REJECT: guide target outside range; previous target unchanged"); return false;
  }
  const bool first = !guide.known || !guide.servo.attached();
  guide.target = target; guide.known = true; guide.lastTick = (uint32_t)millis();
  if (first || speedDps == 0) {
    guide.output = target; guide.moving = false; writeGuide();
    if (first) LOG("FIRST_TARGET: physical start unknown; first move cannot be speed-limited");
  } else guide.moving = guide.output != target;
  return true;
}
void serviceGuide() {
  if (stopLatched || !guide.moving) return;
  const uint32_t now = (uint32_t)millis();
  uint32_t elapsed = elapsedMs(now, guide.lastTick);
  if (elapsed < SERVO_TICK_MS) return;
  guide.lastTick = now;
  if (elapsed > MAX_STEP_MS) elapsed = MAX_STEP_MS;
  const int32_t step = (int32_t)speedDps * (int32_t)elapsed;
  const int32_t distance = guide.target - guide.output;
  if (distance >= -step && distance <= step) {
    guide.output = guide.target; guide.moving = false;
  } else guide.output += distance > 0 ? step : -step;
  writeGuide();
  if (!guide.moving) LOG("GUIDE COMMAND_REACHED; PHYSICAL_POSITION=UNMEASURED");
}
void formatAngle(int32_t value, char *out, size_t capacity) {
  if (value < 0) snprintf(out, capacity, "UNSET");
  else snprintf(out, capacity, "%ld.%03ld", (long)(value / 1000L), (long)(value % 1000L));
}
void status() {
  char target[12], output[12], center[12], left[12], right[12];
  formatAngle(guide.known ? guide.target : -1, target, sizeof(target));
  formatAngle(guide.known ? guide.output : -1, output, sizeof(output));
  formatAngle(positions[CENTER_SLOT], center, sizeof(center));
  formatAngle(positions[LEFT_SLOT], left, sizeof(left));
  formatAngle(positions[RIGHT_SLOT], right, sizeof(right));
  LOG("AUX OUTPUT_PWM=%d PENDING_PWM=%d RUN_MS=%lu STOP_LATCH=%u",
      belt.output, belt.pending, belt.output ? (unsigned long)elapsedMs((uint32_t)millis(), belt.startedAt) : 0UL,
      (unsigned int)stopLatched);
  LOG("G1 PIN=%d VALID=%u SIGNAL=%s TARGET_CMD=%s OUTPUT_CMD=%s MOVING_CMD=%u",
      AUX_GUIDE_PIN, (unsigned int)guideConfigValid(), guide.servo.attached() ? "ON" : "OFF",
      target, output, (unsigned int)guide.moving);
  LOG("SPEED_CMD_DPS=%u RANGE=%d..%d CENTER=%s LEFT=%s RIGHT=%s LOG_DROPPED=%lu",
      (unsigned int)speedDps, guide.minDeg, guide.maxDeg, center, left, right, (unsigned long)droppedLogs);
  LOG("PHYSICAL_POSITION/STOP/EXIT=UNMEASURED; PWM and command speed are not measurements");
}
void help() {
  LOG("AUX_SINGLE_GUIDE_MANUAL v1: Mega / 115200 / Newline; no automatic motion");
  LOG("b128 / b 128 / b-128 / b0: AUX +/-PWM, range -192..192; 10s limit");
  LOG("g1 52 / g 52 / g1 +1 / g1 -5: one guide; absolute first");
  LOG("speed 60 / speed 150 / speed 0: command-deg/s 0..360; 0=direct target");
  LOG("range 0 180: narrow guide software limits; no automatic movement");
  LOG("setcenter / setleft / setright: save settled command TARGET in RAM");
  LOG("center / left / right: recall registered angle only; belt unchanged");
  LOG("stop / !: OFF + latch; resume: enable NEW commands only");
  LOG("detach: OFF + latch + remove guide signal; holding torque may disappear");
  LOG("status / p / help. Presets UNSET after restart; g2/m/s1/s2/route unsupported");
  LOG("Set guide while AUX stopped and empty; verify before manually starting belt");
}
bool parseInteger(const char *text, long &value) {
  if (!text || !*text) return false;
  const char *p = text;
  if (*p == '+' || *p == '-') ++p;
  if (*p < '0' || *p > '9') return false;
  while (*p >= '0' && *p <= '9') ++p;
  if (*p) return false;
  errno = 0; char *end = NULL;
  value = strtol(text, &end, 10);
  return errno != ERANGE && end && *end == '\0';
}
void savePosition(uint8_t slot) {
  if (!guide.known || guide.moving || !beltIdle()) {
    LOG("REJECT: register after absolute angle/ramp completion with AUX OFF"); return;
  }
  positions[slot] = guide.target;
  LOG("SAVED_RAM SLOT=%u: command angle only, not measured position", (unsigned int)slot);
}
void handleLine(char *line) {
  char *context = NULL;
  char *cmd = strtok_r(line, " \t", &context);
  if (!cmd) return;
  char *a = strtok_r(NULL, " \t", &context);
  char *b = strtok_r(NULL, " \t", &context);
  if (strtok_r(NULL, " \t", &context)) { inputError("TOO_MANY_ARGS"); return; }
  for (char *p = cmd; *p; ++p) if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
  LOG("REQUEST: %s %s %s", cmd, a ? a : "", b ? b : "");
  if (!a && !b) {
    if (!strcmp(cmd, "help")) { help(); return; }
    if (!strcmp(cmd, "status") || !strcmp(cmd, "p")) { status(); return; }
    if (!strcmp(cmd, "stop")) { stopAll(false); return; }
    if (!strcmp(cmd, "detach")) { stopAll(true); return; }
    if (!strcmp(cmd, "resume")) {
      stopLatched = false; LOG("RESUMED: no old motion restarted; send NEW request"); return;
    }
    const char *saveNames[SLOT_COUNT] = {"setcenter", "setleft", "setright"};
    const char *goNames[SLOT_COUNT] = {"center", "left", "right"};
    for (uint8_t i = 0; i < SLOT_COUNT; ++i) {
      if (!strcmp(cmd, saveNames[i])) { savePosition(i); return; }
      if (!strcmp(cmd, goNames[i])) {
        if (positions[i] < 0) { LOG("REJECT: position UNSET; register first"); return; }
        requestGuide(positions[i]); return;
      }
    }
  }
  long value = 0, high = 0;
  if (cmd[0] == 'b' && (cmd[1] == '\0' || cmd[1] == '+' || cmd[1] == '-' ||
                        (cmd[1] >= '0' && cmd[1] <= '9'))) {
    const char *number = cmd[1] ? cmd + 1 : a;
    if (b || (cmd[1] && a) || !parseInteger(number, value) ||
        value < -PWM_LIMIT || value > PWM_LIMIT) { inputError("BELT_VALUE"); return; }
    requestBelt((int)value); return;
  }
  if ((!strcmp(cmd, "g") || !strcmp(cmd, "g1")) && a && !b) {
    if (!parseInteger(a, value) || value < -180 || value > 180) { inputError("ANGLE_VALUE"); return; }
    const bool relative = *a == '+' || *a == '-';
    if (relative && !guide.known) { LOG("REJECT: physical start unknown; send absolute angle first"); return; }
    requestGuide((relative ? guide.target : 0) + (int32_t)value * 1000L); return;
  }
  if (!strcmp(cmd, "speed") && a && !b) {
    if (!parseInteger(a, value) || value < 0 || value > MAX_SPEED_DPS) { inputError("SPEED_VALUE"); return; }
    speedDps = (uint16_t)value; guide.lastTick = (uint32_t)millis();
    if (!stopLatched && guide.moving && speedDps == 0) {
      guide.output = guide.target; guide.moving = false; writeGuide();
    }
    LOG("SPEED_CMD_DPS=%u; not measured shaft speed", (unsigned int)speedDps); return;
  }
  if (!strcmp(cmd, "range") && a && b) {
    if (!parseInteger(a, value) || !parseInteger(b, high) || value < 0 || value >= high || high > 180) {
      inputError("RANGE_VALUE"); return;
    }
    if (!beltIdle() || guide.moving || (guide.known &&
        (guide.target < value * 1000L || guide.target > high * 1000L ||
         guide.output < value * 1000L || guide.output > high * 1000L))) {
      LOG("REJECT: stop motion and place command inside range, or detach first"); return;
    }
    guide.minDeg = (int)value; guide.maxDeg = (int)high;
    LOG("RANGE=%d..%d; no movement; out-of-range presets rejected when called", guide.minDeg, guide.maxDeg); return;
  }
  inputError("UNKNOWN_OR_MALFORMED_COMMAND");
}
void setup() {
  for (uint8_t i = 0; i < sizeof(UNUSED_MAIN_OUTPUTS); ++i) {
    digitalWrite(UNUSED_MAIN_OUTPUTS[i], LOW); pinMode(UNUSED_MAIN_OUTPUTS[i], OUTPUT);
  }
  digitalWrite(AUX_IA, LOW); digitalWrite(AUX_IB, LOW);
  pinMode(AUX_IA, OUTPUT); pinMode(AUX_IB, OUTPUT);
  belt.output = belt.pending = 0; belt.hasStopped = false;
  belt.startedAt = belt.stoppedAt = 0;
  writeBelt();
  guide.pinValid = guidePinAllowed(AUX_GUIDE_PIN);
  guide.minDeg = GUIDE_MIN_DEG; guide.maxDeg = GUIDE_MAX_DEG;
  guide.known = guide.moving = false; guide.target = guide.output = 0; guide.lastTick = 0;
  if (guide.pinValid) { digitalWrite((uint8_t)AUX_GUIDE_PIN, LOW); pinMode((uint8_t)AUX_GUIDE_PIN, OUTPUT); }
  // Servo remains detached; no home angle or automatic cycle on startup.
  Serial.begin(115200);
  if (!guideConfigValid()) LOG("CONFIG: guide disabled; set AUX_GUIDE_PIN only after actual wiring check");
  help(); status();
}
void loop() {
  serviceBelt(); serviceGuide();
  if (inputLength && elapsedMs((uint32_t)millis(), lastInputAt) >= LINE_TIMEOUT_MS) {
    inputLength = 0; discardLine = true; inputError("PARTIAL_LINE_TIMEOUT");
  }
  for (uint8_t n = 0; n < RX_BUDGET && Serial.available() > 0; ++n) {
    const uint8_t c = (uint8_t)Serial.read();
    if (c == '!') {
      stopAll(false); inputLength = 0; discardLine = true;
    } else if (c == '\r' || c == '\n') {
      if (!discardLine && inputLength) { inputLine[inputLength] = '\0'; handleLine(inputLine); }
      inputLength = 0; discardLine = false;
    } else if (!discardLine) {
      if ((c < 32 && c != '\t') || c >= 127 || inputLength >= LINE_SIZE - 1) {
        inputLength = 0; discardLine = true; inputError("INVALID_OR_OVERLONG_LINE");
      } else { inputLine[inputLength++] = (char)c; lastInputAt = (uint32_t)millis(); }
    }
  }
  serviceBelt(); serviceGuide(); pumpLogs();
}
