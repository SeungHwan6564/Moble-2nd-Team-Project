// Focused host-side checks for the 2026-10-22 handoff settings.
// Reuses the original host Arduino stubs and fixtures; no hardware is connected.
#define main prior_integration_test_main
#include "../integration/main_aux_sorting/test.cpp"
#undef main

void finalDefaults() {
  I::transferMs[0] = MainAuxSettings::TRANSFER_TOP_MS;
  I::transferMs[1] = MainAuxSettings::TRANSFER_SIDE_MS;
  I::mapping[0] = MainAuxSettings::LABEL_DESTINATION;
  I::mapping[1] = MainAuxSettings::PIN_DESTINATION;
  I::mapping[2] = MainAuxSettings::LENS_DESTINATION;
  M::labelPolicy = M::INSPECT_SIDE;
}

int main() {
  try {
    reset(); finalDefaults();
    CHECK(MainAuxSettings::TRANSFER_TOP_MS == 8000);
    CHECK(MainAuxSettings::TRANSFER_SIDE_MS == 4500);
    CHECK(MainAuxSettings::TOP_AUX_START_DELAY_MS == 6000);
    CHECK(MainAuxSettings::SIDE_AUX_START_DELAY_MS == 1000);
    CHECK(A::auxAuto.runMs == 9500);
    CHECK(A::positions[A::CENTER_SLOT] == 5000L &&
          A::positions[A::LEFT_SLOT] == 60000L &&
          A::positions[A::RIGHT_SLOT] == 157000L);
    CHECK(I::mapping[0] == 0 && I::mapping[1] == 2 && I::mapping[2] == 1);
    CHECK(!MainAuxSettings::DEFAULT_LABEL_DIRECT && M::labelPolicy == M::INSPECT_SIDE);
    std::cout << "PASS handoff settings and loaded auxiliary 9500ms\n";

    homes(); top(); command("TEST CAM_LENS_MISSING");
    waitFor([]{ return M::state == M::TRANSFER_AUX && M::motorOutput == 128; });
    CHECK(A::guide.target == 157000L);
    CHECK(I::handoff.auxStartDelay == 6000);
    const uint32_t topMainStart = M::motorAt;
    tick(5999);
    CHECK(M::state == M::TRANSFER_AUX && M::motorOutput == 128);
    CHECK(A::belt.output == 0);
    tick();
    waitFor([]{ return A::belt.output != 0; }, 20);
    CHECK(M::elapsedMs(A::belt.startedAt,topMainStart) >= 6000);
    waitFor([]{ return M::state == M::WAIT_CLEAR; }, 2100);
    CHECK(M::elapsedMs(M::motorOffAt,topMainStart) == 8000);
    CHECK(!A::auxIsDone());
    waitFor([]{ return I::handoff.phase == I::WAIT_EMPTY; }, 7700);
    CHECK(A::auxIsDone()); allOff();
    std::cout << "PASS TOP 8000ms transfer / AUX delayed 6000ms / AUX 9500ms total\n";

    reset(); finalDefaults(); homes(); top(); command("TEST MCP_PASS"); side();
    command("TEST LEFT_PIN_MISSING");
    waitFor([]{ return M::state == M::TRANSFER_AUX && M::motorOutput == 128; });
    CHECK(I::handoff.auxStartDelay == 1000);
    const uint32_t sideMainStart = M::motorAt;
    tick(999); CHECK(A::belt.output == 0);
    tick(); waitFor([]{ return A::belt.output != 0; }, 20);
    CHECK(M::elapsedMs(A::belt.startedAt,sideMainStart) >= 1000);
    waitFor([]{return M::state == M::WAIT_CLEAR;}, 4000);
    CHECK(M::elapsedMs(M::motorOffAt,sideMainStart) == 4500);
    waitFor([]{return I::handoff.phase == I::WAIT_EMPTY;}, 7000);
    allOff();
    std::cout << "PASS SIDE 4500ms transfer / AUX delayed 1000ms\n";

    reset(); finalDefaults(); homes(); top(); command("TEST TOP_HOLD");
    waitFor([]{ return A::belt.output != 0; }, 25000);
    command("STOP");
    CHECK(M::state == M::STOPPED);
    allOff();
    std::cout << "PASS software STOP cancels both motors during AUX operation\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "FAIL final handoff smoke test: " << e.what() << " state=" << M::stateName() << " aux=" << I::phaseName() << " reason=" << M::lastReason << "\n";
    return 1;
  }
}
