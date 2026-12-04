#include "MainAuxController.h"
#include "Settings.h"
#include <Arduino.h>
#include <Servo.h>
#include <avr/pgmspace.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

// Only the integrated LIVE controller enables continuous operation. The
// maintained standalone MAIN sketch never calls these hooks.
namespace MainAux {
void continuousCancel();
bool continuousFinishMain();
bool continuousEmptyMotion();
bool continuousKeepsMainOn();
bool continuousWaitingForInput();
uint32_t continuousMotionAge(uint32_t now);
}

// Include the maintained originals, rather than copy/rename their algorithms.
// Their namespaced setup/loop are helpers, NOT Arduino entry points.
// Narrow integration-only optical-beam workaround. Standalone MAIN is unchanged.
#define MAIN_AUX_S1_BEAM_GUARD 1
#define MAIN_AUX_LABEL_SIDE_REQUIRED 1
#define MAIN_AUX_CONTINUOUS_RUN 1
namespace MainCore {
#include "../../bench/main_sorting_test/main_sorting_test.ino"
}
#undef MAIN_AUX_S1_BEAM_GUARD
#undef MAIN_AUX_LABEL_SIDE_REQUIRED
#undef MAIN_AUX_CONTINUOUS_RUN
#undef LOG
namespace AuxCore {
#include "../../../sorting/bench/aux_sensorless_main_bridge_D11/aux_sensorless_main_bridge_D11.ino"
}
#undef LOG
#define LINK_LOG(format, ...) MainCore::queueLog_P(PSTR(format), ##__VA_ARGS__)

static_assert(MainCore::MAIN_IA == 2 && MainCore::MAIN_IB == 3 &&
              AuxCore::AUX_IA == 5 && AuxCore::AUX_IB == 6 && AUX_GUIDE_PIN == 11,
              "Review wiring assumptions before changing original pins");
static_assert(MainCore::SERVO_PINS[0] == 12 && MainCore::SERVO_PINS[1] == 13,
              "Review main servo allocation");

namespace MainAux {
// These are MAIN-owned substates of WAIT_AUX_READY/TRANSFER_AUX/WAIT_CLEAR.
// AuxCore only manages its own device sequence; it never releases the next item.
enum Origin : uint8_t { TOP_ORIGIN, SIDE_ORIGIN, UNKNOWN_ORIGIN };
enum Phase : uint8_t { NONE, NEED_SETTINGS, PREPARING, WAIT_MAIN_PWM, AUX_START_DELAY, WAIT_OUTPUT, TRANSFERRING,
                       WAIT_MOTOR_DONE, WAIT_EMPTY, EMPTY_CONFIRMED, ABORTED };
struct Handoff {
  Phase phase;
  Origin origin;
  MainCore::Route route;
  AuxCore::AuxRoute destination;
  uint32_t passage, duration, auxStartDelay;
  char session[17];
  uint8_t missing;
};
Handoff handoff = {};
Origin lastOrigin = UNKNOWN_ORIGIN;
uint32_t transferMs[2] = {MainAuxSettings::TRANSFER_TOP_MS, MainAuxSettings::TRANSFER_SIDE_MS};
int8_t mapping[3] = {MainAuxSettings::LABEL_DESTINATION, MainAuxSettings::PIN_DESTINATION,
                    MainAuxSettings::LENS_DESTINATION};
int8_t txOwner = -1;
bool preferAux = false;

const char *phaseName() {
  switch (handoff.phase) {
    case NONE: return "NONE"; case NEED_SETTINGS: return "NEED_SETTINGS";
    case PREPARING: return "PREPARING"; case WAIT_MAIN_PWM: return "WAIT_MAIN_PWM";
    case AUX_START_DELAY: return "AUX_START_DELAY"; case WAIT_OUTPUT: return "WAIT_AUX_OUTPUT";
    case TRANSFERRING: return "TRANSFERRING"; case WAIT_MOTOR_DONE: return "WAIT_AUX_MOTOR_DONE";
    case WAIT_EMPTY: return "WAIT_OPERATOR_EMPTY"; case EMPTY_CONFIRMED: return "EMPTY_CONFIRMED";
    default: return "ABORTED";
  }
}
const char *originName(Origin o) { return o == TOP_ORIGIN ? "TOP" : o == SIDE_ORIGIN ? "SIDE" : "UNKNOWN"; }
bool active() { return handoff.phase >= NEED_SETTINGS && handoff.phase <= WAIT_EMPTY; }
bool allOutputsOff() {
  return !MainCore::motorOutput && AuxCore::beltIdle() && !AuxCore::guide.moving &&
         !MainCore::axes[0].moving && !MainCore::axes[1].moving;
}
void rememberOrigin() {
  if (MainCore::state == MainCore::WAIT_TOP_RESULT) lastOrigin = TOP_ORIGIN;
  if (MainCore::state == MainCore::WAIT_SIDE_RESULT) lastOrigin = SIDE_ORIGIN;
}
void cancelAux(bool release = false) {
  AuxCore::mainAuxEmergencyCancel();
  if (release) AuxCore::stopAll(true);
  handoff.phase = ABORTED;
}
void manualStatus();
void haltAll(bool fault, const char *reason, bool release = false);
#include "ManualControl.inc"
#include "EnvironmentMonitor.inc"
void haltAll(bool fault, const char *reason, bool release) {
  const bool wasManual = manual.active;
  manual.active = false; if (wasManual) manual.result = "CANCELLED";
  // STOP is not a recovery command for an existing FAULT.
  MainCore::halt(fault || MainCore::state == MainCore::FAULT, reason, release);
  cancelAux(release);
  if (wasManual) manualStatus();
}
#include "EstopInput.inc"
#include "ContinuousRun.inc"
void afterCore(MainCore::State before) {
  if ((MainCore::state == MainCore::FAULT || MainCore::state == MainCore::STOPPED) &&
      MainCore::state != before) cancelAux();
}
int8_t destinationFor(MainCore::Route route) {
  if (route == MainCore::HOLD_ROUTE) return AuxCore::AUX_HOLD;
  if (route == MainCore::LABEL_ROUTE) return mapping[0];
  if (route == MainCore::PIN_ROUTE) return mapping[1];
  if (route == MainCore::LENS_ROUTE) return mapping[2];
  return -1;
}
const char *auxFailure(AuxCore::AuxApiPhase previous) {
  if (previous == AuxCore::API_PREPARING) return "AUX_GUIDE_PREPARE_FAILED";
  if (previous == AuxCore::API_SETTLING) return "AUX_SETTLE_FAILED";
  if (previous == AuxCore::API_WAIT_OUTPUT) return "AUX_OUTPUT_START_FAILED";
  if (previous == AuxCore::API_RUNNING) return "AUX_OUTPUT_INTERRUPTED";
  return "AUX_CANCELLED_OR_STATE_MISMATCH";
}
void service() {
  pollEstop(); // Before every actuator/FSM service; closing NC alone never resumes.
  rememberOrigin();
  const MainCore::State before = MainCore::state;
  MainCore::serviceControl();
  if (MainCore::state == MainCore::IDLE || MainCore::benchEditable()) MainCore::serviceAxes();
  afterCore(before);
  rememberOrigin();
  // The original main waits in WAIT_CLEAR after its transfer has finished.
  // Keep the whole-product guards active while AUX still owns that product.
  if ((active() || handoff.phase == EMPTY_CONFIRMED) &&
      (MainCore::state == MainCore::WAIT_CLEAR || MainCore::state == MainCore::RUN_AUX_FINISH_WAIT)) {
    if (MainCore::sensors[0].sequence != MainCore::topConsumed) {
      haltAll(true, "UNEXPECTED_TOP_REENTRY_DURING_AUX"); return;
    }
    if (MainCore::liveMode && (!MainCore::heartbeatSeen ||
        MainCore::elapsedMs(millis(), MainCore::lastHeartbeat) >= MainCore::LIVE_HEARTBEAT_MS)) {
      haltAll(true, "PC_HEARTBEAT_TIMEOUT"); return;
    }
  }
  const AuxCore::AuxApiPhase oldAux = AuxCore::auxApi.phase;
  AuxCore::auxUpdate();
  serviceManual();
  if (!manual.active && handoff.phase == NONE && !AuxCore::auxIsReady() &&
      MainCore::state != MainCore::STOPPED && MainCore::state != MainCore::FAULT) {
    haltAll(true, "AUX_UNEXPECTED_STATE_WITHOUT_MAIN_REQUEST"); return;
  }
  if (active() && AuxCore::auxApi.phase == AuxCore::API_CANCELLED) {
    haltAll(true, auxFailure(oldAux)); return;
  }
  if (active()) {
    const AuxCore::AuxApiPhase p = AuxCore::auxApi.phase;
    const bool matching =
      (handoff.phase == NEED_SETTINGS && AuxCore::auxIsReady()) ||
      (handoff.phase == PREPARING && (p == AuxCore::API_PREPARING || p == AuxCore::API_SETTLING || p == AuxCore::API_PREPARED)) ||
      ((handoff.phase == WAIT_MAIN_PWM || handoff.phase == AUX_START_DELAY) && p == AuxCore::API_PREPARED) ||
      (handoff.phase == WAIT_OUTPUT && (p == AuxCore::API_WAIT_OUTPUT || p == AuxCore::API_RUNNING)) ||
      ((handoff.phase == TRANSFERRING || handoff.phase == WAIT_MOTOR_DONE) && (p == AuxCore::API_RUNNING || p == AuxCore::API_DONE)) ||
      (handoff.phase == WAIT_EMPTY && p == AuxCore::API_DONE);
    if (!matching) { haltAll(true, "AUX_PHASE_MISMATCH"); return; }
  }
  if (MainCore::state == MainCore::WAIT_AUX_READY && handoff.phase == NONE) {
    handoff = Handoff{}; handoff.phase = NEED_SETTINGS; handoff.origin = lastOrigin;
    handoff.route = MainCore::cycle.route; handoff.passage = MainCore::cycle.id;
    strcpy(handoff.session, MainCore::session); handoff.missing = 255;
    LINK_LOG("LINK_BEGIN SESSION=%s PASSAGE=%lu ORIGIN=%s ROUTE=%s",
             handoff.session, handoff.passage, originName(handoff.origin), MainCore::routeName());
  }
  if (!active()) { continuousAdvance(); return; }
  if (!handoff.passage || handoff.passage != MainCore::cycle.id ||
      strcmp(handoff.session, MainCore::session) || handoff.route != MainCore::cycle.route) {
    haltAll(true, "AUX_CONTEXT_MISMATCH"); return;
  }
  if (handoff.phase == NEED_SETTINGS) {
    const int8_t dest = destinationFor(handoff.route);
    const bool originKnown = handoff.origin != UNKNOWN_ORIGIN;
    const uint32_t duration = originKnown ? transferMs[handoff.origin] : 0;
    const uint8_t missing = (!originKnown ? 1 : 0) | (!duration ? 2 : 0) | (dest < 0 ? 4 : 0);
    if (missing) {
      if (missing != handoff.missing) {
        handoff.missing = missing;
        LINK_LOG("LINK_WAIT_SETTINGS ORIGIN=%s MISSING_BITS=%u: 1=origin 2=time 4=map; NO_OUTPUT",
                 originName(handoff.origin), missing);
      }
      return;
    }
    if (!AuxCore::mainAuxOnClassified(static_cast<AuxCore::AuxRoute>(dest))) {
      haltAll(true, "AUX_PREPARE_REJECTED"); return;
    }
    handoff.destination = static_cast<AuxCore::AuxRoute>(dest); handoff.duration = duration;
    const uint32_t wantedDelay = handoff.origin == TOP_ORIGIN ?
        MainAuxSettings::TOP_AUX_START_DELAY_MS : MainAuxSettings::SIDE_AUX_START_DELAY_MS;
    // Small bench transfers still start AUX as soon as MAIN starts.
    handoff.auxStartDelay = duration > MainAuxSettings::MIN_AUX_BEFORE_ARRIVAL_MS ?
        (wantedDelay < duration - MainAuxSettings::MIN_AUX_BEFORE_ARRIVAL_MS ?
         wantedDelay : duration - MainAuxSettings::MIN_AUX_BEFORE_ARRIVAL_MS) : 0;
    handoff.phase = PREPARING;
    LINK_LOG("LINK_PREPARING DEST=%d TRANSFER_MS=%lu ORIGIN=%s", dest, duration, originName(handoff.origin));
  } else if (handoff.phase == PREPARING && AuxCore::mainAuxReadyForHandoff()) {
    // Avoid an AUX restart-gap delay after MAIN has already started moving cargo.
    // Its guide is already settled. Both motors remain stoppable by STOP/FAULT.
    const uint32_t now = millis();
    if (AuxCore::belt.hasStopped && AuxCore::elapsedMs(now, AuxCore::belt.stoppedAt) < AuxCore::RESTART_GAP_MS) return;
    MainCore::timings[MainCore::T_TRANSFER] = handoff.duration;
    MainCore::timingSet[MainCore::T_TRANSFER] = true;
    const MainCore::State old = MainCore::state;
    MainCore::auxiliaryReady(false); afterCore(old);
    if (handoff.phase != ABORTED) {
      handoff.phase = WAIT_MAIN_PWM;
      LINK_LOG("LINK_MAIN_REQUEST ORIGIN=%s TRANSFER_MS=%lu AUX_DELAY_MS=%lu GUIDE_PREPARED=1",
               originName(handoff.origin), handoff.duration, handoff.auxStartDelay);
    }
  } else if (handoff.phase == WAIT_MAIN_PWM) {
    if (MainCore::state == MainCore::TRANSFER_AUX && MainCore::motorOutput != 0) {
      handoff.phase = AUX_START_DELAY;
      LINK_LOG("LINK_MAIN_PWM_ON AT_MS=%lu AUX_START_DELAY_MS=%lu",
               MainCore::motorAt, handoff.auxStartDelay);
    } else if (MainCore::state != MainCore::RESTART_WAIT) {
      haltAll(true, "MAIN_START_STATE_MISMATCH"); return;
    }
  }
  if (handoff.phase == AUX_START_DELAY) {
    if (MainCore::state != MainCore::TRANSFER_AUX || !MainCore::motorOutput) {
      haltAll(true, "MAIN_STOPPED_BEFORE_AUX_STARTED"); return;
    }
    // Delay is measured from actual MAIN PWM-on, including any restart gap.
    if (MainCore::elapsedMs(millis(), MainCore::motorAt) >= handoff.auxStartDelay) {
      if (!AuxCore::mainAuxOnHandoffEvent()) { haltAll(true, "AUX_START_REJECTED"); return; }
      handoff.phase = WAIT_OUTPUT;
      LINK_LOG("LINK_AUX_START_REQUEST AFTER_MAIN_MS=%lu", MainCore::elapsedMs(millis(), MainCore::motorAt));
    }
  } else if (handoff.phase == WAIT_OUTPUT) {
    if (MainCore::state != MainCore::TRANSFER_AUX || !MainCore::motorOutput) {
      haltAll(true, "AUX_OUTPUT_NOT_ON_BEFORE_MAIN_FINISH"); return;
    }
    if (AuxCore::auxApi.phase == AuxCore::API_RUNNING && AuxCore::belt.output == AuxCore::auxApi.runPwm &&
        !AuxCore::belt.pending) {
      handoff.phase = TRANSFERRING;
      LINK_LOG("LINK_BOTH_BELTS_RUNNING ORIGIN=%s MAIN_ELAPSED_MS=%lu AUX_PWM=%d",
               originName(handoff.origin), MainCore::elapsedMs(millis(), MainCore::motorAt), AuxCore::belt.output);
    }
  } else if (handoff.phase == TRANSFERRING) {
    if ((MainCore::state == MainCore::WAIT_CLEAR && !MainCore::motorOutput) ||
        (continuous.enabled && MainCore::state == MainCore::RUN_AUX_FINISH_WAIT && MainCore::motorOutput))
      handoff.phase = WAIT_MOTOR_DONE;
    else if (AuxCore::auxIsDone()) { haltAll(true, "AUX_DONE_BEFORE_MAIN_TRANSFER_END"); return; }
  }
  if (handoff.phase == WAIT_MOTOR_DONE && AuxCore::mainAuxMotorFinished()) {
    if (continuous.enabled && MainCore::state == MainCore::RUN_AUX_FINISH_WAIT) {
      if (!AuxCore::mainAuxReleaseCompletedSequence()) {
        haltAll(true, "AUX_SEQUENCE_RELEASE_REJECTED"); return;
      }
      LINK_LOG("MAIN_SEQUENCE_DONE PASSAGE=%lu ROUTE=%s DEFECT_BITS=%u SIMULATED=%u",
               MainCore::cycle.id, MainCore::routeName(), MainCore::cycle.defects, MainCore::cycle.simulated);
      continuousWaitClear(true);
      handoff = Handoff{}; lastOrigin = UNKNOWN_ORIGIN;
    } else {
      handoff.phase = WAIT_EMPTY;
      LINK_LOG("LINK_WAIT_OPERATOR_EMPTY PASSAGE=%lu INPUT_ALLOWED=0 PHYSICAL_EXIT=UNVERIFIED", handoff.passage);
    }
  }
  continuousAdvance();
}
bool settingsAllowed() {
  const bool stopped = MainCore::state == MainCore::IDLE || MainCore::benchEditable();
  return allOutputsOff() && (stopped || (MainCore::state == MainCore::WAIT_AUX_READY && handoff.phase == NEED_SETTINGS));
}
void status() {
  printEstop();
  continuousReport(true);
  LINK_LOG("LINK_STATUS PHASE=%s ORIGIN=%s PASSAGE=%lu INPUT_ALLOWED=%u",
           phaseName(), originName(lastOrigin), handoff.passage, MainCore::state == MainCore::SEEK_TOP);
  LINK_LOG("S1_BEAM_GUARD_SENSOR=%s SCOPE=CAMERA_S1_EJECT_ONLY",
           MainAuxSettings::S1_INTERFERENCE_SENSOR == 0 ? "TOP" :
           MainAuxSettings::S1_INTERFERENCE_SENSOR == 1 ? "SIDE" : "OFF");
  LINK_LOG("SET_TRANSFER_TOP=%lu SET_TRANSFER_SIDE=%lu ZERO=UNSET MAX=%lu",
           transferMs[0], transferMs[1], MainAuxSettings::MAX_TRANSFER_MS);
  LINK_LOG("AUX_RUN_MS=%lu AUX_START_TOP_AFTER_MAIN_MS=%lu AUX_START_SIDE_AFTER_MAIN_MS=%lu",
           AuxCore::auxAuto.runMs, MainAuxSettings::TOP_AUX_START_DELAY_MS, MainAuxSettings::SIDE_AUX_START_DELAY_MS);
  LINK_LOG("MAP_LABEL=%d MAP_PIN=%d MAP_LENS=%d UNSET=-1 LEFT=0 RIGHT=1 END=2 HOLD=3_FIXED",
           mapping[0], mapping[1], mapping[2]);
  LINK_LOG("LABEL_POLICY=%s BOOT_DEFAULT=SIDE LABEL_ROUTE_FIXED=1 DIRECT_ALLOWED=0",
           MainCore::labelPolicy == MainCore::DIRECT_AUX ? "DIRECT" :
           MainCore::labelPolicy == MainCore::INSPECT_SIDE ? "SIDE" : "UNSET");
  LINK_LOG("LINK_AUX PHASE=%u READY=%u PREPARED=%u DONE=%u PWM=%d PENDING=%d STOP_LATCH=%u",
           AuxCore::auxApi.phase, AuxCore::auxIsReady(), AuxCore::auxIsPrepared(), AuxCore::auxIsDone(),
           AuxCore::belt.output, AuxCore::belt.pending, AuxCore::stopLatched);
}
void help() {
  LINK_LOG("MAIN_SORTING_TEST v1.4 | MAIN_AUX_INTEGRATION v0.4 MANUAL_V1 LABEL_SIDE_REQUIRED | Mega / 115200 / Newline");
  LINK_LOG("S1_BEAM_GUARD: sensor=%s ONLY S1 camera eject phases; one product only",
           MainAuxSettings::S1_INTERFERENCE_SENSOR == 0 ? "TOP" :
           MainAuxSettings::S1_INTERFERENCE_SENSOR == 1 ? "SIDE" : "OFF");
  LINK_LOG("HOME1 -> HOME2 -> START: original normal paths. TEST CAM_PASS / MCP_PASS / SIDE_PASS");
  LINK_LOG("TEST CAM_LENS_MISSING / MCP_LABEL_MISSING / LEFT_PIN_MISSING / RIGHT_PIN_MISSING / TOP_HOLD / SIDE_HOLD");
  LINK_LOG("SET_TRANSFER_TOP ms / SET_TRANSFER_SIDE ms: 0=UNSET, max9000; separate origin measurements");
  LINK_LOG("MAP MCP_LABEL_MISSING|MCP_PIN_MISSING|CAM_LENS_MISSING LEFT|RIGHT|END|UNSET: RAM bench assignment");
  LINK_LOG("VERIFYEMPTY: OPERATOR belt/chute check; after cancel RESUME, then CLEAR; never auto restart");
  LINK_LOG("STOP/! cancels BOTH belts and pending moves; DETACH releases all servo signals");
  LINK_LOG("STATUS / LINK_STATUS / HELP; original TOP/SIDE/MOVE2/S1/S2/SET/SESSION/results remain");
  LINK_LOG("LABEL_POLICY fixed SIDE; label route set at TOP, all SIDE causes retained; DIRECT rejected");
  LINK_LOG("SET_TRANSFER and external/TEST AUX_READY are disabled: same-Mega adapter owns readiness");
  LINK_LOG("NO automatic physical exit/empty/DB proof; AUX starts AFTER actual MAIN PWM-on for measured arrival window");
  LINK_LOG("CONTINUOUS LIVE_START=1 BENCH_START=0; RUN_STATUS V=1; sequence completion is not physical exit proof");
}
void dispatch(char *line) {
  pollEstop(); // Recheck the real input immediately before every complete command.
  for (char *p = line; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
  char copy[MainCore::LINE_SIZE]; strcpy(copy, line);
  char *tokens[8], *ctx = NULL; uint8_t n = 0;
  for (char *p = strtok_r(copy, " \t", &ctx); p && n < 8; p = strtok_r(NULL, " \t", &ctx)) tokens[n++] = p;
  if (!n) return;
  const char *cmd = tokens[0];
  if (n == 1 && (!strcmp(cmd, "STOP") || !strcmp(cmd, "DETACH") || !strcmp(cmd, "BENCH"))) {
    if (!strcmp(cmd, "BENCH")) MainCore::liveMode = false;
    haltAll(false, !strcmp(cmd, "BENCH") ? "BENCH_MANUAL_TAKEOVER" : "USER_STOP", !strcmp(cmd, "DETACH")); return;
  }
  // Same Serial owner and line queue; environment commands never consume STOP.
  if (Environment::handleCommand(line)) return;
  if (!estopCommandAllowed(cmd, n)) {
    LINK_LOG("REJECT ESTOP_LATCHED: release button, VERIFYEMPTY, then RESUME"); return;
  }
  if (n == 1 && !strcmp(cmd, "STATUS")) { status(); MainCore::printStatus(); manualStatus(); return; }
  if (n == 1 && !strcmp(cmd, "LINK_STATUS")) { status(); manualStatus(); return; }
  if (n == 1 && !strcmp(cmd, "HELP")) { help(); return; }
  if (dispatchManual(tokens, n)) return;
  if (manual.active && strcmp(cmd, "PING")) { LINK_LOG("REJECT MANUAL_BUSY_STOP_OR_WAIT"); return; }
  if (continuous.enabled && n == 1 && (!strcmp(cmd, "START") || !strcmp(cmd, "CLEAR") ||
      !strcmp(cmd, "VERIFYEMPTY") || !strcmp(cmd, "RESUME"))) {
    LINK_LOG("REJECT CONTINUOUS_ACTIVE: MCU owns next-product readiness; STOP before operator recovery"); return;
  }
  if (!strcmp(cmd, "SET_TRANSFER") || !strcmp(cmd, "AUX_READY") ||
      (n == 2 && !strcmp(cmd, "TEST") && !strcmp(tokens[1], "AUX_READY"))) {
    LINK_LOG("REJECT INTEGRATION_OWNS_AUX_READY: use separate transfer settings; no movement"); return;
  }
  if (!strcmp(cmd, "SET_TRANSFER_TOP") || !strcmp(cmd, "SET_TRANSFER_SIDE")) {
    uint32_t value;
    if (n != 2 || !settingsAllowed() || !MainCore::number(tokens[1], MainAuxSettings::MAX_TRANSFER_MS, value)) {
      LINK_LOG("ERROR TRANSFER_SETTING_REQUIRES_STOPPED_VALID_VALUE"); return;
    }
    transferMs[!strcmp(cmd, "SET_TRANSFER_TOP") ? 0 : 1] = value;
    LINK_LOG("OK %s=%lu RAM_ONLY NOT_MEASURED", cmd, value); return;
  }
  if (!strcmp(cmd, "MAP")) {
    if (n != 3 || !settingsAllowed()) { LINK_LOG("ERROR MAP_REQUIRES_STOPPED_THREE_TOKENS"); return; }
    const int index = !strcmp(tokens[1], "MCP_LABEL_MISSING") ? 0 : !strcmp(tokens[1], "MCP_PIN_MISSING") ? 1 :
                      !strcmp(tokens[1], "CAM_LENS_MISSING") ? 2 : -1;
    const int value = !strcmp(tokens[2], "LEFT") ? 0 : !strcmp(tokens[2], "RIGHT") ? 1 :
                      !strcmp(tokens[2], "END") ? 2 : !strcmp(tokens[2], "UNSET") ? -1 : -2;
    if (index < 0 || value == -2) { LINK_LOG("ERROR MAP_VALUE"); return; }
    mapping[index] = static_cast<int8_t>(value);
    LINK_LOG("OK MAP %s=%s RAM_BENCH_ONLY NOT_TEAM_POLICY", tokens[1], tokens[2]); return;
  }
  if (n == 1 && !strcmp(cmd, "VERIFYEMPTY")) {
    if (!allOutputsOff() || (MainCore::state != MainCore::WAIT_CLEAR && MainCore::state != MainCore::STOPPED &&
        MainCore::state != MainCore::FAULT) || !AuxCore::mainAuxOperatorConfirmedEmpty()) {
      LINK_LOG("REJECT VERIFYEMPTY: finish/stop motion then inspect actual belt/chute"); return;
    }
    handoff.phase = EMPTY_CONFIRMED;
    if (estopLatched) estopEmptyVerified = true;
    LINK_LOG("OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART"); return;
  }
  if (n == 1 && !strcmp(cmd, "RESUME")) {
    if (estopLatched && digitalRead(MainAuxSettings::ESTOP_INPUT_PIN) != LOW) {
      LINK_LOG("REJECT RESUME: NC ESTOP input still OPEN"); return;
    }
    if (estopLatched && (!estopEmptyVerified || handoff.phase != EMPTY_CONFIRMED)) {
      LINK_LOG("REJECT RESUME: NC ESTOP requires confirmed VERIFYEMPTY after stop"); return;
    }
    if (!allOutputsOff() || AuxCore::auxApi.phase != AuxCore::API_IDLE || AuxCore::auxAuto.needsEmptyConfirmation ||
        MainCore::liveMode || (MainCore::state != MainCore::STOPPED && MainCore::state != MainCore::FAULT)) {
      LINK_LOG("REJECT RESUME: stopped BENCH + VERIFYEMPTY after cancellation required"); return;
    }
    char resume[] = "resume"; AuxCore::handleLine(resume); // Reuse original explicit resume, no motion.
    MainCore::handleLine(line);
    if (estopLatched) {
      const bool confirmed = !AuxCore::stopLatched && AuxCore::auxApi.phase == AuxCore::API_IDLE &&
          !AuxCore::auxAuto.needsEmptyConfirmation && !MainCore::liveMode && allOutputsOff() &&
          !strcmp(MainCore::lastReason, "BENCH_RETRY_ACK") &&
          (MainCore::state == MainCore::IDLE || MainCore::state == MainCore::STOPPED) &&
          digitalRead(MainAuxSettings::ESTOP_INPUT_PIN) == LOW;
      if (!confirmed) {
        LINK_LOG("REJECT ESTOP_RECOVERY_NOT_CONFIRMED: latch retained, no automatic restart"); return;
      }
      estopLatched = false; estopEmptyVerified = false;
      LINK_LOG("ESTOP_LATCH_CLEARED: hardware safety reset is separate; no motion automatically restarted");
    }
    if (MainCore::state == MainCore::IDLE && !MainCore::cycle.id) {
      handoff = Handoff{}; lastOrigin = UNKNOWN_ORIGIN;
    }
    return;
  }
  if (n == 1 && (!strcmp(cmd, "START") || !strcmp(cmd, "CLEAR"))) {
    if (!AuxCore::auxIsReady() || (handoff.phase != NONE && handoff.phase != EMPTY_CONFIRMED)) {
      LINK_LOG("REJECT AUX_NOT_READY_OR_EMPTY_UNCONFIRMED: no next-product release"); return;
    }
  }
  if ((!strcmp(cmd, "TOP") || !strcmp(cmd, "SIDE") || !strcmp(cmd, "MOVE2")) && !AuxCore::auxIsReady()) {
    LINK_LOG("REJECT MAIN_JOG_WHILE_AUX_UNRESOLVED"); return;
  }
  rememberOrigin(); const MainCore::State before = MainCore::state;
  MainCore::handleLine(line); afterCore(before); rememberOrigin();
  if (n == 1 && !strcmp(cmd, "START") && before == MainCore::IDLE && MainCore::liveMode &&
      (MainCore::state == MainCore::SEEK_TOP || MainCore::state == MainCore::RESTART_WAIT)) {
    continuous.enabled = true;
    continuousReport(true);
  }
  if (n == 1 && !strcmp(cmd, "CLEAR") && MainCore::state == MainCore::IDLE && !MainCore::cycle.id) {
    handoff = Handoff{}; lastOrigin = UNKNOWN_ORIGIN;
  }
}
void pumpLogs() {
  // Both originals keep their own bounded queues; share one complete-line writer.
  for (uint8_t budget = 0; budget < 32 && Serial.availableForWrite() > 0; ++budget) {
    if (txOwner < 0) {
      const bool mainHas = MainCore::logHead != MainCore::logTail;
      const bool auxHas = AuxCore::logHead != AuxCore::logTail;
      if (!mainHas && !auxHas) return;
      txOwner = auxHas && (preferAux || !mainHas) ? 1 : 0;
    }
    uint16_t &tail = txOwner ? AuxCore::logTail : MainCore::logTail;
    const char c = txOwner ? AuxCore::logBuffer[tail] : MainCore::logBuffer[tail];
    tail = (tail + 1) % (txOwner ? AuxCore::LOG_SIZE : MainCore::LOG_SIZE);
    Serial.write(static_cast<uint8_t>(c));
    if (c == '\n') { preferAux = txOwner == 0; txOwner = -1; }
  }
}
void begin() {
  // MAIN's unused D5/D6/D10 LOW initialization happens BEFORE AUX takes D5/D6/D11.
  manual = ManualState{};
  continuous = ContinuousState{};
  MainCore::setup(); AuxCore::setup();
  // Integration policy only. No motor/servo command is created at boot.
  MainCore::labelPolicy = MainCore::INSPECT_SIDE;
  // Suppress obsolete standalone help only. No queued motion/servo is created.
  MainCore::logHead = MainCore::logTail = 0; MainCore::droppedLogs = 0;
  AuxCore::logHead = AuxCore::logTail = 0; AuxCore::droppedLogs = 0;
  beginEstop(); // Fail open at boot; no commands or motion are generated.
  help();
  Environment::begin();
  continuousReport(true);
}
void inputFailure(const char *reason) {
  if (active() || manual.active) haltAll(true, reason);
  else {
    const MainCore::State before = MainCore::state;
    MainCore::badInput(reason); afterCore(before);
  }
}
void update() {
  pollEstop();
  service(); continuousReport(false);
  if (MainCore::inputLength && MainCore::elapsedMs(millis(), MainCore::lastInputAt) >= 1000) {
    MainCore::inputLength = 0; MainCore::discardLine = true;
    inputFailure("PARTIAL_LINE_TIMEOUT");
  }
  for (uint8_t n = 0; n < 24 && Serial.available() > 0; ++n) {
    const char c = static_cast<char>(Serial.read()); MainCore::lastInputAt = millis();
    if (c == '!') { haltAll(false, "USER_BANG"); MainCore::inputLength = 0; MainCore::discardLine = true; }
    else if (c == '\n' || c == '\r') {
      if (!MainCore::discardLine && MainCore::inputLength) {
        MainCore::inputLine[MainCore::inputLength] = 0; dispatch(MainCore::inputLine);
      }
      MainCore::inputLength = 0; MainCore::discardLine = false;
    } else if (!MainCore::discardLine) {
      if ((c < 32 && c != '\t') || static_cast<uint8_t>(c) > 126 || MainCore::inputLength >= MainCore::LINE_SIZE - 1) {
        MainCore::inputLength = 0; MainCore::discardLine = true;
        inputFailure("INVALID_OR_OVERLONG_LINE");
      } else MainCore::inputLine[MainCore::inputLength++] = c;
    }
    service(); continuousReport(false);
  }
  service(); continuousReport(false); Environment::update(); pumpLogs();
}
}
#undef LINK_LOG
