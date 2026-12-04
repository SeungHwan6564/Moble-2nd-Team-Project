#include <Arduino.h>
#include <Servo.h>
#include <stdlib.h>
#include <string.h>

#if !defined(__AVR_ATmega2560__)
#error "Select Arduino Mega or Mega 2560 / ATmega2560."
#endif

// USER SETTINGS: replace -1 with YOUR verified guide signal pins.
// -1 means UNSET; compilation succeeds but that guide cannot move.
#ifndef GUIDE1_PIN
#define GUIDE1_PIN (10)  // Fill in after checking the actual wiring.
#endif
#ifndef GUIDE2_PIN
#define GUIDE2_PIN (-1)  // Fill in after checking the actual wiring.
#endif
const uint16_t DEFAULT_SPEED_DPS = 60; // GUIDE command deg/s; 0 = immediate.
const uint8_t MAIN_SERVO1_PIN = 12, MAIN_SERVO2_PIN = 13;
const uint16_t MAIN_DEFAULT_SPEED_DPS = 220; // Prior bench preference, not measured speed.
const int MAIN1_MIN_ANGLE = 0, MAIN1_MAX_ANGLE = 180;
const int MAIN2_MIN_ANGLE = 0, MAIN2_MAX_ANGLE = 180;
const int GUIDE1_MIN_ANGLE = 0, GUIDE1_MAX_ANGLE = 180;
const int GUIDE2_MIN_ANGLE = 0, GUIDE2_MAX_ANGLE = 180;
// Standard Servo mapping. Command degrees are NOT measured shaft angles.
const int PULSE_MIN_US = MIN_PULSE_WIDTH;
const int PULSE_MAX_US = MAX_PULSE_WIDTH;
const uint32_t TICK_MS = 20, MAX_STEP_MS = 100;
const uint16_t MAX_SPEED_DPS = 360;
const uint8_t LINE_SIZE = 48;
// Startup LOW pins. Guide pins must not reuse belt/main-servo pins.
const uint8_t INACTIVE_PINS[] = {2, 3, 5, 6, 12, 13};
const int PWM_LIMIT = 192;
const uint32_t MAX_RUN_MS = 10000UL, RESTART_GAP_MS = 1000UL;
const bool MAIN_INVERT_OUTPUT = false, AUX_INVERT_OUTPUT = false;
struct BeltState {
  uint8_t ia, ib;
  bool reverseAllowed, invertOutput, hasStopped;
  int output, pending;
  uint32_t startedAt, stoppedAt;
};

BeltState belts[2];

struct Guide {
  Servo servo;
  int pin, minAngle, maxAngle;
  bool valid, known, moving;
  int32_t target, output, openAngle, sortAngle; // Milli command-degrees.
  uint32_t lastTick;
};
Guide guides[2];
Guide mainServos[2]; // Four Servo objects total; none attaches at startup.
uint16_t mainSpeedDps[2] = {MAIN_DEFAULT_SPEED_DPS, MAIN_DEFAULT_SPEED_DPS};
uint16_t speedDps = DEFAULT_SPEED_DPS;
bool stopped = false;
char inputLine[LINE_SIZE];
uint8_t inputLength = 0;
bool discardLine = false;

void printBeltName(uint8_t index) {
  Serial.print(index == 0 ? F("MAIN") : F("AUX"));
}

void writeBelt(uint8_t index) {
  BeltState &belt = belts[index];
  // Disable both inputs before choosing an output polarity.
  analogWrite(belt.ia, 0);
  analogWrite(belt.ib, 0);
  const int value = belt.invertOutput ? -belt.output : belt.output;
  if (value > 0) analogWrite(belt.ia, value);
  else if (value < 0) analogWrite(belt.ib, -value);
}

void stopBelt(uint8_t index) {
  BeltState &belt = belts[index];
  if (belt.output != 0) {
    belt.hasStopped = true;
    belt.stoppedAt = millis();
  }
  belt.output = 0;
  belt.pending = 0;
  writeBelt(index);
}

void startBelt(uint8_t index, int value) {
  belts[index].output = value;
  belts[index].pending = 0;
  belts[index].startedAt = millis();
  writeBelt(index);
}

void printBeltStatus(uint8_t index) {
  const BeltState &belt = belts[index];
  printBeltName(index);
  Serial.print(F(" OUTPUT_PWM=")); Serial.print(belt.output);
  Serial.print(F(" PENDING_PWM=")); Serial.print(belt.pending);
  Serial.print(F(" RUN_MS="));
  Serial.println(belt.output == 0 ? 0UL : (uint32_t)(millis() - belt.startedAt));
}

void requestBelt(uint8_t index, int value) {
  BeltState &belt = belts[index];
  if (value < -PWM_LIMIT || value > PWM_LIMIT || (!belt.reverseAllowed && value < 0)) {
    Serial.println(F("ERROR: belt direction/PWM rejected; outputs unchanged"));
    return;
  }
  if (value == 0) {
    stopBelt(index);
    printBeltStatus(index);
    return;
  }
  if (stopped) {
    Serial.println(F("ERROR: stop latched; send resume then a NEW belt command"));
    return;
  }
  if (belt.output != 0) {
    if ((belt.output > 0) == (value > 0)) {
      // Same-direction speed changes do not extend the run limit.
      belt.output = value;
      writeBelt(index);
      printBeltStatus(index);
      return;
    }
    stopBelt(index);
  }
  if (belt.hasStopped && (uint32_t)(millis() - belt.stoppedAt) < RESTART_GAP_MS) {
    belt.pending = value;
    printBeltName(index);
    Serial.println(F(" QUEUED: waiting for 1000ms output-off gap; 0 cancels"));
  } else {
    startBelt(index, value);
  }
  printBeltStatus(index);
}

void serviceBelts() {
  if (stopped) return;
  for (uint8_t i = 0; i < 2; ++i) {
    BeltState &belt = belts[i];
    const uint32_t now = millis();
    if (belt.output != 0 && (uint32_t)(now - belt.startedAt) >= MAX_RUN_MS) {
      stopBelt(i);
      printBeltName(i);
      Serial.println(F(" AUTO_OFF: run limit; send a new start command"));
    } else if (belt.output == 0 && belt.pending != 0 &&
               (uint32_t)(now - belt.stoppedAt) >= RESTART_GAP_MS) {
      const int value = belt.pending;
      startBelt(i, value);
      printBeltStatus(i);
    }
  }
}


void printAngle(int32_t value) {
  if (value < 0) { Serial.print(F("UNSET")); return; }
  Serial.print(value / 1000L);
  Serial.print('.');
  const uint16_t fraction = value % 1000L;
  if (fraction < 100) Serial.print('0');
  if (fraction < 10) Serial.print('0');
  Serial.print(fraction);
}

bool pinIsFree(int pin) {
  if (pin < 2 || pin >= NUM_DIGITAL_PINS) return false;
  for (uint8_t i = 0; i < sizeof(INACTIVE_PINS); ++i) {
    if (pin == INACTIVE_PINS[i]) return false;
  }
  return true;
}

void mainStatus(uint8_t index) {
  Guide &g = mainServos[index];
  Serial.print(F("S")); Serial.print(index + 1);
  Serial.print(F(" PIN=")); Serial.print(g.pin);
  Serial.print(F(" VALID=")); Serial.print(g.valid ? 1 : 0);
  Serial.print(F(" SIGNAL=")); Serial.print(g.servo.attached() ? F("ON") : F("OFF"));
  Serial.print(F(" TARGET_CMD=")); printAngle(g.known ? g.target : -1);
  Serial.print(F(" OUTPUT_CMD=")); printAngle(g.known ? g.output : -1);
  Serial.print(F(" MOVING_CMD=")); Serial.print(g.moving ? 1 : 0);
  Serial.print(F(" SPEED_CMD_DPS=")); Serial.print(mainSpeedDps[index]);
  Serial.print(F(" RANGE=")); Serial.print(g.minAngle);
  Serial.print(F("..")); Serial.print(g.maxAngle);
  Serial.println(F(" (physical position unmeasured)"));
}

void status() {
  printBeltStatus(0); printBeltStatus(1);
  Serial.print(F("STOP_LATCH=")); Serial.print(stopped ? 1 : 0);
  Serial.print(F(" SPEED_CMD_DPS=")); Serial.println(speedDps);
  for (uint8_t i = 0; i < 2; ++i) {
    Guide &g = guides[i];
    Serial.print(F("G")); Serial.print(i + 1);
    Serial.print(F(" PIN=")); Serial.print(g.pin);
    Serial.print(F(" VALID=")); Serial.print(g.valid ? 1 : 0);
    Serial.print(F(" SIGNAL=")); Serial.print(g.servo.attached() ? F("ON") : F("OFF"));
    Serial.print(F(" TARGET_CMD=")); printAngle(g.known ? g.target : -1);
    Serial.print(F(" OUTPUT_CMD=")); printAngle(g.known ? g.output : -1);
    Serial.print(F(" MOVING_CMD=")); Serial.print(g.moving ? 1 : 0);
    Serial.print(F(" RANGE=")); Serial.print(g.minAngle);
    Serial.print(F("..")); Serial.print(g.maxAngle);
    Serial.print(F(" OPEN_CMD=")); printAngle(g.openAngle);
    Serial.print(F(" SORT_CMD=")); printAngle(g.sortAngle);
    Serial.println(F(" (physical position unmeasured)"));
  }
  mainStatus(0); mainStatus(1);
}

void writeAxis(Guide &g) {
  const int pulse = PULSE_MIN_US +
    (int)(g.output * (PULSE_MAX_US - PULSE_MIN_US) / 180000L);
  // Global Servo objects have zero-initialized min/max before first attach.
  // Cache the explicit target BEFORE attaching: no automatic 90deg command.
  g.servo.writeMicroseconds(pulse);
  if (!g.servo.attached()) g.servo.attach(g.pin, PULSE_MIN_US, PULSE_MAX_US);
}

void writeOutput(uint8_t index) { writeAxis(guides[index]); }

bool checkMainTarget(uint8_t index, int32_t target) {
  Guide &g = mainServos[index];
  if (stopped) {
    Serial.println(F("ERROR: stop latched; send resume then a NEW servo command")); return false;
  }
  if (!g.valid) {
    Serial.println(F("ERROR: main-servo pin/range configuration conflict")); return false;
  }
  if (target < (int32_t)g.minAngle * 1000L || target > (int32_t)g.maxAngle * 1000L) {
    Serial.println(F("ERROR: main-servo target outside range; no targets changed")); return false;
  }
  return true;
}

bool checkTarget(uint8_t index, int32_t target) {
  Guide &g = guides[index];
  if (stopped) {
    Serial.println(F("ERROR: stopped/detached; send resume, then a NEW target")); return false;
  }
  if (!g.valid) {
    Serial.println(F("ERROR: guide pin UNSET/reserved/duplicate or invalid range; edit settings"));
    return false;
  }
  if (target < (int32_t)g.minAngle * 1000L || target > (int32_t)g.maxAngle * 1000L) {
    Serial.println(F("ERROR: target outside guide range; no targets changed")); return false;
  }
  return true;
}

void moveAxis(Guide &g, int32_t target, uint16_t speed, char label, uint8_t index) {
  const bool first = !g.known || !g.servo.attached();
  g.target = target;
  g.known = true;
  g.lastTick = millis();
  if (first || speed == 0) {
    g.output = target;
    g.moving = false;
    writeAxis(g);
    if (first) {
      Serial.print(label); Serial.print(index + 1);
      Serial.println(F(" FIRST_TARGET: physical start unknown; first movement cannot be speed-limited"));
    }
  } else {
    g.moving = g.output != target;
  }
}

void moveGuide(uint8_t index, int32_t target) {
  moveAxis(guides[index], target, speedDps, 'G', index);
}

void moveMain(uint8_t index, int32_t target) {
  moveAxis(mainServos[index], target, mainSpeedDps[index], 'S', index);
}

void stopAxis(Guide &g, bool release) {
  g.moving = false;
  if (g.known) g.target = g.output;
  if (release) {
    if (g.servo.attached()) g.servo.detach();
    if (g.valid) digitalWrite(g.pin, LOW);
    g.known = false;
  }
}

void stopCommands(bool release) {
  // Cancel motor outputs/pending starts before any serial message.
  stopBelt(0); stopBelt(1);
  stopped = true;
  for (uint8_t i = 0; i < 2; ++i) {
    stopAxis(guides[i], release);
    stopAxis(mainServos[i], release);
  }
  Serial.println(release ?
    F("DETACHED: belts OFF, all servo signals OFF; holding torque may disappear; resume needed") :
    F("STOPPED: belts OFF, last servo settings held; not physical emergency stop; resume needed"));
}

void updateAxis(Guide &g, uint16_t speed, char label, uint8_t index) {
  if (!g.moving) return;
  const uint32_t now = millis();
  uint32_t elapsed = now - g.lastTick;
  if (elapsed < TICK_MS) return;
  g.lastTick = now;
  if (elapsed > MAX_STEP_MS) elapsed = MAX_STEP_MS;
  const int32_t step = (int32_t)speed * elapsed;
  const int32_t distance = g.target - g.output;
  if (distance >= -step && distance <= step) {
    g.output = g.target; g.moving = false;
  } else {
    g.output += distance > 0 ? step : -step;
  }
  writeAxis(g);
  if (!g.moving) {
    Serial.print(label); Serial.print(index + 1);
    Serial.println(F(" COMMAND_REACHED: physical position unverified"));
  }
}

void updateMotion() {
  if (stopped) return;
  for (uint8_t i = 0; i < 2; ++i) {
    updateAxis(guides[i], speedDps, 'G', i);
    updateAxis(mainServos[i], mainSpeedDps[i], 'S', i);
  }
}

void setMainSpeed(uint8_t index, uint16_t speed) {
  Guide &g = mainServos[index];
  mainSpeedDps[index] = speed;
  g.lastTick = millis();
  if (!stopped && g.moving && speed == 0) {
    g.output = g.target; g.moving = false; writeAxis(g);
  }
}

bool number(const char *text, long &value) {
  if (!text || !*text) return false;
  const char *p = text;
  if (*p == '+' || *p == '-') ++p;
  uint8_t digits = 0;
  while (*p >= '0' && *p <= '9') { ++p; ++digits; }
  if (digits == 0 || digits > 3 || *p) return false;
  value = strtol(text, NULL, 10);
  return true;
}

void help() {
  Serial.println(F("2 BELTS + 4 SERVOS: 115200 baud + Newline; one command per line"));
  Serial.println(F("m128 / m 128 / m0 : MAIN forward PWM 0..192 / OFF"));
  Serial.println(F("b128 / b-128 / b0 : AUX +/-PWM -192..192 / OFF"));
  Serial.println(F("Belts: manual command only; 10s run limit; 1s OFF gap before reverse/restart"));
  Serial.println(F("s1 90 / s2 45 / s1 +1 / s2 -5 : MAIN servos D12/D13"));
  Serial.println(F("v1 220 / v2 60 / v220 : MAIN command speed, v0=immediate"));
  Serial.println(F("srange1 20 160 / srange2 30 150 : MAIN software limits"));
  Serial.println(F("o1 / o2 : detach only that MAIN servo; next absolute target reattaches"));
  Serial.println(F("g1 90 / g2 45 : GUIDE absolute command angle"));
  Serial.println(F("g1 +1 / g1 -5 / g2 +5 : relative to current TARGET"));
  Serial.println(F("both 90 : both guides, explicit request only"));
  Serial.println(F("speed 60 / speed 150 / speed 0 : GUIDES command deg/s, 0=native"));
  Serial.println(F("setopen1 / setsort1 / setopen2 / setsort2 : save TARGET in RAM"));
  Serial.println(F("open1 / sort1 / open2 / sort2 / allopen"));
  Serial.println(F("route1=sort1+open2; route2=open1+sort2; route3=allopen; hold=allopen"));
  Serial.println(F("range1 10 150 / range2 20 140 : software limits, no auto-movement"));
  Serial.println(F("stop or ! : latch and hold last output; resume : allow NEW requests"));
  Serial.println(F("detach : latch and remove signals; resume then absolute target to reattach"));
  Serial.println(F("status or p / help; no EEPROM or automatic route/belt cycle"));
  Serial.println(F("First target after boot/detach: shaft position unknown, ramp cannot protect first move"));
}

bool setPair(int32_t first, int32_t second) {
  // Validate BOTH before either guide changes.
  if (!checkTarget(0, first) || !checkTarget(1, second)) return false;
  moveGuide(0, first);
  moveGuide(1, second);
  return true;
}

bool usePosition(uint8_t index, bool sorting) {
  const int32_t target = sorting ? guides[index].sortAngle : guides[index].openAngle;
  if (target < 0) { Serial.println(F("ERROR: required position not registered")); return false; }
  if (!checkTarget(index, target)) return false;
  moveGuide(index, target);
  return true;
}

void handleLine(char *line) {
  char *context = NULL;
  char *cmd = strtok_r(line, " \t", &context);
  if (!cmd) return;
  char *a = strtok_r(NULL, " \t", &context);
  char *b = strtok_r(NULL, " \t", &context);
  if (strtok_r(NULL, " \t", &context)) {
    Serial.println(F("ERROR: too many arguments")); return;
  }
  for (char *p = cmd; *p; ++p) {
    if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
  }
  Serial.print(F("REQUEST: ")); Serial.print(cmd);
  if (a) { Serial.print(' '); Serial.print(a); }
  if (b) { Serial.print(' '); Serial.print(b); }
  Serial.println(F(""));
  const bool beltCommand = (cmd[0] == 'm' || cmd[0] == 'b') &&
    (cmd[1] == '\0' || cmd[1] == '+' || cmd[1] == '-' ||
     (cmd[1] >= '0' && cmd[1] <= '9'));
  if (beltCommand) {
    const char *valueText = cmd[1] ? cmd + 1 : a;
    long value = 0;
    if ((cmd[1] && a) || b || !number(valueText, value)) {
      Serial.println(F("ERROR: use m128 / m 128 / b-128 / b0")); return;
    }
    requestBelt(cmd[0] == 'm' ? 0 : 1, (int)value);
    return;
  }
  if (!a && !b) {
    if (!strcmp(cmd, "help")) { help(); return; }
    if (!strcmp(cmd, "status") || !strcmp(cmd, "p")) { status(); return; }
    if (!strcmp(cmd, "stop")) { stopCommands(false); status(); return; }
    if (!strcmp(cmd, "detach")) { stopCommands(true); status(); return; }
    if (!strcmp(cmd, "o1") || !strcmp(cmd, "o2")) {
      const uint8_t i = cmd[1] - '1';
      stopAxis(mainServos[i], true);
      Serial.println(F("MAIN_SERVO_DETACHED: holding torque may disappear"));
      mainStatus(i); return;
    }
    if (!strcmp(cmd, "resume")) {
      stopped = false;
      Serial.println(F("RESUMED: no old target restarted; send a NEW movement command"));
      status(); return;
    }
    for (uint8_t i = 0; i < 2; ++i) {
      const bool one = i == 0;
      if (!strcmp(cmd, one ? "setopen1" : "setopen2") ||
          !strcmp(cmd, one ? "setsort1" : "setsort2")) {
        if (!guides[i].known) {
          Serial.println(F("ERROR: send an absolute angle for this guide first")); return;
        }
        if (cmd[3] == 'o') guides[i].openAngle = guides[i].target;
        else guides[i].sortAngle = guides[i].target;
        Serial.println(F("SAVED_TARGET_IN_RAM: not a physical position measurement"));
        status(); return;
      }
      if (!strcmp(cmd, one ? "open1" : "open2")) {
        if (usePosition(i, false)) status(); return;
      }
      if (!strcmp(cmd, one ? "sort1" : "sort2")) {
        if (usePosition(i, true)) status(); return;
      }
    }
    const bool route1 = !strcmp(cmd, "route1");
    const bool route2 = !strcmp(cmd, "route2");
    if (route1 || route2 || !strcmp(cmd, "route3") ||
        !strcmp(cmd, "allopen") || !strcmp(cmd, "hold")) {
      const int32_t first = route1 ? guides[0].sortAngle : guides[0].openAngle;
      const int32_t second = route2 ? guides[1].sortAngle : guides[1].openAngle;
      if (first < 0 || second < 0) {
        Serial.println(F("ERROR: required route positions not registered; neither guide changed"));
        return;
      }
      if (setPair(first, second)) {
        Serial.println(F("ROUTE_TARGETS_SET: belts unchanged; no automatic start; readiness unverified"));
        status();
      }
      return;
    }
  }
  long value = 0, high = 0;
  const bool guideAngle = !strcmp(cmd, "g1") || !strcmp(cmd, "g2");
  const bool mainAngle = !strcmp(cmd, "s1") || !strcmp(cmd, "s2");
  if ((guideAngle || mainAngle) && a && !b) {
    if (!number(a, value)) { Serial.println(F("ERROR: use integer angle or signed offset")); return; }
    const uint8_t i = cmd[1] - '1';
    Guide &g = mainAngle ? mainServos[i] : guides[i];
    const bool relative = *a == '+' || *a == '-';
    if (relative && !g.known) {
      Serial.println(F("ERROR: start unknown; send an absolute target first")); return;
    }
    const int32_t target = (relative ? g.target : 0) + (int32_t)value * 1000L;
    const bool accepted = mainAngle ? checkMainTarget(i, target) : checkTarget(i, target);
    if (accepted) {
      if (mainAngle) moveMain(i, target); else moveGuide(i, target);
      status();
    }
    return;
  }
  if (cmd[0] == 'v') {
    if ((!strcmp(cmd, "v1") || !strcmp(cmd, "v2")) && a && !b &&
        number(a, value) && value >= 0 && value <= MAX_SPEED_DPS) {
      const uint8_t i = cmd[1] - '1';
      setMainSpeed(i, (uint16_t)value); mainStatus(i); return;
    }
    if (!a && !b && number(cmd + 1, value) && value >= 0 && value <= MAX_SPEED_DPS) {
      setMainSpeed(0, (uint16_t)value); setMainSpeed(1, (uint16_t)value);
      mainStatus(0); mainStatus(1); return;
    }
    Serial.println(F("ERROR: v1 SPEED / v2 SPEED / v0..v360")); return;
  }
  if (!strcmp(cmd, "both") && a && !b) {
    if (!number(a, value) || value < 0 || value > 180) {
      Serial.println(F("ERROR: both needs an absolute angle 0..180")); return;
    }
    if (setPair((int32_t)value * 1000L, (int32_t)value * 1000L)) status();
    return;
  }
  if (!strcmp(cmd, "speed") && a && !b) {
    if (!number(a, value) || value < 0 || value > MAX_SPEED_DPS) {
      Serial.println(F("ERROR: speed must be 0..360 command-deg/s")); return;
    }
    speedDps = (uint16_t)value;
    for (uint8_t i = 0; i < 2; ++i) {
      guides[i].lastTick = millis();
      if (!stopped && guides[i].moving && speedDps == 0) {
        guides[i].output = guides[i].target;
        guides[i].moving = false;
        writeOutput(i);
      }
    }
    status(); return;
  }
  const bool mainRange = !strcmp(cmd, "srange1") || !strcmp(cmd, "srange2");
  const bool guideRange = !strcmp(cmd, "range1") || !strcmp(cmd, "range2");
  if ((guideRange || mainRange) && a && b) {
    const uint8_t i = cmd[mainRange ? 6 : 5] - '1';
    if (!number(a, value) || !number(b, high) || value < 0 || high > 180 || value >= high) {
      Serial.println(F("ERROR: range requires 0 <= min < max <= 180")); return;
    }
    Guide &g = mainRange ? mainServos[i] : guides[i];
    if (g.known && (g.output < value * 1000L || g.output > high * 1000L ||
                    g.target < value * 1000L || g.target > high * 1000L)) {
      Serial.println(F("ERROR: current setting outside new range; move inside or detach first"));
      return;
    }
    g.minAngle = (int)value; g.maxAngle = (int)high;
    // Saved positions remain in RAM; recall validates them against the NEW limits.
    status(); return;
  }
  Serial.println(F("ERROR: invalid command/arguments; use help; targets unchanged"));
}

void setup() {
  // All motors/known servo pins LOW; four servos remain detached at startup.
  for (uint8_t i = 0; i < sizeof(INACTIVE_PINS); ++i) {
    digitalWrite(INACTIVE_PINS[i], LOW);
    pinMode(INACTIVE_PINS[i], OUTPUT);
  }
  for (uint8_t i = 0; i < 2; ++i) {
    belts[i].output = belts[i].pending = 0;
    belts[i].hasStopped = false;
    belts[i].startedAt = belts[i].stoppedAt = 0;
  }
  belts[0].ia = 2; belts[0].ib = 3;
  belts[0].reverseAllowed = false; belts[0].invertOutput = MAIN_INVERT_OUTPUT;
  belts[1].ia = 5; belts[1].ib = 6;
  belts[1].reverseAllowed = true; belts[1].invertOutput = AUX_INVERT_OUTPUT;
  guides[0].pin = GUIDE1_PIN; guides[1].pin = GUIDE2_PIN;
  guides[0].minAngle = GUIDE1_MIN_ANGLE; guides[0].maxAngle = GUIDE1_MAX_ANGLE;
  guides[1].minAngle = GUIDE2_MIN_ANGLE; guides[1].maxAngle = GUIDE2_MAX_ANGLE;
  const bool duplicate = GUIDE1_PIN >= 0 && GUIDE1_PIN == GUIDE2_PIN;
  for (uint8_t i = 0; i < 2; ++i) {
    Guide &g = guides[i];
    g.valid = pinIsFree(g.pin) && !duplicate &&
      g.pin != MAIN_SERVO1_PIN && g.pin != MAIN_SERVO2_PIN &&
      g.minAngle >= 0 && g.minAngle < g.maxAngle && g.maxAngle <= 180;
    g.openAngle = g.sortAngle = -1;
    if (g.valid) {
      digitalWrite(g.pin, LOW); pinMode(g.pin, OUTPUT);
    }
  }
  mainServos[0].pin = MAIN_SERVO1_PIN; mainServos[1].pin = MAIN_SERVO2_PIN;
  mainServos[0].minAngle = MAIN1_MIN_ANGLE; mainServos[0].maxAngle = MAIN1_MAX_ANGLE;
  mainServos[1].minAngle = MAIN2_MIN_ANGLE; mainServos[1].maxAngle = MAIN2_MAX_ANGLE;
  for (uint8_t i = 0; i < 2; ++i) {
    Guide &g = mainServos[i];
    const bool motorPin = g.pin == 2 || g.pin == 3 || g.pin == 5 || g.pin == 6;
    g.valid = g.pin >= 2 && g.pin < NUM_DIGITAL_PINS && !motorPin &&
      MAIN_SERVO1_PIN != MAIN_SERVO2_PIN &&
      g.pin != GUIDE1_PIN && g.pin != GUIDE2_PIN &&
      g.minAngle >= 0 && g.minAngle < g.maxAngle && g.maxAngle <= 180;
    g.openAngle = g.sortAngle = -1; // Not used by manual main-servo commands.
    if (g.valid) { digitalWrite(g.pin, LOW); pinMode(g.pin, OUTPUT); }
    if (mainSpeedDps[i] > MAX_SPEED_DPS) mainSpeedDps[i] = 220;
  }
  Serial.begin(115200);
  Serial.println(F("GUIDE_BELT_TEST v2: MAIN=2,3 AUX=5,6 S1=12 S2=13; no auto start"));
  if (speedDps > MAX_SPEED_DPS) {
    speedDps = 60;
    Serial.println(F("CONFIG_ERROR: default speed invalid; using 60 command-deg/s"));
  }
  for (uint8_t i = 0; i < 2; ++i) {
    if (!guides[i].valid) {
      Serial.print(F("CONFIG_ERROR G")); Serial.print(i + 1);
      Serial.println(F(": pin UNSET/reserved/duplicate or angle range invalid; output disabled"));
    }
  }
  for (uint8_t i = 0; i < 2; ++i) {
    if (!mainServos[i].valid) {
      Serial.print(F("CONFIG_ERROR S")); Serial.print(i + 1);
      Serial.println(F(": pin/range configuration conflict; output disabled"));
    }
  }
  help();
  status();
}

void loop() {
  serviceBelts();
  for (uint8_t n = 0; n < 16 && Serial.available() > 0; ++n) {
    const char c = (char)Serial.read();
    if (c == '!') {
      stopCommands(false); inputLength = 0; discardLine = true;
    } else if (c == '\r' || c == '\n') {
      if (!discardLine && inputLength) {
        inputLine[inputLength] = '\0'; handleLine(inputLine);
      }
      inputLength = 0; discardLine = false;
    } else if (!discardLine) {
      if ((c < 32 && c != '\t') || inputLength >= LINE_SIZE - 1) {
        stopCommands(false); inputLength = 0; discardLine = true;
        Serial.println(F("ERROR: invalid/overlong input; line discarded and stop latched"));
      } else inputLine[inputLength++] = c;
    }
  }
  serviceBelts();
  updateMotion();
}
