// Actual Mega integration and maintained host-only Arduino/Servo stubs.
#define main historical_estop_fixture_main
#include "../integration/main_aux_sorting/test.cpp"
#undef main
namespace E = MainAux::Environment;
void flush() { for (unsigned i = 0; i < 250; ++i) I::update(); }
void fresh() { reset(); flush(); Serial.output.clear(); }
void openContact() { hostInputs[26] = HIGH; I::update(); }
void closeContact() { hostInputs[26] = LOW; I::update(); }
void recover() {
  command("BENCH"); command("VERIFYEMPTY"); command("RESUME");
  CHECK(!I::estopLatched && !A::stopLatched); allOff();
}
void manualFresh() { fresh(); command("SESSION ESTOP_CASE"); command("PING ESTOP_CASE"); }
void request(unsigned token, const char *payload) { command("MANUAL ESTOP_CASE " + std::to_string(token) + " " + payload); }
size_t occurrences(const std::string &haystack, const std::string &needle) {
  size_t n = 0, at = 0; while ((at = haystack.find(needle, at)) != std::string::npos) { ++n; at += needle.size(); } return n;
}
int main() {
  unsigned count = 0; const char *current = "";
  const auto run = [&](const char *name, const std::function<void()> &f) { current = name; f(); ++count; std::cout << "PASS " << name << "\n"; };
  try {
    run("closed NC boot never moves or attaches servo", [] { fresh(); CHECK(MainAuxSettings::ESTOP_INPUT_PIN == 26); CHECK(!I::estopLatched && M::state == M::IDLE); allOff(); CHECK(hostServoEvents.empty()); });
    run("open NC boot fails stopped and latches", [] { fresh(); hostInputs[26] = HIGH; I::begin(); flush(); CHECK(I::estopLatched && M::state == M::STOPPED && A::stopLatched); CHECK(!strcmp(M::lastReason, "ESTOP_INPUT_OPEN")); allOff(); CHECK(hostServoEvents.empty()); });
    run("held open generates one initial stop only", [] { fresh(); openContact(); flush(); const auto stops = occurrences(Serial.output, "HALT REASON=ESTOP_INPUT_OPEN"); CHECK(stops == 1); tick(10000); flush(); CHECK(occurrences(Serial.output, "HALT REASON=ESTOP_INPUT_OPEN") == stops); CHECK(occurrences(Serial.output, "ESTOP_LATCHED PIN=26") == 1); allOff(); });
    run("status exact ZIP ESTOP contract closed and latched", [] { fresh(); command("STATUS"); flush(); CHECK(Serial.output.find("ESTOP_PIN=26 NC_OPEN=0 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME\n") != std::string::npos); openContact(); command("LINK_STATUS"); flush(); CHECK(Serial.output.find("ESTOP_PIN=26 NC_OPEN=1 LATCH=1 RESET=VERIFYEMPTY_THEN_RESUME\n") != std::string::npos); });
    run("main actual output stops when input opens", [] { fresh(); homes(); command("START"); state(M::SEEK_TOP); CHECK(M::motorOutput); openContact(); CHECK(M::state == M::STOPPED && !M::cycle.request && I::estopLatched); allOff(); });
    run("both automatic motors stop and route remains evidence", [] { fresh(); homes(); I::transferMs[0] = MainAuxSettings::TRANSFER_TOP_MS; I::mapping[2] = 1; top(); command("TEST CAM_LENS_MISSING"); waitFor([] { return A::belt.output && M::motorOutput; }); openContact(); CHECK(I::handoff.phase == I::ABORTED && M::cycle.route == M::LENS_ROUTE && M::cycle.defects == 4); allOff(); tick(10000); allOff(); });
    run("pending auxiliary reversal is cancelled and never restarts", [] { manualFresh(); request(1, "AUX 128 10"); tick(10); request(2, "AUX -128 300"); CHECK(A::belt.pending == -128); openContact(); CHECK(!A::belt.pending && !I::manual.active); tick(11000); allOff(); });
    run("S1 slew frozen with no new servo commands after open", [] { manualFresh(); request(1, "SERVO 1 180"); tick(); request(2, "SERVO 1 0"); tick(100); CHECK(M::axes[0].moving); const auto events = hostServoEvents.size(); openContact(); CHECK(!M::axes[0].moving && M::axes[0].target == M::axes[0].output); tick(3000); CHECK(hostServoEvents.size() == events); allOff(); });
    run("guide slew frozen with no new servo commands after open", [] { manualFresh(); request(1, "SERVO 3 5"); tick(); request(2, "SERVO 3 157"); tick(100); CHECK(A::guide.moving); const auto events = hostServoEvents.size(); openContact(); CHECK(!A::guide.moving && A::guide.target == A::guide.output); tick(3000); CHECK(hostServoEvents.size() == events); allOff(); });
    run("contact release alone retains STOP latch and no restart", [] { fresh(); openContact(); closeContact(); CHECK(I::estopLatched && A::stopLatched && M::state == M::STOPPED); tick(12000); CHECK(I::estopLatched && M::state == M::STOPPED); allOff(); });
    run("automatic manual and configuration commands denied while latched", [] { for (const auto *line : {"START", "CLEAR", "HOME1", "HOME2", "S1 0", "S2 180", "TOP", "SIDE", "MOVE2 100", "SESSION OTHER", "MODE LIVE", "SET_PWM 100", "SET_TRANSFER_TOP 300", "MAP CAM_LENS_MISSING END", "MANUAL ESTOP_CASE 1 MAIN 128 300", "MANUAL ESTOP_CASE 2 AUX 128 300", "MANUAL ESTOP_CASE 3 SERVO 3 157"}) { manualFresh(); const auto topTime = I::transferMs[0]; openContact(); closeContact(); Serial.output.clear(); command(line); flush(); CHECK(I::estopLatched && M::state == M::STOPPED && I::transferMs[0] == topTime && !I::manual.active && M::pwm == 128); CHECK(Serial.output.find("REJECT ESTOP_LATCHED:") != std::string::npos); allOff(); CHECK(hostServoEvents.empty()); } });
    run("RESUME while contact still OPEN denied even after VERIFYEMPTY", [] { fresh(); openContact(); command("VERIFYEMPTY"); CHECK(I::estopEmptyVerified); command("RESUME"); flush(); CHECK(I::estopLatched && A::stopLatched); CHECK(Serial.output.find("REJECT RESUME: NC ESTOP input still OPEN") != std::string::npos); allOff(); });
    run("RESUME before VERIFYEMPTY denied after contact release", [] { fresh(); openContact(); closeContact(); command("RESUME"); CHECK(I::estopLatched && A::stopLatched && M::state == M::STOPPED); allOff(); });
    run("stopped BENCH VERIFYEMPTY RESUME releases with success evidence", [] { fresh(); openContact(); closeContact(); recover(); flush(); CHECK(M::state == M::IDLE && !strcmp(M::lastReason, "BENCH_RETRY_ACK")); CHECK(Serial.output.find("ESTOP_LATCH_CLEARED:") != std::string::npos); CHECK(hostServoEvents.empty()); tick(6000); allOff(); });
    run("LIVE can enter BENCH while latched then explicitly recover", [] { manualFresh(); command("MODE LIVE"); openContact(); closeContact(); command("VERIFYEMPTY"); command("RESUME"); CHECK(I::estopLatched && M::liveMode); command("BENCH"); CHECK(!M::liveMode && I::estopLatched); command("RESUME"); CHECK(I::estopLatched); command("VERIFYEMPTY"); command("RESUME"); CHECK(!I::estopLatched && M::state == M::IDLE && !M::liveMode); allOff(); CHECK(hostServoEvents.empty()); });
    run("recovered passage retains STOPPED until separate CLEAR", [] { fresh(); homes(); top(); const auto passage = M::cycle.id; const auto request = M::cycle.request; CHECK(request); openContact(); closeContact(); hostInputs[22] = HIGH; tick(110); recover(); CHECK(M::state == M::STOPPED && M::cycle.id == passage && !M::cycle.request); command("CLEAR"); CHECK(M::state == M::IDLE && !M::cycle.id); allOff(); });
    run("new physical opening invalidates previous empty acknowledgement", [] { fresh(); openContact(); closeContact(); command("VERIFYEMPTY"); CHECK(I::estopEmptyVerified); openContact(); closeContact(); CHECK(!I::estopEmptyVerified); command("RESUME"); CHECK(I::estopLatched); command("VERIFYEMPTY"); command("RESUME"); CHECK(!I::estopLatched); allOff(); });
    run("STOP or BENCH after acknowledgement requires a fresh VERIFYEMPTY", [] { for (const auto *line : {"STOP", "BENCH"}) { fresh(); openContact(); closeContact(); command("VERIFYEMPTY"); command(line); command("RESUME"); CHECK(I::estopLatched); command("VERIFYEMPTY"); command("RESUME"); CHECK(!I::estopLatched); allOff(); } });
    run("open input sampled before complete serial movement command", [] { manualFresh(); hostInputs[26] = HIGH; command("MANUAL ESTOP_CASE 1 MAIN 128 300"); CHECK(I::estopLatched && !I::manual.active); allOff(); for (const auto &write : hostWrites) if (write.first == 2 || write.first == 3 || write.first == 5 || write.first == 6) CHECK(write.second == 0); });
    run("open during partial receive invalidates pending START", [] { fresh(); homes(); Serial.input += "STA"; while (Serial.available()) I::update(); hostInputs[26] = HIGH; Serial.input += "RT\n"; while (Serial.available()) I::update(); CHECK(I::estopLatched && M::state == M::STOPPED); allOff(); });
    run("environment measurement and query continue during latch", [] { fresh(); E::lastSampleAt = hostNow - MainAuxSettings::ENV_SAMPLE_MS; I::update(); CHECK(E::samplePhase == E::START_LOW); openContact(); tick(20); CHECK(E::samplePhase == E::RECEIVING); command("ENVSTATUS"); command("MUTE"); command("UNMUTE"); tick(8); flush(); CHECK(I::estopLatched && E::samplePhase == E::SAMPLE_IDLE); CHECK(Serial.output.find("ENV,1,") != std::string::npos && Serial.output.find("ENV_ACK,MUTE\n") != std::string::npos && Serial.output.find("ENV_ACK,UNMUTE\n") != std::string::npos); allOff(); });
    run("ENV_SET applies with OPEN or released NC while preserving stopped passage and latch", [] {
      for (bool released : {false, true}) {
        fresh(); homes(); top(); side(); openContact();
        if (released) { closeContact(); command("VERIFYEMPTY"); CHECK(I::estopEmptyVerified); }
        const auto passage = M::cycle.id, token = I::manual.token;
        const auto route = M::cycle.route; const auto defects = M::cycle.defects;
        const auto topResult = M::cycle.top; const auto servoEvents = hostServoEvents.size();
        const bool verified = I::estopEmptyVerified; const std::string reason = M::lastReason;
        command("ENV_SET,30.0,65.0,35.0,80.0"); flush();
        CHECK(Serial.output.find("ENV_ACK,SET,30.0,65.0,35.0,80.0\n") != std::string::npos);
        CHECK(E::warningTemperature == 300 && E::criticalHumidity == 800);
        CHECK(I::estopLatched && A::stopLatched && I::estopEmptyVerified == verified && !I::manual.active && I::manual.token == token);
        CHECK(M::state == M::STOPPED && M::cycle.id == passage && !M::cycle.request && M::cycle.route == route && M::cycle.defects == defects && M::cycle.top == topResult);
        CHECK(reason == M::lastReason && hostServoEvents.size() == servoEvents); allOff();
        tick(10000); CHECK(I::estopLatched && A::stopLatched && M::state == M::STOPPED && M::cycle.id == passage); allOff();
      }
    });
    run("NC opening during partial ENV_SET stops motion before applying alarm settings", [] {
      fresh(); homes(); top(); command("TEST MCP_PASS"); state(M::SEEK_SIDE);
      CHECK(M::motorOutput == 128); const auto passage = M::cycle.id;
      Serial.input += "ENV_SET,30.0,65.0,"; while (Serial.available()) I::update();
      hostInputs[26] = HIGH; Serial.input += "35.0,80.0\n";
      while (Serial.available()) I::update(); flush();
      CHECK(E::warningTemperature == 300 && Serial.output.find("ENV_ACK,SET,30.0,65.0,35.0,80.0\n") != std::string::npos);
      CHECK(I::estopLatched && A::stopLatched && M::state == M::STOPPED && M::cycle.id == passage && !M::cycle.request);
      CHECK(!strcmp(M::lastReason, "ESTOP_INPUT_OPEN")); allOff();
    });
    run("invalid environment thresholds remain rejected with NC latch", [] {
      fresh(); openContact(); command("ENV_SET,35.0,65.0,35.0,80.0"); flush();
      CHECK(Serial.output.find("ENV_ERR,BAD_THRESHOLDS\n") != std::string::npos && E::warningTemperature == 280);
      CHECK(I::estopLatched && A::stopLatched && M::state == M::STOPPED); allOff();
    });
    run("PING STATUS HELP and DETACH remain available", [] { manualFresh(); command("HOME1"); tick(310); openContact(); command("PING ESTOP_CASE"); command("STATUS"); command("HELP"); command("DETACH"); flush(); CHECK(Serial.output.find("PONG SESSION=ESTOP_CASE\n") != std::string::npos && Serial.output.find("ESTOP_PIN=26 NC_OPEN=1 LATCH=1 RESET=VERIFYEMPTY_THEN_RESUME\n") != std::string::npos); CHECK(!M::axes[0].servo.attached() && I::estopLatched); allOff(); });
    run("prior FAULT remains FAULT when NC opens", [] { fresh(); M::state = M::FAULT; M::lastReason = "TEST_PRIOR_FAULT"; openContact(); CHECK(M::state == M::FAULT && I::estopLatched); command("STOP"); CHECK(M::state == M::FAULT); closeContact(); recover(); CHECK(M::state == M::IDLE); allOff(); });
    run("blocked UART does not delay NC stopping", [] { manualFresh(); request(1, "AUX 128 300"); Serial.txBlocked = true; for (unsigned i = 0; i < 30; ++i) command("STATUS"); openContact(); CHECK(I::estopLatched && !I::manual.active); allOff(); tick(6000); allOff(); Serial.txBlocked = false; });
    run("fresh RESUME never restores invalidated inspection result", [] { manualFresh(); homes(); top(); const auto passage = M::cycle.id; const auto requestId = M::cycle.request; openContact(); closeContact(); hostInputs[22] = HIGH; tick(110); recover(); command("TOP_RESULT ESTOP_CASE " + std::to_string(passage) + " " + std::to_string(requestId) + " CAMERA_MODULE PASS"); CHECK(M::state == M::STOPPED && !M::cycle.request && M::cycle.top == M::NOT_RUN); allOff(); });
    run("normal closed contact leaves measured timings and label policy", [] { fresh(); CHECK(!I::estopLatched && I::estopCommandAllowed("START", 1)); CHECK(M::timings[0] == 670 && M::timings[1] == 900 && M::timings[2] == 2500 && M::pwm == 128); CHECK(A::positions[0] == 5000 && A::positions[1] == 60000 && A::positions[2] == 157000 && A::auxAuto.runMs == 9500); CHECK(M::labelPolicy == M::INSPECT_SIDE); allOff(); });
    std::cout << "PASS " << count << " NC ESTOP host groups; no COM or physical device\n"; return 0;
  } catch (const std::exception &e) { std::cerr << "FAIL " << current << ": " << e.what() << " after " << count << " groups\n"; return 1; }
}
