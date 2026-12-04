// New regression checks for S1 beam crossing while ejecting; software-only stubs.
#define main inheritedIntegrationTestMain
#include "test.cpp"
#undef main

void startCameraEject() {
  reset(); homes(); top();
  command("TEST CAM_PASS");
  CHECK(M::state==M::EJECT_OUT && M::ejectAxis==0 && M::axes[0].moving);
}

void assertFault(const char *reason) {
  CHECK(M::state==M::FAULT && !strcmp(M::lastReason,reason));
  allOff();
}

int main() {
  try {
    // 1: TOP optical reentry from the S1 arm no longer freezes the servo.
    startCameraEject();
    tick(180); // S1 traveling towards part
    const int32_t pos=M::axes[0].output;
    hostInputs[22]=LOW; tick(26); // reflected edge from S1 arm, plus one 20ms servo command tick
    CHECK(M::state==M::EJECT_OUT && M::axes[0].moving && M::axes[0].output<pos);
    CHECK(Serial.output.find("S1_BEAM_GUARD_IGNORED SENSOR=TOP")!=std::string::npos);
    hostInputs[22]=HIGH; tick(6);
    state(M::WAIT_CLEAR);
    CHECK(M::homeReady(0) && M::cycle.route==M::CAMERA_OK);
    allOff();

    // 2: TOP interruption outside the S1 window must still fault.
    reset(); homes(); top();
    hostInputs[22]=LOW; tick(6);
    assertFault("UNEXPECTED_TOP_REENTRY");

    // 3: SIDE sensor is NOT masked by default during S1 ejection.
    startCameraEject(); tick(180);
    hostInputs[24]=LOW; tick(6);
    assertFault("UNEXPECTED_SIDE_BEFORE_SIDE_MOVE");

    // 4: Explicit STOP still freezes S1 mid-ejection.
    startCameraEject(); tick(180);
    command("STOP");
    CHECK(M::state==M::STOPPED && !M::axes[0].moving);
    const int32_t position=M::axes[0].output;
    tick(1500); CHECK(M::axes[0].output==position); allOff();

    // 5: even after S1 completes, a covered TOP blocks CLEAR.
    startCameraEject(); tick(180);
    hostInputs[22]=LOW; tick(6);
    state(M::WAIT_CLEAR);
    command("CLEAR");
    CHECK(M::state==M::WAIT_CLEAR && M::cycle.id!=0);
    hostInputs[22]=HIGH; tick(110);
    command("CLEAR"); CHECK(M::state==M::IDLE);

    // 6: A second TOP edge in normal S2 processing is still rejected.
    reset(); homes(); top();
    command("TEST MCP_PASS"); state(M::SEEK_SIDE);
    hostInputs[22]=LOW; tick(6);
    assertFault("UNEXPECTED_TOP_REENTRY");

    std::cout<<"PASS 6 S1 beam guard regression groups (software mocks only)\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr<<"FAIL S1 beam guard regression: "<<e.what()<<"\n";
    return 1;
  }
}
