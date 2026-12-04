// Integrated LIVE-only repetition. No PC-issued automatic START/CLEAR and no
// fabricated VERIFYEMPTY/operator acknowledgement. Counters remain MAIN-owned.
struct ContinuousState {
  bool enabled, carryMain, reported;
  uint32_t readyAt, reportedPassage;
  uint8_t reportedPhase;
  bool reportedEnabled, reportedInput;
  char reportedSession[17];
};
ContinuousState continuous = {};
enum ContinuousPhase : uint8_t { RUN_IDLE, RUN_WAIT_PRODUCT, RUN_PROCESSING, RUN_AUX_WAIT, RUN_CLEAR_WAIT };
bool continuousWaitingForInput() {
  return continuous.enabled && MainCore::state == MainCore::SEEK_TOP && !MainCore::cycle.id;
}
bool continuousKeepsMainOn() {
  return continuous.enabled && (MainCore::state == MainCore::RUN_AUX_FINISH_WAIT ||
      (MainCore::state == MainCore::RUN_SENSOR_CLEAR_WAIT && continuous.carryMain));
}
bool continuousEmptyMotion() {
  return continuousWaitingForInput() || continuousKeepsMainOn();
}
uint32_t continuousMotionAge(uint32_t now) {
  // A long empty-belt wait must not consume the following TOP move's watchdog.
  // motorAt still records the actual PWM-on time used by every transport clock.
  return MainCore::elapsedMs(now, continuous.enabled && MainCore::state == MainCore::TOP_DELAY ?
      MainCore::cycle.topEdge : MainCore::motorAt);
}
void continuousCancel() {
  continuous.enabled = false; continuous.carryMain = false;
}
ContinuousPhase continuousPhase() {
  if (!continuous.enabled) return RUN_IDLE;
  if (continuousWaitingForInput()) return RUN_WAIT_PRODUCT;
  if (MainCore::state == MainCore::RUN_AUX_FINISH_WAIT) return RUN_AUX_WAIT;
  if (MainCore::state == MainCore::RUN_SENSOR_CLEAR_WAIT) return RUN_CLEAR_WAIT;
  return RUN_PROCESSING;
}
void continuousReport(bool force) {
  const ContinuousPhase phase = continuousPhase();
  const bool input = continuousWaitingForInput();
  if (!force && continuous.reported && continuous.reportedEnabled == continuous.enabled &&
      continuous.reportedInput == input && continuous.reportedPhase == phase &&
      continuous.reportedPassage == MainCore::cycle.id &&
      !strcmp(continuous.reportedSession, MainCore::session)) return;
  const char *name = phase == RUN_WAIT_PRODUCT ? "WAIT_PRODUCT" : phase == RUN_PROCESSING ? "PROCESSING" :
      phase == RUN_AUX_WAIT ? "AUX_FINISH_WAIT" : phase == RUN_CLEAR_WAIT ? "SENSOR_CLEAR_WAIT" : "IDLE";
  LINK_LOG("RUN_STATUS V=1 ENABLED=%u INPUT_ALLOWED=%u PHASE=%s SESSION=%s PASSAGE=%lu",
           continuous.enabled, input, name, MainCore::session, MainCore::cycle.id);
  continuous.reported = true; continuous.reportedEnabled = continuous.enabled;
  continuous.reportedInput = input; continuous.reportedPhase = phase;
  continuous.reportedPassage = MainCore::cycle.id;
  strcpy(continuous.reportedSession, MainCore::session);
}
void continuousWaitClear(bool carryMain) {
  continuous.carryMain = carryMain; continuous.readyAt = millis();
  MainCore::cycle.request = 0;
  MainCore::enter(MainCore::RUN_SENSOR_CLEAR_WAIT);
  LINK_LOG("CONTINUOUS_SEQUENCE_FINISHED PASSAGE=%lu PHYSICAL_EXIT=UNVERIFIED INPUT_ALLOWED=0 DB_SAVED=SEPARATE",
           MainCore::cycle.id);
}
bool continuousFinishMain() {
  if (!continuous.enabled) return false;
  MainCore::cycle.request = 0;
  if (MainCore::state == MainCore::TRANSFER_AUX) {
    // Main delivery time ends here; keep the empty MAIN belt turning while AUX
    // owns this one product. Additional TOP input still faults the whole cycle.
    MainCore::enter(MainCore::RUN_AUX_FINISH_WAIT);
    LINK_LOG("MAIN_TRANSFER_WINDOW_DONE PASSAGE=%lu MAIN_PWM_RETAINED=%u PHYSICAL_TRANSFER=UNVERIFIED INPUT_ALLOWED=0",
             MainCore::cycle.id, MainCore::motorOutput);
  } else {
    MainCore::stopMotor();
    LINK_LOG("MAIN_SEQUENCE_DONE PASSAGE=%lu ROUTE=%s DEFECT_BITS=%u SIMULATED=%u",
             MainCore::cycle.id, MainCore::routeName(), MainCore::cycle.defects, MainCore::cycle.simulated);
    // A documented S1 beam crossing already ignored during the stopped ejection
    // is not a new product after that same ejection finishes. Later edges fault.
    if (MainCore::cycle.route == MainCore::CAMERA_OK && MainAuxSettings::S1_INTERFERENCE_SENSOR == 0 &&
        MainCore::lastS1IgnoredBeamSequence == MainCore::sensors[0].sequence)
      MainCore::topConsumed = MainCore::sensors[0].sequence;
    continuousWaitClear(false);
  }
  return true;
}
void continuousAdvance() {
  if (!continuous.enabled || MainCore::state != MainCore::RUN_SENSOR_CLEAR_WAIT) return;
  const bool ready = handoff.phase == NONE && AuxCore::auxIsReady() &&
      MainCore::homeReady(0) && MainCore::homeReady(1) &&
      MainCore::clearSensor(0) && MainCore::clearSensor(1) &&
      !MainCore::axes[0].moving && !MainCore::axes[1].moving &&
      (continuous.carryMain ? MainCore::motorOutput == MainCore::pwm : !MainCore::motorOutput);
  if (!ready) {
    if (MainCore::elapsedMs(millis(), continuous.readyAt) >= MainAuxSettings::CONTINUOUS_READY_TIMEOUT_MS)
      haltAll(true, "CONTINUOUS_NEXT_NOT_READY");
    return;
  }
  if (MainCore::nextCycle == 0xffffffffUL || MainCore::nextRequest == 0xffffffffUL) {
    haltAll(true, "ID_COUNTER_EXHAUSTED"); return;
  }
  const bool carryMain = continuous.carryMain;
  MainCore::cycle = MainCore::Cycle{}; // nextCycle/nextRequest/SESSION are retained.
  continuous.carryMain = false;
  MainCore::lastReason = "CONTINUOUS_NEXT_READY";
  if (carryMain) {
    MainCore::topConsumed = MainCore::sensors[0].sequence;
    MainCore::sideBaseline = MainCore::sensors[1].sequence;
    MainCore::enter(MainCore::SEEK_TOP);
    LINK_LOG("INPUT_ALLOWED=1 one product only; MAIN_PWM_CONTINUED=1 PHYSICAL_EXIT=UNVERIFIED");
  } else MainCore::requestMove(MainCore::TO_TOP);
}
