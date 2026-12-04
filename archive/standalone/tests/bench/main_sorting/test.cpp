// Includes the actual sketch. No port, camera, motor or physical device access.
#include <Arduino.h>
#include <algorithm>
#include <functional>
#include <iostream>
#include <cstring>
#define __AVR_ATmega2560__ 1
uint32_t hostNow = 0;
int hostInputs[70], hostOutputs[70], hostModes[70];
std::vector<std::pair<int,int>> hostWrites;
std::vector<std::string> hostServoEvents;
FakeSerial Serial;
#include "../../../arduino/bench/main_sorting_test/main_sorting_test.ino"
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (0)
void tick(uint32_t amount = 1) {
  for (uint32_t i = 0; i < amount; ++i) { ++hostNow; loop(); }
}
void feed(const std::string &v) { Serial.input += v; while (Serial.available()) loop(); }
void command(const std::string &v) { feed(v + "\n"); }
void sensor(uint8_t pin, bool low) { hostInputs[pin] = low ? LOW : HIGH; loop(); }
void waitFor(State target, uint32_t limit = 10000) {
  for (uint32_t i = 0; i < limit && state != target; ++i) tick();
  if (state != target) throw std::runtime_error(std::string("waitFor wanted ") + std::to_string(target) + " actual=" + stateName() + " reason=" + lastReason);
}
void off() { CHECK(motorOutput == 0 && hostOutputs[MAIN_IA] == 0 && hostOutputs[MAIN_IB] == 0); }
void noAux() {
  for (const auto &w : hostWrites) if (w.first == 5 || w.first == 6 || w.first == 10) CHECK(w.second == 0);
  for (const auto &e : hostServoEvents) if (e.rfind("attach:",0) == 0) CHECK(e.rfind("attach:12:",0) == 0 || e.rfind("attach:13:",0) == 0);
}
// Existing guard/edge tests intentionally use an unconfigured fixture. New boot
// tests pass firmwareDefaults=true and exercise setup()'s real user constants.
void reset(uint32_t when = 0, bool firmwareDefaults = false) {
  hostNow = when; std::fill(std::begin(hostInputs), std::end(hostInputs), HIGH);
  std::fill(std::begin(hostOutputs), std::end(hostOutputs), 0);
  std::fill(std::begin(hostModes), std::end(hostModes), -1);
  hostWrites.clear(); hostServoEvents.clear(); Serial = FakeSerial{};
  sensors[0] = Sensor{}; sensors[1] = Sensor{}; axes[0] = Axis{}; axes[1] = Axis{}; cycle = Cycle{};
  calibration = Calibration{}; nextCalibration = 0;
  state = IDLE; pendingMove = TO_TOP; labelPolicy = POLICY_UNSET;
  std::fill(std::begin(timings), std::end(timings), 0); std::fill(std::begin(timingSet), std::end(timingSet), false);
  pwm = DEFAULT_PWM; motorOutput = ejectAxis = 0; filterMs = 10; sensorTimeoutMs = 5000; resultTimeoutMs = 30000;
  settleMs = servoHoldMs = servoSettleMs = 300;
  stateAt = motorAt = motorOffAt = edgeBase = topConsumed = sideBaseline = nextCycle = nextRequest = lastHeartbeat = 0;
  motorHasStopped = liveMode = heartbeatSeen = externalSessionBound = false; session[0] = 0;
  inputLength = 0; discardLine = false; lastInputAt = 0; logHead = logTail = 0; droppedLogs = 0; lastReason = "BOOT";
  setup();
  if (!firmwareDefaults) {
    std::fill(std::begin(timings), std::end(timings), 0);
    std::fill(std::begin(timingSet), std::end(timingSet), false);
    filterMs = 10; resultTimeoutMs = 30000; session[0] = 0; externalSessionBound = false;
    axes[0].home = axes[0].eject = axes[1].home = axes[1].eject = -1;
  }
  tick(110);
}
void configure() {
  command("SESSION T1"); command("SET_TOP 30"); command("SET_SIDE 40"); command("SET_MOVE2 200"); command("SET_TRANSFER 300");
  command("SET_SETTLE 20"); command("SET_SERVO_SETTLE 20"); command("SET_SERVO_HOLD 20");
  command("SET_HOME1 180"); command("SET_EJECT1 0"); command("SET_HOME2 180"); command("SET_EJECT2 0");
  command("HOME1"); command("HOME2"); tick(30); CHECK(homeReady(0) && homeReady(1));
}
void topWait() {
  command("START"); waitFor(SEEK_TOP); CHECK(cycle.id == 0);
  sensor(TOP_PIN, true); tick(30); CHECK(state == TOP_SETTLE); off();
  tick(20); CHECK(state == WAIT_TOP_RESULT && cycle.id && cycle.request);
  sensor(TOP_PIN, false); tick(20);
}
void sideWait() {
  command("TEST MCP_PASS"); waitFor(SEEK_SIDE); sensor(SIDE_PIN, true); tick(40);
  CHECK(state == SIDE_SETTLE); off(); tick(20); CHECK(state == WAIT_SIDE_RESULT);
  sensor(SIDE_PIN, false); tick(20);
}
std::string ids() { return std::string(session) + " " + std::to_string(cycle.id) + " " + std::to_string(cycle.request); }
int main() {
  unsigned passed = 0; std::string current;
  const auto run = [&](const char *name, const std::function<void()> &test) { current = name; test(); noAux(); ++passed; };
  try {
    run("unconfigured guards keep outputs off and do not attach", [] { reset(); off(); CHECK(hostServoEvents.empty()); CHECK(droppedLogs == 0); CHECK(!timingSet[0] && !timingSet[1] && !timingSet[2]); command("START"); CHECK(state == IDLE); off(); });
    run("registration does not move and manual relative controls", [] { reset(); command("SET_HOME1 170"); command("SET_EJECT1 20"); CHECK(hostServoEvents.empty()); command("S1 100"); CHECK(axes[0].servo.attached()); CHECK(hostServoEvents[1] == "attach:12:1575"); command("S1 +5"); tick(100); CHECK(axes[0].target == 105000); command("S1 -1"); tick(100); CHECK(axes[0].output == 104000); CHECK(!axes[1].servo.attached()); });
    run("manual new target replaces pending angle", [] { reset(); command("S1 100"); command("V1 60"); command("S1 160"); tick(100); command("S1 90"); tick(500); CHECK(axes[0].output == 90000 && !axes[0].moving); });
    run("speed zero and range validation", [] { reset(); command("S1 100"); command("V1 0"); command("S1 110"); CHECK(axes[0].output == 110000); command("RANGE1 90 120"); command("S1 130"); CHECK(axes[0].target == 110000); command("SET_EJECT1 0"); CHECK(axes[0].eject == -1); });
    run("start requires both homes distinct and settled", [] { reset(); configure(); command("SET_EJECT1 180"); command("START"); CHECK(state == IDLE); off(); command("SET_EJECT1 0"); command("S1 100"); command("START"); CHECK(state == IDLE); off(); });
    run("blocked sensor prohibits start", [] { reset(); configure(); sensor(TOP_PIN, true); tick(20); command("START"); CHECK(state == IDLE); off(); });
    run("sensor edge creates cycle and exact independent top delay", [] { reset(); configure(); command("SET_TOP 123"); command("START"); CHECK(state == SEEK_TOP && cycle.id == 0); const auto edge = hostNow; sensor(TOP_PIN, true); tick(122); CHECK(state == TOP_DELAY && motorOutput); tick(); CHECK(state == TOP_SETTLE); CHECK(cycle.topEdge == edge && elapsedMs(motorOffAt, edge) == 123); off(); });
    run("short sensor bounce does not start passage", [] { reset(); configure(); command("START"); sensor(TOP_PIN, true); tick(4); sensor(TOP_PIN, false); tick(20); CHECK(state == SEEK_TOP && cycle.id == 0); });
    run("zero stop delay cannot precede filter confirmation", [] { reset(); configure(); command("SET_TOP 0"); command("START"); const auto edge = hostNow; sensor(TOP_PIN, true); tick(9); CHECK(motorOutput); tick(); off(); CHECK(elapsedMs(motorOffAt,edge) == 10); });
    run("camera pass actuates only servo1 and returns", [] { reset(); configure(); topWait(); const auto before = hostServoEvents.size(); command("TEST CAM_PASS"); CHECK(state == EJECT_OUT && ejectAxis == 0); waitFor(WAIT_CLEAR); CHECK(cycle.route == CAMERA_OK && cycle.left == NOT_REQUIRED && cycle.right == NOT_REQUIRED && cycle.simulated); CHECK(homeReady(0) && homeReady(1)); CHECK(hostServoEvents.size() > before); off(); });
    run("home settle interval is applied once", [] { reset(); configure(); command("V1 0"); topWait(); command("TEST CAM_PASS"); waitFor(EJECT_SETTLE); const auto homeAt = axes[0].reachedAt; tick(19); CHECK(state == EJECT_SETTLE); tick(); CHECK(state == WAIT_CLEAR && elapsedMs(hostNow,homeAt) == 20); });
    run("mcp top pass cannot eject before side result", [] { reset(); configure(); topWait(); command("TEST MCP_PASS"); CHECK(state == RESTART_WAIT); CHECK(cycle.route == NO_ROUTE && !axes[0].moving && !axes[1].moving); waitFor(SEEK_SIDE); CHECK(cycle.left == NOT_RUN && cycle.right == NOT_RUN); });
    run("side delay independent from top", [] { reset(); configure(); command("SET_SIDE 321"); topWait(); command("TEST MCP_PASS"); waitFor(SEEK_SIDE); const auto edge = hostNow; sensor(SIDE_PIN,true); tick(320); CHECK(motorOutput); tick(); CHECK(state == SIDE_SETTLE); CHECK(elapsedMs(motorOffAt,edge) == 321); off(); });
    run("servo2 travel time starts at actual PWM on", [] { reset(); configure(); topWait(); sideWait(); const auto offAt = motorOffAt; command("TEST SIDE_PASS"); CHECK(state == RESTART_WAIT); off(); const auto remaining = RESTART_GAP_MS - elapsedMs(hostNow,offAt); tick(remaining - 1); off(); CHECK(state == RESTART_WAIT); tick(); CHECK(state == MOVE_SERVO2); const auto start = motorAt; tick(199); CHECK(motorOutput && !axes[1].moving); tick(); CHECK(state == SERVO2_SETTLE); CHECK(elapsedMs(motorOffAt,start) == 200); tick(20); CHECK(state == EJECT_OUT && ejectAxis == 1); waitFor(WAIT_CLEAR); CHECK(cycle.route == MCP_OK && cycle.left == PASS && cycle.right == PASS && homeReady(1)); });
    run("zero servo2 travel never reapplies PWM", [] { reset(); configure(); command("SET_MOVE2 0"); topWait(); sideWait(); const auto previousStart = motorAt; const auto writes = hostWrites.size(); command("TEST SIDE_PASS"); CHECK(state == SERVO2_SETTLE); off(); CHECK(motorAt == previousStart && hostWrites.size() == writes); });
    run("lens missing waits for aux, no normal ejection", [] { reset(); configure(); topWait(); command("TEST CAM_LENS_MISSING"); CHECK(state == WAIT_AUX_READY && cycle.route == LENS_ROUTE && cycle.defects == 4); off(); CHECK(!axes[0].moving && !axes[1].moving); });
    run("aux ready wrong passage or route rejected", [] { reset(); configure(); topWait(); command("TEST CAM_LENS_MISSING"); command("AUX_READY T1 2 CAM_LENS_MISSING"); CHECK(state == WAIT_AUX_READY); command("AUX_READY T1 1 MCP_LABEL_MISSING"); CHECK(state == WAIT_AUX_READY); off(); });
    run("aux transfer is timed main-only and exit remains unverified", [] { reset(); configure(); topWait(); command("TEST CAM_LENS_MISSING"); command("TEST AUX_READY"); waitFor(TRANSFER_AUX); const auto start = motorAt; tick(299); CHECK(motorOutput); tick(); CHECK(state == WAIT_CLEAR && elapsedMs(motorOffAt,start) == 300); off(); tick(100); CHECK(Serial.output.find("PHYSICAL_EXIT=UNVERIFIED") != std::string::npos); });
    run("aux refuses unconfigured transfer", [] { reset(); configure(); timingSet[T_TRANSFER] = false; topWait(); command("TEST TOP_HOLD"); command("TEST AUX_READY"); CHECK(state == WAIT_AUX_READY); off(); CHECK(cycle.product == UNKNOWN_PRODUCT && cycle.top == HOLD && cycle.defects == 0); });
    run("label policy unset waits without inventing decision", [] { reset(); configure(); topWait(); command("TEST MCP_LABEL_MISSING"); CHECK(state == WAIT_LABEL_POLICY && cycle.defects == 1 && cycle.left == NOT_RUN); off(); command("LABEL_POLICY DIRECT"); CHECK(state == WAIT_AUX_READY && cycle.left == SKIPPED && cycle.right == SKIPPED); });
    run("label policy side and multiple defects preserve both", [] { reset(); configure(); command("LABEL_POLICY SIDE"); topWait(); command("TEST MCP_LABEL_MISSING"); waitFor(SEEK_SIDE); sensor(SIDE_PIN,true); tick(60); CHECK(state == WAIT_SIDE_RESULT); sensor(SIDE_PIN,false); tick(20); command("TEST LEFT_PIN_MISSING"); CHECK(state == WAIT_ROUTE_CHOICE && cycle.defects == 3); off(); command("CHOOSE MCP_PIN_MISSING"); CHECK(state == WAIT_AUX_READY && cycle.defects == 3 && cycle.route == PIN_ROUTE); });
    run("single left or right pin fault maps to pin route", [] { for (const auto *v : {"TEST LEFT_PIN_MISSING","TEST RIGHT_PIN_MISSING"}) { reset(); configure(); topWait(); sideWait(); command(v); CHECK(state == WAIT_AUX_READY && cycle.defects == 2 && cycle.route == PIN_ROUTE); off(); } });
    run("both side HOLD yields HOLD without fabricated defect", [] { reset(); configure(); topWait(); sideWait(); command("TEST SIDE_HOLD"); CHECK(state == WAIT_AUX_READY && cycle.route == HOLD_ROUTE && !cycle.defects); off(); });
    run("HOLD plus defect requires explicit priority", [] { reset(); configure(); topWait(); sideWait(); command("SIDE_RESULT " + ids() + " HOLD DEFECT"); CHECK(state == WAIT_ROUTE_CHOICE && cycle.defects == 2); off(); command("CHOOSE MCP_LABEL_MISSING"); CHECK(state == WAIT_ROUTE_CHOICE); command("CHOOSE HOLD"); CHECK(state == WAIT_AUX_READY && cycle.route == HOLD_ROUTE && cycle.defects == 2); });
    run("same-cycle real result accepted", [] { reset(); configure(); topWait(); command("TOP_RESULT " + ids() + " CAMERA_MODULE PASS"); CHECK(state == EJECT_OUT && !cycle.simulated); });
    run("wrong session/passage/request or view rejected", [] { reset(); configure(); topWait(); const auto request = cycle.request; command("TOP_RESULT OLD 1 1 CAMERA_MODULE PASS"); command("TOP_RESULT T1 9 1 CAMERA_MODULE PASS"); command("TOP_RESULT T1 1 99 CAMERA_MODULE PASS"); command("SIDE_RESULT " + ids() + " PASS PASS"); CHECK(state == WAIT_TOP_RESULT && cycle.request == request); off(); });
    run("duplicate real result does not replay output", [] { reset(); configure(); topWait(); const auto result = "TOP_RESULT " + ids() + " CAMERA_MODULE PASS"; command(result); const auto start = stateAt; tick(20); command(result); CHECK(state == EJECT_OUT && stateAt == start); });
    run("inspection error is FAULT not DEFECT", [] { reset(); configure(); topWait(); command("INSPECT_ERROR " + ids()); CHECK(state == FAULT && cycle.top == NOT_RUN && cycle.defects == 0 && !cycle.request); off(); });
    run("AI timeout holds motor off and rejects late reply", [] { reset(); configure(); command("SET_AI_TIMEOUT 100"); topWait(); const auto old = ids(); tick(100); CHECK(state == FAULT); command("TOP_RESULT " + old + " CAMERA_MODULE PASS"); CHECK(state == FAULT && !axes[0].moving); off(); });
    run("STOP cancels queued motor and AUTO stays aborted", [] { reset(); configure(); topWait(); command("TEST MCP_PASS"); CHECK(state == RESTART_WAIT); command("STOP"); CHECK(state == STOPPED); tick(2000); off(); command("START"); CHECK(state == STOPPED && axes[0].target == 180000); });
    run("STOP cancels servo phase and no auto return", [] { reset(); configure(); topWait(); command("TEST CAM_PASS"); tick(100); const auto output = axes[0].output; command("STOP"); tick(5000); CHECK(state == STOPPED && !axes[0].moving && axes[0].output == output && axes[0].target == output); off(); });
    run("DETACH releases both main axes", [] { reset(); configure(); command("DETACH"); CHECK(state == STOPPED && !axes[0].servo.attached() && !axes[1].servo.attached() && !axes[0].known && !axes[1].known); off(); });
    run("bang in partial command cancels immediately", [] { reset(); configure(); command("START"); feed("TOP_RES!"); CHECK(state == STOPPED && discardLine); off(); feed("ULT T1 1 1 CAMERA_MODULE PASS\n"); CHECK(state == STOPPED); });
    run("explicit clear requires sensors clear and does not restart", [] { reset(); configure(); command("START"); sensor(TOP_PIN,true); tick(10); command("STOP"); command("CLEAR"); CHECK(state == STOPPED); sensor(TOP_PIN,false); tick(99); command("CLEAR"); CHECK(state == STOPPED); tick(); command("CLEAR"); CHECK(state == IDLE); tick(2000); off(); command("START"); CHECK(state == SEEK_TOP); });
    run("new product after valid clear gets new passage id", [] { reset(); configure(); topWait(); command("TEST CAM_PASS"); waitFor(WAIT_CLEAR); command("CLEAR"); CHECK(state == IDLE); topWait(); CHECK(cycle.id == 2); });
    run("extra TOP reentry during active cycle faults", [] { reset(); configure(); topWait(); sensor(TOP_PIN,true); tick(10); CHECK(state == FAULT && !strcmp(lastReason,"UNEXPECTED_TOP_REENTRY")); off(); });
    run("SIDE arrival before TOP is a position fault", [] { reset(); configure(); command("START"); sensor(SIDE_PIN,true); tick(10); CHECK(state == FAULT && !strcmp(lastReason,"UNEXPECTED_SIDE_BEFORE_SIDE_MOVE")); off(); });
    run("SIDE arrival during camera ejection stops the sequence", [] { reset(); configure(); topWait(); command("TEST CAM_PASS"); sensor(SIDE_PIN,true); tick(10); CHECK(state == FAULT && !axes[0].moving); off(); });
    run("blocked SIDE before MCP advance faults", [] { reset(); configure(); topWait(); sensor(SIDE_PIN,true); tick(10); command("TEST MCP_PASS"); tick(1100); CHECK(state == FAULT); off(); });
    run("sensor wait and hard motor timeout", [] { reset(); configure(); command("SET_TIMEOUT 100"); command("START"); tick(100); CHECK(state == FAULT); off(); reset(); configure(); sensorTimeoutMs = 20000; command("START"); tick(10000); CHECK(state == FAULT && !strcmp(lastReason,"MOTOR_10000MS_LIMIT")); off(); });
    run("LIVE requires actual ping and no TEST verdicts", [] { reset(); configure(); command("MODE LIVE"); command("START"); CHECK(state == IDLE); command("PING T1"); topWait(); command("TEST CAM_PASS"); CHECK(state == WAIT_TOP_RESULT); off(); command("TOP_RESULT " + ids() + " CAMERA_MODULE PASS"); CHECK(state == EJECT_OUT); });
    run("LIVE heartbeat timeout cancels pending physical sequence", [] { reset(); configure(); command("MODE LIVE"); command("PING T1"); command("START"); tick(4999); CHECK(state == SEEK_TOP); tick(); CHECK(state == FAULT && !strcmp(lastReason,"PC_HEARTBEAT_TIMEOUT")); off(); });
    run("invalid values and configuration rejected during process", [] { reset(); configure(); const auto old = timings[T_TOP]; command("SET_TOP -1"); command("SET_PWM 999999999999"); CHECK(timings[T_TOP] == old && pwm == DEFAULT_PWM); command("START"); command("SET_TOP 999"); CHECK(state == SEEK_TOP && timings[T_TOP] == old); });
    run("long or incomplete serial input stops active motor", [] { reset(); configure(); command("START"); feed(std::string(170,'A')); CHECK(state == FAULT); off(); reset(); configure(); command("START"); feed("TOP_RES"); tick(1000); CHECK(state == FAULT && discardLine); off(); });
    run("blocked UART and repeated STATUS never delay motor deadline", [] { reset(); configure(); command("SET_TOP 125"); command("START"); Serial.txBlocked = true; const auto at = hostNow; sensor(TOP_PIN,true); for (int i=0;i<125;++i) { command("STATUS"); tick(); } CHECK(state == TOP_SETTLE && elapsedMs(motorOffAt,at) == 125 && droppedLogs > 0); off(); });
    run("millis wrap preserves detection and travel durations", [] { reset(0xfffffe00U); configure(); topWait(); sideWait(); command("TEST SIDE_PASS"); waitFor(MOVE_SERVO2); const auto on = motorAt; tick(200); CHECK(state == SERVO2_SETTLE && elapsedMs(motorOffAt,on) == 200); off(); });
    run("request/cycle exhaustion needs fresh session", [] { reset(); configure(); nextCycle = 0xffffffffU; command("START"); CHECK(state == IDLE); command("SESSION T1"); command("START"); CHECK(state == IDLE); command("SESSION T2"); command("START"); CHECK(state == SEEK_TOP); });
    run("unknown FSM state faults instead of actuating", [] { reset(); configure(); state = static_cast<State>(250); tick(); CHECK(state == FAULT); off(); });
    run("standalone TOP needs only TOP delay", [] { reset(); command("TOP"); CHECK(state == IDLE); off(); command("SET_TOP 123"); command("TOP"); CHECK(state == CAL_SEEK_SENSOR && !session[0]); const auto edge = hostNow; sensor(TOP_PIN,true); tick(122); CHECK(state == CAL_STOP_DELAY && motorOutput); tick(); CHECK(state == IDLE && calibration.finished && elapsedMs(calibration.outputOffAt,edge) == 123); off(); CHECK(hostServoEvents.empty() && !cycle.id && !cycle.request); });
    run("standalone SIDE independent of TOP and servo config", [] { reset(); sensor(TOP_PIN,true); tick(20); command("SET_SIDE 250"); command("SIDE"); CHECK(state == CAL_SEEK_SENSOR); const auto edge = hostNow; sensor(SIDE_PIN,true); tick(250); CHECK(state == IDLE && calibration.target == 1 && elapsedMs(calibration.outputOffAt,edge) == 250); off(); CHECK(hostServoEvents.empty() && !cycle.id); });
    run("calibration ignores non-target events", [] { reset(); command("SET_TOP 50"); command("TOP"); sensor(SIDE_PIN,true); tick(20); CHECK(state == CAL_SEEK_SENSOR); sensor(SIDE_PIN,false); tick(20); sensor(TOP_PIN,true); tick(50); CHECK(state == IDLE); off(); CHECK(hostServoEvents.empty()); });
    run("calibration supports zero delay and filters noise", [] { reset(); command("SET_TOP 0"); command("TOP"); sensor(TOP_PIN,true); tick(4); sensor(TOP_PIN,false); tick(20); CHECK(state == CAL_SEEK_SENSOR); const auto edge = hostNow; sensor(TOP_PIN,true); tick(10); CHECK(state == IDLE && elapsedMs(calibration.outputOffAt,edge) == 10); off(); });
    run("calibration repeats without CLEAR and preserves new delay", [] { reset(); command("SET_TOP 40"); command("TOP"); sensor(TOP_PIN,true); tick(40); CHECK(state == IDLE); const auto first = calibration.id; command("SET_TOP 60"); command("TOP"); CHECK(calibration.id == first && state == IDLE); sensor(TOP_PIN,false); tick(100); command("TOP"); CHECK(state == CAL_RESTART_WAIT); waitFor(CAL_SEEK_SENSOR); sensor(TOP_PIN,true); tick(60); CHECK(state == IDLE && calibration.id == first + 1 && calibration.delayMs == 60); });
    run("calibration STOP cancels queued restart", [] { reset(); command("SET_TOP 20"); command("TOP"); sensor(TOP_PIN,true); tick(20); sensor(TOP_PIN,false); tick(100); command("TOP"); CHECK(state == CAL_RESTART_WAIT); command("STOP"); tick(2000); CHECK(state == STOPPED && calibration.finished); off(); CHECK(hostServoEvents.empty()); });
    run("calibration target must stay clear during restart gap", [] { reset(); command("SET_TOP 20"); command("TOP"); sensor(TOP_PIN,true); tick(20); sensor(TOP_PIN,false); tick(100); command("TOP"); sensor(TOP_PIN,true); tick(10); CHECK(state == FAULT); off(); });
    run("calibration timeout and hard output limit", [] { reset(); command("SET_TOP 10"); command("SET_TIMEOUT 100"); command("TOP"); tick(100); CHECK(state == FAULT && calibration.finished); off(); reset(); command("SET_SIDE 10"); sensorTimeoutMs = 20000; command("SIDE"); tick(10000); CHECK(state == FAULT && calibration.finished); off(); });
    run("calibration busy cannot be converted into AI or ejection", [] { reset(); command("SET_TOP 100"); command("TOP"); command("START"); command("SIDE"); command("TEST CAM_PASS"); command("SET_TOP 900"); CHECK(state == CAL_SEEK_SENSOR && calibration.delayMs == 100 && timings[T_TOP] == 100); sensor(TOP_PIN,true); tick(100); CHECK(state == IDLE && !cycle.id && hostServoEvents.empty()); });
    run("calibration rejects LIVE and active manual servo ramp", [] { reset(); command("SET_TOP 100"); command("MODE LIVE"); command("TOP"); CHECK(state == IDLE); off(); command("MODE BENCH"); command("S1 100"); command("S1 170"); command("TOP"); CHECK(state == IDLE && !calibration.id); off(); });
    run("calibration handles millis wrap and blocked UART", [] { reset(0xffffff80U); command("SET_SIDE 200"); command("SIDE"); Serial.txBlocked = true; const auto edge = hostNow; sensor(SIDE_PIN,true); tick(200); CHECK(state == IDLE && elapsedMs(calibration.outputOffAt,edge) == 200); off(); CHECK(hostServoEvents.empty()); });
    run("integrated START still enforces settings after calibration", [] { reset(); command("SET_TOP 20"); command("TOP"); sensor(TOP_PIN,true); tick(20); sensor(TOP_PIN,false); tick(100); command("START"); CHECK(state == IDLE && !cycle.id); off(); configure(); topWait(); command("TEST CAM_PASS"); waitFor(WAIT_CLEAR); CHECK(cycle.route == CAMERA_OK); });
    run("TOP670 then servo1 with product still covering sensor", [] { reset(); command("SET_TOP 670"); command("TOP"); sensor(TOP_PIN,true); tick(670); CHECK(state == IDLE && sensors[0].rawLow); command("S1 180"); command("S1 0"); tick(2000); CHECK(axes[0].output == 0 && axes[0].home == -1 && !session[0] && !cycle.id); off(); });
    run("SIDE900 then servo2 without removing product", [] { reset(); sensor(TOP_PIN,true); tick(20); command("SET_SIDE 900"); command("SIDE"); sensor(SIDE_PIN,true); tick(900); CHECK(state == IDLE && sensors[1].rawLow); command("S2 180"); command("S2 0"); tick(2000); CHECK(axes[1].output == 0 && axes[1].home == -1 && !cycle.id); off(); });
    run("SIDE900 MOVE2 then servo2 without HOME AI or CLEAR", [] { reset(); command("SET_SIDE 900"); command("SIDE"); sensor(SIDE_PIN,true); tick(900); const auto stoppedAt = motorOffAt; command("MOVE2 250"); CHECK(state == CAL_RESTART_WAIT); off(); waitFor(CAL_TIMED_MOVE); CHECK(elapsedMs(motorAt,stoppedAt) == 1000); const auto on = motorAt; tick(249); CHECK(motorOutput); tick(); CHECK(state == IDLE && elapsedMs(motorOffAt,on) == 250 && sensors[1].rawLow); command("S2 180"); command("S2 0"); tick(2000); CHECK(axes[1].output == 0 && timings[T_MOVE2] == 250 && !cycle.id); off(); });
    run("MOVE2 accepts covered sensors and remembers explicit duration", [] { reset(); sensor(TOP_PIN,true); sensor(SIDE_PIN,true); tick(20); command("MOVE2 150"); CHECK(state == CAL_TIMED_MOVE); tick(150); CHECK(state == IDLE && timingSet[T_MOVE2] && timings[T_MOVE2] == 150); off(); command("MOVE2"); waitFor(CAL_TIMED_MOVE); tick(150); CHECK(state == IDLE && calibration.id == 2); });
    run("zero MOVE2 never applies motor PWM", [] { reset(); const auto writes = hostWrites.size(); command("MOVE2 0"); CHECK(state == IDLE && calibration.finished && !calibration.started && timingSet[T_MOVE2] && timings[T_MOVE2] == 0); CHECK(hostWrites.size() == writes); off(); });
    run("MOVE2 unset or invalid range cannot start", [] { reset(); command("MOVE2"); command("MOVE2 -1"); command("MOVE2 5001"); CHECK(state == IDLE && !calibration.id && !timingSet[T_MOVE2]); off(); });
    run("STOP permits new explicit servo command with sensor LOW", [] { reset(); sensor(TOP_PIN,true); tick(20); command("STOP"); command("S1 180"); command("S1 90"); tick(1000); CHECK(state == STOPPED && axes[0].output == 90000 && sensors[0].rawLow); off(); });
    run("stopped bench settings and SIDE do not require empty TOP", [] { reset(); sensor(TOP_PIN,true); tick(20); command("STOP"); command("SET_SIDE 100"); command("V2 60"); command("SIDE"); CHECK(state == CAL_SEEK_SENSOR); sensor(SIDE_PIN,true); tick(100); CHECK(state == STOPPED && timings[T_SIDE] == 100 && axes[1].speed == 60); command("S2 100"); CHECK(axes[1].known); off(); });
    run("fault allows servo setup but motor retry requires acknowledgment", [] { reset(); command("SET_TOP 20"); command("SET_TIMEOUT 100"); command("TOP"); tick(100); CHECK(state == FAULT); command("S1 120"); CHECK(axes[0].output == 120000); command("MOVE2 100"); CHECK(state == FAULT); off(); command("RESUME"); CHECK(state == IDLE); command("MOVE2 100"); waitFor(CAL_TIMED_MOVE); tick(100); CHECK(state == IDLE); off(); });
    run("LIVE STOP does not unlock manual servo until BENCH takeover", [] { reset(); configure(); command("MODE LIVE"); command("STOP"); command("S1 90"); CHECK(axes[0].target == 180000 && state == STOPPED); command("BENCH"); command("S1 90"); tick(1000); CHECK(!liveMode && state == STOPPED && axes[0].output == 90000); off(); });
    run("BENCH cancels pending AUTO and rejects old inspection result", [] { reset(); configure(); topWait(); const auto old = ids(); const auto passage = cycle.id; command("BENCH"); CHECK(state == STOPPED && !cycle.request && cycle.id == passage); command("TOP_RESULT " + old + " CAMERA_MODULE PASS"); CHECK(state == STOPPED); command("S1 100"); tick(1000); CHECK(axes[0].output == 100000); command("MOVE2 100"); waitFor(CAL_TIMED_MOVE); tick(100); CHECK(state == STOPPED && cycle.id == passage); command("START"); CHECK(state == STOPPED); off(); });
    run("servo commands cannot overlap pending or active belt jog", [] { reset(); command("MOVE2 50"); command("S1 100"); CHECK(!axes[0].known && state == CAL_TIMED_MOVE); tick(50); command("MOVE2 50"); CHECK(state == CAL_RESTART_WAIT); command("S1 100"); CHECK(!axes[0].known); command("STOP"); tick(1500); CHECK(state == STOPPED); off(); });
    run("MOVE2 refuses an unfinished manual servo ramp", [] { reset(); command("S2 180"); command("S2 0"); command("MOVE2 100"); CHECK(state == IDLE && !calibration.id && !timingSet[T_MOVE2]); off(); tick(1500); command("MOVE2 100"); CHECK(state == CAL_TIMED_MOVE); });
    run("STOP cancels an active timed MOVE2 and no delayed restart", [] { reset(); command("MOVE2 500"); tick(100); command("STOP"); tick(2000); CHECK(state == STOPPED && calibration.finished && !axes[0].moving); off(); command("S2 100"); CHECK(axes[1].known && state == STOPPED); });
    run("MOVE2 duration stays accurate with UART blocked and millis wrap", [] { reset(0xffffff00U); sensor(SIDE_PIN,true); tick(20); command("MOVE2 500"); const auto on = motorAt; Serial.txBlocked = true; tick(500); CHECK(state == IDLE && elapsedMs(motorOffAt,on) == 500); off(); });
    run("blocked TOP still requires a new detection but servo stays usable", [] { reset(); command("SET_TOP 670"); sensor(TOP_PIN,true); tick(20); command("TOP"); CHECK(state == IDLE && !calibration.id); command("S1 90"); CHECK(axes[0].known && axes[0].output == 90000); off(); });
    run("real boot loads all confirmed constants without motion", [] { reset(0,true); CHECK(timings[T_TOP] == 670 && timings[T_SIDE] == 900 && timings[T_MOVE2] == 2500); CHECK(timingSet[0] && timingSet[1] && timingSet[2] && !timingSet[3]); CHECK(pwm == 128 && filterMs == 5 && resultTimeoutMs == 120000); CHECK(axes[0].home == 180 && axes[0].eject == 0 && axes[1].home == 0 && axes[1].eject == 180 && axes[0].speed == 220 && axes[1].speed == 220); CHECK(!externalSessionBound && !strcmp(session,DEFAULT_BENCH_SESSION)); tick(2000); CHECK(state == IDLE && hostServoEvents.empty() && !axes[0].known && !axes[1].known && droppedLogs == 0); off(); });
    run("boot START still needs explicit HOME commands", [] { reset(0,true); command("START"); CHECK(state == IDLE && hostServoEvents.empty()); command("HOME1"); tick(301); command("START"); CHECK(state == IDLE && !axes[1].known); command("HOME2"); tick(301); command("START"); CHECK(state == SEEK_TOP && motorOutput == 128 && !externalSessionBound); });
    run("default camera normal uses only HOME START TEST commands", [] { reset(0,true); command("HOME1"); tick(301); command("HOME2"); tick(301); command("START"); CHECK(state == SEEK_TOP); const auto at = hostNow; sensor(TOP_PIN,true); tick(669); CHECK(motorOutput); tick(); CHECK(state == TOP_SETTLE && elapsedMs(motorOffAt,at) == 670); tick(300); CHECK(state == WAIT_TOP_RESULT); sensor(TOP_PIN,false); tick(100); command("TEST CAM_PASS"); waitFor(WAIT_CLEAR); CHECK(cycle.route == CAMERA_OK && cycle.simulated && axes[0].output == 180000 && axes[1].output == 0 && homeReady(0) && homeReady(1)); off(); });
    run("default MCP normal stops 900ms and moves 2500ms before servo2", [] { reset(0,true); command("HOME1"); command("HOME2"); tick(301); command("START"); sensor(TOP_PIN,true); tick(970); CHECK(state == WAIT_TOP_RESULT); sensor(TOP_PIN,false); tick(100); command("TEST MCP_PASS"); waitFor(SEEK_SIDE); const auto sideAt = hostNow; sensor(SIDE_PIN,true); tick(899); CHECK(motorOutput); tick(); CHECK(state == SIDE_SETTLE && elapsedMs(motorOffAt,sideAt) == 900); tick(300); sensor(SIDE_PIN,false); tick(100); command("TEST SIDE_PASS"); waitFor(MOVE_SERVO2); const auto on = motorAt; tick(2499); CHECK(motorOutput && !axes[1].moving); tick(); CHECK(state == SERVO2_SETTLE && elapsedMs(motorOffAt,on) == 2500); waitFor(WAIT_CLEAR); CHECK(cycle.route == MCP_OK && cycle.simulated && axes[0].output == 180000 && axes[1].output == 0 && homeReady(1)); off(); });
    run("serial overrides apply temporarily and reboot restores top constants", [] { reset(0,true); command("SET_TOP 123"); command("SET_SIDE 321"); command("SET_MOVE2 456"); command("SET_FILTER 10"); command("SET_HOME2 10"); command("V2 60"); CHECK(timings[T_TOP] == 123 && filterMs == 10 && axes[1].home == 10 && axes[1].speed == 60); reset(0,true); CHECK(timings[T_TOP] == 670 && timings[T_SIDE] == 900 && timings[T_MOVE2] == 2500 && filterMs == 5 && axes[1].home == 0 && axes[1].speed == 220); CHECK(hostServoEvents.empty()); off(); });
    run("unbound local default rejects structured real inspection results", [] { reset(0,true); command("HOME1"); command("HOME2"); tick(301); command("START"); sensor(TOP_PIN,true); tick(970); CHECK(state == WAIT_TOP_RESULT); const auto old = ids(); command("TOP_RESULT " + old + " CAMERA_MODULE PASS"); CHECK(state == WAIT_TOP_RESULT && cycle.top == NOT_RUN); command("INSPECT_ERROR " + old); CHECK(state == WAIT_TOP_RESULT); command("TEST CAM_PASS"); CHECK(state == EJECT_OUT); });
    run("LIVE must bind fresh external session despite default local name", [] { reset(0,true); command("HOME1"); command("HOME2"); tick(301); command("MODE LIVE"); command("PING BENCH_LOCAL"); command("START"); CHECK(state == IDLE && !externalSessionBound && !heartbeatSeen); off(); command("SESSION PC_NEW01"); command("PING PC_NEW01"); command("START"); CHECK(state == SEEK_TOP && externalSessionBound); });
    run("reserved bench name cannot reset an external session's counters", [] { reset(0,true); command("SESSION PC_NEW01"); nextCycle = 8; nextRequest = 9; command("SESSION BENCH_LOCAL"); CHECK(!strcmp(session,"PC_NEW01") && externalSessionBound && nextCycle == 8 && nextRequest == 9); });
    run("default profile does not invent an AUX transfer time", [] { reset(0,true); command("HOME1"); command("HOME2"); tick(301); command("START"); sensor(TOP_PIN,true); tick(970); command("TEST CAM_LENS_MISSING"); CHECK(state == WAIT_AUX_READY); command("TEST AUX_READY"); CHECK(state == WAIT_AUX_READY && !timingSet[T_TRANSFER]); off(); });
    run("local session cannot accept stale structured AUX_READY", [] { reset(0,true); command("SET_TRANSFER 100"); command("HOME1"); command("HOME2"); tick(301); command("START"); sensor(TOP_PIN,true); tick(970); command("TEST CAM_LENS_MISSING"); command("AUX_READY BENCH_LOCAL 1 CAM_LENS_MISSING"); CHECK(state == WAIT_AUX_READY); off(); command("TEST AUX_READY"); CHECK(state == RESTART_WAIT || state == TRANSFER_AUX); });
    run("rejected LOW pulses preserve clear state for both sensors", [] {
      reset(0,true); CHECK(filterMs == 5);
      const auto topClearAt = sensors[0].clearAt, sideClearAt = sensors[1].clearAt;
      for (int n=0; n<12; ++n) {
        sensor(TOP_PIN,true); sensor(SIDE_PIN,true); tick(1);
        CHECK(clearSensor(0) && clearSensor(1));
        sensor(TOP_PIN,false); sensor(SIDE_PIN,false); tick(39);
      }
      CHECK(sensors[0].clearAt == topClearAt && sensors[1].clearAt == sideClearAt);
      CHECK(sensors[0].sequence == 0 && sensors[1].sequence == 0); off();
    });
    run("boot HIGH qualification still requires full clear interval", [] {
      reset(0,true); sensors[0] = Sensor{}; sensors[0].changedAt = hostNow;
      const auto highAt = hostNow; loop(); tick(4); CHECK(!sensors[0].known && !clearSensor(0));
      tick(); CHECK(sensors[0].known && !clearSensor(0));
      for(int n=0;n<2;++n) { tick(30); sensor(TOP_PIN,true); tick(1); sensor(TOP_PIN,false); }
      tick(99 - elapsedMs(hostNow,highAt)); CHECK(!clearSensor(0));
      tick(); CHECK(clearSensor(0) && sensors[0].clearAt == highAt); off();
    });
    run("qualified product LOW clears readiness at filter boundary", [] {
      reset(0,true); sensor(TOP_PIN,true); tick(4);
      CHECK(clearSensor(0) && sensors[0].sequence == 0);
      tick(); CHECK(!clearSensor(0) && sensors[0].sequence == 1 && sensors[0].stableLow); off();
    });
    run("accepted HIGH waits 100ms without restarting on rejected LOW", [] {
      reset(0,true); sensor(TOP_PIN,true); tick(5); CHECK(!clearSensor(0));
      sensor(TOP_PIN,false); const auto highAt = hostNow; tick(5); CHECK(!clearSensor(0));
      tick(40); sensor(TOP_PIN,true); tick(1); sensor(TOP_PIN,false);
      tick(99 - elapsedMs(hostNow,highAt)); CHECK(!clearSensor(0));
      tick(); CHECK(clearSensor(0) && sensors[0].clearAt == highAt); off();
    });
    run("short HIGH gaps cannot declare occupied path empty", [] {
      reset(0,true); sensor(TOP_PIN,true); tick(5);
      for(int n=0;n<10;++n) { sensor(TOP_PIN,false); tick(1); sensor(TOP_PIN,true); tick(20); CHECK(!clearSensor(0)); }
      CHECK(sensors[0].sequence == 1 && sensors[0].stableLow); off();
    });
    run("START tolerates rejected pulses but real TOP uses original stop edge", [] {
      reset(0,true); command("HOME1"); command("HOME2"); tick(301);
      for(int n=0;n<6;++n) { sensor(TOP_PIN,true); tick(1); sensor(TOP_PIN,false); tick(39); }
      command("START"); CHECK(state == SEEK_TOP && cycle.id == 0);
      const auto edge = hostNow; sensor(TOP_PIN,true); tick(4); CHECK(cycle.id == 0);
      tick(); CHECK(cycle.id == 1); tick(665);
      CHECK(state == TOP_SETTLE && elapsedMs(motorOffAt,edge) == 670); off();
    });
    run("standalone TOP uses filtered empty readiness", [] {
      reset(0,true); for(int n=0;n<5;++n) { sensor(TOP_PIN,true); tick(1); sensor(TOP_PIN,false); tick(39); }
      command("TOP"); CHECK(state == CAL_SEEK_SENSOR && hostServoEvents.empty());
      const auto edge = hostNow; sensor(TOP_PIN,true); tick(670);
      CHECK(state == IDLE && elapsedMs(calibration.outputOffAt,edge) == 670 && !cycle.id); off();
    });
    run("qualified SIDE blocks START with explicit missing condition", [] {
      reset(0,true); command("HOME1"); command("HOME2"); tick(301);
      sensor(SIDE_PIN,true); tick(5); Serial.output.clear(); command("START"); tick(30);
      CHECK(state == IDLE && !clearSensor(1)); off();
      CHECK(Serial.output.find("READY SESSION=1 TOP_TIME=1 SIDE_TIME=1 MOVE2_TIME=1 S1_HOME=1 S2_HOME=1 TOP_CLEAR=1 SIDE_CLEAR=0") != std::string::npos);
    });
    run("filtered clear age handles millis wrap", [] {
      reset(0xffffff70U,true); sensor(TOP_PIN,true); tick(5);
      sensor(TOP_PIN,false); const auto highAt = hostNow; tick(5);
      tick(40); sensor(TOP_PIN,true); tick(1); sensor(TOP_PIN,false);
      tick(99 - elapsedMs(hostNow,highAt)); CHECK(!clearSensor(0)); tick();
      CHECK(clearSensor(0) && elapsedMs(hostNow,highAt) == 100); off();
    });
    run("CLEAR cannot erase occupied product and never restarts motor", [] {
      reset(0,true); sensor(TOP_PIN,true); tick(5); command("STOP"); command("CLEAR");
      CHECK(state == STOPPED); off(); sensor(TOP_PIN,false); tick(100);
      sensor(TOP_PIN,true); tick(1); sensor(TOP_PIN,false); command("CLEAR");
      CHECK(state == IDLE); tick(1000); off(); CHECK(hostServoEvents.empty());
    });
    std::cout << "PASS " << passed << " host main-sort logic groups\n";
  } catch (const std::exception &e) { std::cerr << "FAIL [" << current << "]: " << e.what() << "\n"; return 1; }
  return 0;
}
