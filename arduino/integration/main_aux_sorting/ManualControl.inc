// Included inside MainAux; original MAIN/AUX algorithms and presets stay intact.
const uint32_t MANUAL_MAX_MS = 5000UL, MANUAL_HEARTBEAT_MS = 2500UL;
struct ManualState {
  bool active, outputStarted;
  uint8_t kind; // 1=MAIN, 2=AUX, 3=SERVO
  uint32_t token, acceptedAt, outputAt, duration;
  int value;
  char session[17];
  const char *result;
};
ManualState manual = {};
const char *manualKind() {
  return manual.kind == 1 ? "MAIN" : manual.kind == 2 ? "AUX" : manual.kind == 3 ? "SERVO" : "IDLE";
}
void manualStatus() {
  LINK_LOG("MANUAL_STATUS V=1 SESSION=%s TOKEN=%lu ACTIVE=%u KIND=%s RESULT=%s S1=%d S2=%d S3=%d MAX_MS=5000",
    MainCore::session[0] ? MainCore::session : "UNSET", manual.token, manual.active,
    manualKind(), manual.result ? manual.result : "READY",
    MainCore::axes[0].known ? (int)(MainCore::axes[0].target / 1000) : -1,
    MainCore::axes[1].known ? (int)(MainCore::axes[1].target / 1000) : -1,
    AuxCore::guide.known ? (int)(AuxCore::guide.target / 1000) : -1);
}
void finishManual() {
  manual.active = false; manual.result = "DONE";
  LINK_LOG("MANUAL_DONE SESSION=%s TOKEN=%lu KIND=%s PHYSICAL=UNMEASURED", manual.session, manual.token, manualKind());
  manualStatus();
}
bool dispatchManual(char **t, uint8_t n) {
  if (strcmp(t[0], "MANUAL")) return false;
  uint32_t token = 0, value = 0, amount = 0;
  if (n != 6 || !MainCore::number(t[2], 0xffffffffUL, token) || !token ||
      strcmp(t[1], MainCore::session) || !MainCore::externalSessionBound) {
    LINK_LOG("REJECT MANUAL_CONTEXT_OR_ARGUMENTS"); return true;
  }
  if (manual.active || MainCore::liveMode || MainCore::state != MainCore::IDLE || MainCore::cycle.id ||
      handoff.phase != NONE || !allOutputsOff() || !AuxCore::auxIsReady() ||
      !MainCore::heartbeatSeen || MainCore::elapsedMs(millis(), MainCore::lastHeartbeat) >= MANUAL_HEARTBEAT_MS) {
    LINK_LOG("REJECT MANUAL_REQUIRES_IDLE_BENCH_EMPTY_RECOVERY_FRESH_PING"); return true;
  }
  if (!strcmp(manual.session, t[1]) && token <= manual.token) {
    LINK_LOG("REJECT MANUAL_DUPLICATE_OR_OLD_TOKEN"); return true;
  }
  const uint8_t kind = !strcmp(t[3], "MAIN") ? 1 : !strcmp(t[3], "AUX") ? 2 : !strcmp(t[3], "SERVO") ? 3 : 0;
  const bool negative = kind == 2 && t[4][0] == '-';
  if (!kind || !MainCore::number(t[4] + (negative ? 1 : 0), 192, value) ||
      !MainCore::number(t[5], kind == 3 ? 180 : MANUAL_MAX_MS, amount) ||
      (kind == 3 ? (value < 1 || value > 3) : (!value || !amount))) {
    LINK_LOG("REJECT MANUAL_VALUE_RANGE"); return true;
  }
  if ((kind == 1 && MainCore::nextCalibration == 0xffffffffUL) ||
      (kind == 3 && ((value <= 2 && (amount < (uint32_t)MainCore::axes[value-1].minAngle ||
                                   amount > (uint32_t)MainCore::axes[value-1].maxAngle)) ||
                    (value == 3 && (!AuxCore::guideConfigValid() ||
                                   amount < (uint32_t)AuxCore::guide.minDeg || amount > (uint32_t)AuxCore::guide.maxDeg))))) {
    LINK_LOG("REJECT MANUAL_AXIS_RANGE_OR_COUNTER"); return true;
  }
  manual.active = true; manual.outputStarted = false; manual.kind = kind;
  manual.token = token; strcpy(manual.session, t[1]);
  manual.acceptedAt = millis(); manual.duration = amount;
  manual.value = negative ? -(int)value : (int)value; manual.result = "ACCEPTED";
  LINK_LOG("MANUAL_ACK SESSION=%s TOKEN=%lu KIND=%s", manual.session, manual.token, manualKind());
  if (kind == 1) {
    // Reuse the original timed calibration actuator, without writing pwm or T_MOVE2.
    MainCore::calibration = MainCore::Calibration{};
    MainCore::calibration.id = ++MainCore::nextCalibration;
    MainCore::calibration.target = 2; MainCore::calibration.delayMs = amount;
    MainCore::calibration.pwm = (uint8_t)value; MainCore::calibration.reason = "MANUAL";
    if (MainCore::motorHasStopped && MainCore::elapsedMs(millis(), MainCore::motorOffAt) < MainCore::RESTART_GAP_MS)
      MainCore::enter(MainCore::CAL_RESTART_WAIT);
    else MainCore::beginCalibrationOutput();
  } else if (kind == 2) AuxCore::requestBelt(manual.value);
  else if (value <= 2) MainCore::moveAxis((uint8_t)value-1, (int)amount);
  else if (!AuxCore::requestGuide((int32_t)amount * 1000L)) {
    haltAll(true, "MANUAL_GUIDE_REJECTED"); return true;
  }
  manualStatus(); return true;
}
void serviceManual() {
  if (!manual.active) return;
  const uint32_t now = millis();
  if (MainCore::state == MainCore::FAULT || MainCore::state == MainCore::STOPPED || MainCore::liveMode ||
      strcmp(manual.session, MainCore::session)) {
    haltAll(true, "MANUAL_CONTEXT_CHANGED"); return;
  }
  if (!MainCore::heartbeatSeen || MainCore::elapsedMs(now, MainCore::lastHeartbeat) >= MANUAL_HEARTBEAT_MS) {
    haltAll(true, "MANUAL_HEARTBEAT_TIMEOUT"); return;
  }
  if (manual.kind == 1) {
    if (MainCore::calibration.finished && MainCore::state == MainCore::IDLE && !MainCore::motorOutput)
      finishManual();
  } else if (manual.kind == 2) {
    if (!manual.outputStarted && AuxCore::belt.output == manual.value && !AuxCore::belt.pending) {
      manual.outputStarted = true; manual.outputAt = now;
    }
    if (manual.outputStarted && MainCore::elapsedMs(now, manual.outputAt) >= manual.duration) {
      AuxCore::stopBelt(); finishManual();
    } else if ((!manual.outputStarted && MainCore::elapsedMs(now, manual.acceptedAt) >= 2500UL) ||
               (manual.outputStarted && AuxCore::belt.output != manual.value)) {
      haltAll(true, "MANUAL_AUX_OUTPUT_MISMATCH");
    }
  } else if (manual.kind == 3) {
    const bool moving = manual.value <= 2 ? MainCore::axes[manual.value-1].moving : AuxCore::guide.moving;
    if (!moving) finishManual();
    else if (MainCore::elapsedMs(now, manual.acceptedAt) >= 15000UL) haltAll(true, "MANUAL_SERVO_TIMEOUT");
  }
}
