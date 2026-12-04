// Regression check after integration S1 beam-guard fix. No physical devices.
#define main originalIntegrationTestMain
#include "test.cpp"
#undef main

void cameraEjectWithTopOccupied() {
  reset(); homes(); command("START"); state(M::SEEK_TOP);
  hostInputs[22]=LOW; I::update(); tick(970);
  CHECK(M::state==M::WAIT_TOP_RESULT);
  command("TEST CAM_PASS"); tick(200);
  CHECK(M::state==M::EJECT_OUT && M::axes[0].moving);
}
void checkFrozen(const char *reason) {
  const int32_t angle=M::axes[0].output;
  CHECK(M::state==M::FAULT && !strcmp(M::lastReason,reason));
  CHECK(angle>0 && angle<180000 && !M::axes[0].moving && M::axes[0].target==angle);
  tick(2000);
  CHECK(M::axes[0].output==angle && !M::homeReady(0));
  std::cout << "REPRODUCED " << reason << ": state=" << M::stateName()
    << " S1_OUTPUT_CMD=" << angle/1000.0 << " TARGET_CMD=" << M::axes[0].target/1000.0
    << " HOME_READY=" << M::homeReady(0) << "\n";
}
int main() {
  try {
    cameraEjectWithTopOccupied();
    state(M::WAIT_CLEAR);
    CHECK(M::homeReady(0) && M::sensors[0].stableLow);
    std::cout << "CONTROL: continuous TOP LOW alone does not create TOP reentry; S1 returned HOME\n";
    cameraEjectWithTopOccupied();
    hostInputs[22]=HIGH; I::update(); tick(5);
    hostInputs[22]=LOW; I::update(); tick(5);
    state(M::WAIT_CLEAR);
    CHECK(M::homeReady(0));
    std::cout << "FIXED: S1 TOP reentry ignored during camera eject; S1 returned HOME\n";
    cameraEjectWithTopOccupied();
    hostInputs[24]=LOW; I::update(); tick(5);
    checkFrozen("UNEXPECTED_SIDE_BEFORE_SIDE_MOVE");
    std::cout << "PASS 3 sensor-servo guard regression/control groups; no physical access\n";
    return 0;
  } catch(const std::exception &e) {
    std::cerr << "FAIL sensor-servo guard regression: " << e.what() << "\n";
    return 1;
  }
}
