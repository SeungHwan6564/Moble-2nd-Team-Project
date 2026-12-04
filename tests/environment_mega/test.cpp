// Actual integration firmware plus the existing host-only Arduino/Servo fixture.
#define main historical_integration_fixture_main
#include "../integration/main_aux_sorting/test.cpp"
#undef main
namespace E = MainAux::Environment;

void flush() { for (unsigned i = 0; i < 200; ++i) I::update(); }
void fresh() { reset(); flush(); Serial.output.clear(); }
void beginResponse() {
  E::lastSampleAt = hostNow - MainAuxSettings::ENV_SAMPLE_MS;
  I::update(); CHECK(E::samplePhase == E::START_LOW);
  tick(19); CHECK(E::samplePhase == E::START_LOW);
  tick(); CHECK(E::samplePhase == E::RECEIVING && E::hostInterruptAttached);
}
void sendFrame(uint8_t h, uint8_t t, uint8_t hf = 0, uint8_t tf = 0, bool checksum = true) {
  beginResponse();
  uint8_t data[5] = {h, hf, t, tf, static_cast<uint8_t>(h + hf + t + tf + (checksum ? 0 : 1))};
  uint32_t clock = E::nowUs();
  E::captureEdge(false, clock += 30); E::captureEdge(true, clock += 80); E::captureEdge(false, clock += 80);
  for (unsigned bit = 0; bit < 40; ++bit) {
    E::captureEdge(true, clock += 50);
    E::captureEdge(false, clock += (data[bit / 8] & (128 >> (bit % 8))) ? 70 : 27);
  }
  // Test time remains monotonic, including micros wrap near UINT32_MAX.
  hostNow += static_cast<uint32_t>(clock - E::nowUs()) / 1000UL;
  E::hostSubMillisecondUs = clock % 1000UL;
  CHECK(E::receivePhase == E::RX_DONE); I::update();
  E::hostSubMillisecondUs = 0;
  CHECK(E::samplePhase == E::SAMPLE_IDLE && !E::hostInterruptAttached);
}
void expectSet(const std::string& value, const char* reply) {
  Serial.output.clear(); command("ENV_SET," + value); flush();
  CHECK(Serial.output.find(reply) != std::string::npos);
}
// Freeze host time while exercising the real serial dispatcher. Alarm changes
// may affect D8, but must preserve every active actuator and process context.
std::vector<long long> processSnapshot() {
  return {M::state, M::liveMode, M::motorOutput, M::motorAt, M::stateAt,
    M::cycle.id, M::cycle.request, M::cycle.product, M::cycle.top,
    M::cycle.left, M::cycle.right, M::cycle.route, M::cycle.defects,
    M::axes[0].known, M::axes[0].moving, M::axes[0].output, M::axes[0].target,
    M::axes[1].known, M::axes[1].moving, M::axes[1].output, M::axes[1].target,
    A::belt.output, A::belt.pending, A::belt.startedAt,
    A::guide.known, A::guide.moving, A::guide.output, A::guide.target,
    A::auxApi.phase, A::auxApi.route, A::auxAuto.phase,
    I::handoff.phase, I::handoff.passage, I::handoff.route, I::handoff.duration,
    I::manual.active, I::manual.outputStarted, I::manual.kind, I::manual.token,
    I::manual.acceptedAt, I::manual.outputAt, I::manual.duration, I::manual.value,
    I::estopLatched, I::estopEmptyVerified, A::stopLatched,
    hostOutputs[2], hostOutputs[3], hostOutputs[5], hostOutputs[6],
    M::axes[0].servo.attached(), M::axes[1].servo.attached(), A::guide.servo.attached()};
}
void expectSetPreservesProcess() {
  I::update();
  const auto before = processSnapshot();
  const std::string session = M::session, reason = M::lastReason;
  const auto servoEvents = hostServoEvents.size();
  expectSet("30.0,65.0,35.0,80.0", "ENV_ACK,SET,30.0,65.0,35.0,80.0\n");
  CHECK(E::warningTemperature == 300 && E::warningHumidity == 650 &&
        E::criticalTemperature == 350 && E::criticalHumidity == 800);
  CHECK(processSnapshot() == before && session == M::session && reason == M::lastReason);
  CHECK(hostServoEvents.size() == servoEvents);
}
int main() {
  unsigned count = 0; const char *current = "";
  const auto run = [&](const char *name, const std::function<void()> &f) {
    current = name; f(); ++count; std::cout << "PASS " << name << "\n";
  };
  try {
    run("boot reservation and no motor servo motion", [] {
      reset(); flush(); allOff(); CHECK(hostServoEvents.empty());
      CHECK(MainAuxSettings::ENV_DHT_PIN == 18 && MainAuxSettings::ENV_BUZZER_PIN == 8);
      CHECK(Serial.output.find("ENV_READY,DHT11,MEGA_INTEGRATED,115200\n") != std::string::npos);
      CHECK(M::timings[0] == 670 && M::timings[1] == 900 && M::timings[2] == 2500 && M::droppedLogs == 0);
      CHECK(A::auxAuto.runMs == 9500 && A::positions[2] == 157000L);
    });
    run("normal DHT11 integer and fractional frame", [] { fresh(); sendFrame(50, 24, 5, 3); CHECK(E::valid && E::humidity == 505 && E::temperature == 243 && E::state == E::NORMAL); allOff(); });
    run("DHT11 negative byte follows submitted DHT interpretation", [] { fresh(); sendFrame(50, 1, 0, 0x82); CHECK(E::valid && E::temperature == -18); command("ENVSTATUS"); flush(); CHECK(Serial.output.find(",-1.8,50.0,NORMAL,0,1\n") != std::string::npos); });
    run("invalid checksum never fabricates value", [] { fresh(); sendFrame(50, 24, 0, 0, false); CHECK(!E::valid && E::state == E::SENSOR_ERROR); allOff(); });
    run("invalid humidity and decimal bytes rejected", [] { fresh(); sendFrame(101, 24); CHECK(!E::valid); sendFrame(50, 24, 10); CHECK(!E::valid); sendFrame(50, 24, 0, 0x10); CHECK(!E::valid); });
    run("missing sensor timeout remains independent of MCU", [] { fresh(); beginResponse(); tick(8); CHECK(E::samplePhase == E::SAMPLE_IDLE && !E::valid && M::state == M::IDLE && !A::stopLatched); allOff(); });
    run("bad response pulse safely aborts measurement", [] { fresh(); beginResponse(); const auto us = E::nowUs(); E::captureEdge(false, us + 20); E::captureEdge(true, us + 30); CHECK(E::receivePhase == E::RX_BAD); I::update(); CHECK(E::samplePhase == E::SAMPLE_IDLE && !E::valid); });
    run("incomplete bit stream is bounded", [] { fresh(); beginResponse(); const auto us = E::nowUs(); E::captureEdge(false, us + 20); E::captureEdge(true, us + 100); E::captureEdge(false, us + 180); E::captureEdge(true, us + 230); tick(8); CHECK(!E::valid && E::receivePhase == E::RX_OFF); });
    run("last good reading kept briefly then seven second stale", [] { fresh(); sendFrame(50, 24); const auto good = E::lastGoodAt; sendFrame(50, 24, 0, 0, false); CHECK(E::valid); hostNow = good + 6999; I::update(); CHECK(E::valid); hostNow = good + 7000; I::update(); CHECK(!E::valid && E::state == E::SENSOR_ERROR); });
    run("explicit ENVSTATUS never reports expired sample as valid", [] { fresh(); sendFrame(50, 24); Serial.output.clear(); hostNow = E::lastGoodAt + 7000; command("ENVSTATUS"); flush(); CHECK(!E::valid && Serial.output.find(",nan,nan,SENSOR_ERROR,0,0\n") != std::string::npos); });
    run("good sample recovers sensor error without equipment commands", [] { fresh(); sendFrame(50, 24); hostNow = E::lastGoodAt + 7000; I::update(); CHECK(!E::valid); sendFrame(48, 25); CHECK(E::valid && E::state == E::NORMAL && M::state == M::IDLE); });
    run("warning enter and hysteresis exit", [] { fresh(); sendFrame(65, 27); CHECK(E::state == E::WARNING); sendFrame(63, 27); CHECK(E::state == E::WARNING); sendFrame(62, 27); CHECK(E::state == E::NORMAL); sendFrame(50, 28); CHECK(E::state == E::WARNING); sendFrame(50, 27, 0, 1); CHECK(E::state == E::WARNING); sendFrame(50, 27); CHECK(E::state == E::NORMAL); });
    run("critical enter keep then warning and normal", [] { fresh(); sendFrame(50, 35); CHECK(E::state == E::CRITICAL); sendFrame(50, 33, 0, 1); CHECK(E::state == E::CRITICAL); sendFrame(76, 33); CHECK(E::state == E::WARNING); sendFrame(62, 27); CHECK(E::state == E::NORMAL); sendFrame(80, 20); CHECK(E::state == E::CRITICAL); allOff(); CHECK(M::state == M::IDLE && M::cycle.product == M::UNKNOWN_PRODUCT); });
    run("ENV line exact nine fields invalid", [] { fresh(); command("ENVSTATUS"); flush(); const auto first = Serial.output.find("ENV,1,"); CHECK(first != std::string::npos); const auto line = Serial.output.substr(first, Serial.output.find('\n', first) - first); CHECK(std::count(line.begin(), line.end(), ',') == 8); CHECK(line.find(",nan,nan,SENSOR_ERROR,0,0") != std::string::npos); });
    run("ENV line exact decimal valid and monotonic sequence", [] { fresh(); sendFrame(50, 24); command("ENVSTATUS"); flush(); CHECK(Serial.output.find(",24.0,50.0,NORMAL,0,1\n") != std::string::npos); const auto seq = E::sequence; command("ENVSTATUS"); CHECK(E::sequence == seq + 1); });
    run("sample and report two second intervals no tight loop retry", [] { fresh(); const auto at = E::lastSampleAt; hostNow = at + 1999; I::update(); CHECK(E::samplePhase == E::SAMPLE_IDLE && E::sequence == 0); ++hostNow; I::update(); CHECK(E::samplePhase == E::START_LOW && E::sequence == 1); tick(20); tick(8); CHECK(E::samplePhase == E::SAMPLE_IDLE); tick(1000); CHECK(E::samplePhase == E::SAMPLE_IDLE); });
    run("settings accepted idle bench with matching decimal ACK", [] { fresh(); expectSetPreservesProcess(); allOff(); });
    run("threshold exact zero and maximum accepted", [] { fresh(); expectSet("0,0,60,100", "ENV_ACK,SET,0.0,0.0,60.0,100.0\n"); });
    run("threshold trailing decimal zeros accepted without rounding", [] { fresh(); expectSet("28.000,65.00,35.0,80.000", "ENV_ACK,SET,28.0,65.0,35.0,80.0\n"); });
    run("threshold malformed finite range and exact count rejected", [] { for (const auto *bad : {"", "1,2,3", "1,2,3,4,5", "28.1X,65,35,80", "nan,65,35,80", "inf,65,35,80", "-1,65,35,80", "35,65,35,80", "28,80,35,80", "28,65,60.1,80", "28,65,35,100.1", "28000,65,35,80", "28.11,65,35,80", "28.,65,35,80", "28,65,35,80 "}) { fresh(); expectSet(bad, "ENV_ERR,BAD_THRESHOLDS\n"); CHECK(E::warningTemperature == 280); allOff(); } });
    run("settings preserve automatic motion in BENCH and LIVE", [] {
      for (bool live : {false, true}) {
        fresh(); homes();
        if (live) { command("SESSION ENV_CASE"); command("PING ENV_CASE"); command("MODE LIVE"); }
        command("START"); state(M::SEEK_TOP); CHECK(M::motorOutput == 128 && M::liveMode == live);
        expectSetPreservesProcess(); CHECK(M::motorOutput == 128 && M::state == M::SEEK_TOP);
      }
    });
    run("settings preserve occupied TOP and SIDE inspection requests", [] {
      for (bool atSide : {false, true}) {
        fresh(); homes(); top(); if (atSide) side();
        CHECK(M::cycle.id && M::cycle.request && M::state == (atSide ? M::WAIT_SIDE_RESULT : M::WAIT_TOP_RESULT));
        expectSetPreservesProcess(); allOff();
      }
    });
    run("settings preserve both automatic belts and accepted handoff", [] {
      fresh(); I::transferMs[0] = MainAuxSettings::TRANSFER_TOP_MS;
      I::mapping[2] = MainAuxSettings::LENS_DESTINATION;
      homes(); top(); command("TEST CAM_LENS_MISSING");
      waitFor([] { return M::motorOutput && A::belt.output; });
      CHECK(M::state == M::TRANSFER_AUX && I::handoff.phase == I::TRANSFERRING);
      expectSetPreservesProcess(); CHECK(M::cycle.defects == 4 && M::cycle.route == M::LENS_ROUTE);
    });
    run("settings preserve manual motors reserved reversal and servo slew", [] {
      for (int device = 0; device < 5; ++device) {
        fresh(); command("SESSION ENV_CASE"); command("PING ENV_CASE");
        if (device == 0) command("MANUAL ENV_CASE 1 MAIN 96 300");
        if (device == 1) command("MANUAL ENV_CASE 1 AUX -128 300");
        if (device == 2) {
          command("MANUAL ENV_CASE 1 AUX 128 10"); tick(10);
          command("MANUAL ENV_CASE 2 AUX -128 300"); CHECK(A::belt.pending == -128);
        }
        if (device >= 3) {
          command(device == 3 ? "MANUAL ENV_CASE 1 SERVO 1 180" : "MANUAL ENV_CASE 1 SERVO 3 5"); tick();
          command(device == 3 ? "MANUAL ENV_CASE 2 SERVO 1 0" : "MANUAL ENV_CASE 2 SERVO 3 157"); tick(100);
          CHECK(device == 3 ? M::axes[0].moving : A::guide.moving);
        }
        CHECK(I::manual.active); expectSetPreservesProcess(); CHECK(I::manual.active);
      }
    });
    run("settings preserve stopped and faulted occupied passage without restart", [] {
      for (bool fault : {false, true}) {
        fresh(); homes(); top(); side();
        if (fault) { tick(M::resultTimeoutMs); CHECK(M::state == M::FAULT); }
        else { command("STOP"); CHECK(M::state == M::STOPPED); }
        const auto passage = M::cycle.id; CHECK(passage && A::stopLatched);
        expectSetPreservesProcess(); tick(10000); allOff();
        CHECK(M::cycle.id == passage && A::stopLatched && M::state == (fault ? M::FAULT : M::STOPPED));
      }
    });
    run("settings sequentially reclassify latest reading and buzzer", [] {
      fresh(); sendFrame(50, 24);
      hostNow = (hostNow / 2000 + 1) * 2000 + 50; E::lastGoodAt = hostNow;
      expectSet("23,65,30,80", "ENV_ACK,SET,23.0,65.0,30.0,80.0\n");
      CHECK(E::state == E::WARNING && E::hostToneHz == 2000 && Serial.output.find(",WARNING,0,1\n") != std::string::npos);
      expectSet("21,65,23,80", "ENV_ACK,SET,21.0,65.0,23.0,80.0\n");
      CHECK(E::state == E::CRITICAL && E::hostToneHz == 2500 && Serial.output.find(",CRITICAL,0,1\n") != std::string::npos);
      expectSet("30,65,40,80", "ENV_ACK,SET,30.0,65.0,40.0,80.0\n");
      CHECK(E::state == E::NORMAL && E::hostToneHz == 0 && Serial.output.find(",NORMAL,0,1\n") != std::string::npos);
      allOff();
    });
    run("settings retain hysteresis and MUTE rather than forcing NORMAL", [] {
      fresh(); sendFrame(50, 28); CHECK(E::state == E::WARNING);
      expectSet("28.5,65,35,80", "ENV_ACK,SET,28.5,65.0,35.0,80.0\n"); CHECK(E::state == E::WARNING);
      command("MUTE");
      expectSet("20,65,25,80", "ENV_ACK,SET,20.0,65.0,25.0,80.0\n");
      CHECK(E::state == E::CRITICAL && E::muted && E::hostToneHz == 0);
      allOff();
    });
    run("settings preserve missing or expired sensor as SENSOR_ERROR", [] {
      for (bool expired : {false, true}) {
        fresh(); if (expired) { sendFrame(50, 24); hostNow = E::lastGoodAt + 7000; }
        expectSet("20,40,25,60", "ENV_ACK,SET,20.0,40.0,25.0,60.0\n");
        CHECK(!E::valid && E::state == E::SENSOR_ERROR);
        CHECK(Serial.output.find(",nan,nan,SENSOR_ERROR,0,0\n") != std::string::npos); allOff();
      }
    });
    run("MUTE UNMUTE affects buzzer only and reports ack", [] { fresh(); E::state = E::CRITICAL; hostNow = 2050; I::update(); CHECK(E::hostToneHz == 2500); command("MUTE"); flush(); CHECK(E::muted && E::hostToneHz == 0 && M::state == M::IDLE); CHECK(Serial.output.find("ENV_ACK,MUTE\n") != std::string::npos); command("UNMUTE"); flush(); CHECK(!E::muted && E::hostToneHz == 2500); CHECK(Serial.output.find("ENV_ACK,UNMUTE\n") != std::string::npos); allOff(); });
    run("STOP accepted during twenty ms DHT start LOW without waiting", [] { fresh(); homes(); command("START"); state(M::SEEK_TOP); E::lastSampleAt = hostNow - MainAuxSettings::ENV_SAMPLE_MS; I::update(); CHECK(E::samplePhase == E::START_LOW); const auto at = hostNow; command("STOP"); CHECK(M::state == M::STOPPED && E::samplePhase == E::START_LOW && hostNow == at); allOff(); });
    run("STOP accepted while DHT response capture active", [] { fresh(); homes(); command("START"); state(M::SEEK_TOP); beginResponse(); const auto at = hostNow; command("STOP"); CHECK(M::state == M::STOPPED && hostNow == at); allOff(); CHECK(E::samplePhase == E::RECEIVING); });
    run("bang preempts environment partial line without applying it", [] { fresh(); homes(); command("START"); state(M::SEEK_TOP); Serial.input += "ENV_SET,30!START\n"; while (Serial.available()) I::update(); CHECK(M::state == M::STOPPED && E::warningTemperature == 280); CHECK(Serial.output.find("ENV_ACK,SET,") == std::string::npos); allOff(); });
    run("STOP remains effective immediately before and after accepted settings", [] {
      for (bool stopFirst : {false, true}) {
        fresh(); homes(); command("START"); state(M::SEEK_TOP);
        const std::string setting = "ENV_SET,30.0,65.0,35.0,80.0\n";
        Serial.input += stopFirst ? "STOP\n" + setting : setting + "STOP\n";
        while (Serial.available()) I::update(); flush();
        CHECK(E::warningTemperature == 300 && Serial.output.find("ENV_ACK,SET,30.0,65.0,35.0,80.0\n") != std::string::npos);
        CHECK(M::state == M::STOPPED && A::stopLatched); tick(10000); allOff();
      }
    });
    run("PING and MCU STATUS preserved while capture active", [] { fresh(); command("SESSION ENV_CASE"); beginResponse(); command("PING ENV_CASE"); command("STATUS"); command("ENVSTATUS"); flush(); CHECK(M::heartbeatSeen && !strcmp(M::session, "ENV_CASE")); CHECK(Serial.output.find("PONG SESSION=ENV_CASE\n") != std::string::npos); CHECK(Serial.output.find("STATUS STATE=IDLE MODE=BENCH SESSION=ENV_CASE") != std::string::npos); CHECK(Serial.output.find("MANUAL_STATUS V=1 SESSION=ENV_CASE") != std::string::npos); CHECK(Serial.output.find("ENV,1,") != std::string::npos); });
    run("UART blockage never delays sensor timeout or STOP", [] { fresh(); homes(); command("START"); state(M::SEEK_TOP); Serial.txBlocked = true; for (unsigned i = 0; i < 30; ++i) command("STATUS"); tick(5000); CHECK(M::state == M::FAULT && !strcmp(M::lastReason, "SENSOR_TIMEOUT")); allOff(); CHECK(M::droppedLogs > 0); command("!"); CHECK(M::state == M::FAULT); allOff(); Serial.txBlocked = false; });
    run("environment and both core logs preserve complete lines", [] { fresh(); M::queueLog_P(PSTR("MAIN_SENTINEL")); A::queueLog_P(PSTR("AUX_SENTINEL")); command("ENVSTATUS"); flush(); CHECK(Serial.output.find("MAIN_SENTINEL\n") != std::string::npos); CHECK(Serial.output.find("AUX_SENTINEL\n") != std::string::npos); CHECK(Serial.output.find(",nan,nan,SENSOR_ERROR,0,0\n") != std::string::npos); });
    run("millis and micros rollover bounded without false stale", [] { reset(0xfffffff0UL); flush(); sendFrame(50, 24); CHECK(E::valid); const auto good = E::lastGoodAt; hostNow = good + 6999; I::update(); CHECK(E::valid); hostNow = good + 7000; I::update(); CHECK(!E::valid); });
    run("pulse clock rollover across forty bits", [] { fresh(); hostNow = 4294947UL; E::hostSubMillisecondUs = 0; sendFrame(50, 24); CHECK(E::valid && E::temperature == 240); });
    run("failed environment measurement never converts quality or recovery", [] { fresh(); M::state = M::STOPPED; M::cycle.id = 12; M::cycle.top = M::DEFECT; M::cycle.defects = 1; beginResponse(); tick(10); command("MUTE"); CHECK(M::state == M::STOPPED && M::cycle.id == 12 && M::cycle.top == M::DEFECT && M::cycle.defects == 1); allOff(); });
    std::cout << "PASS " << count << " environment MCU groups; host simulation only, no COM or physical device\n";
    return 0;
  } catch (const std::exception &e) { std::cerr << "FAIL " << current << ": " << e.what() << " after " << count << " groups\n"; return 1; }
}
