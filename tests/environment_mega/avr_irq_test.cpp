// Execute the production __AVR__ arm/release path with a small model of the
// installed Arduino AVR WInterrupts.c: masked edges remain pending, attach
// enables delivery without clearing EIFR, and the AVR clears its flag on entry.
// No external device or COM port is accessed.
#include <Arduino.h>
#include <algorithm>
#include <functional>
#include <iostream>

#define INPUT_PULLUP 2
#define CHANGE 1
#define INTF3 3
#define _BV(bit) (1U << (bit))
static uint8_t irqFlags = 0, statusRegister = 0x85;
static uint16_t subUs = 0, buzzerHz = 0;
static bool advanceEveryMillisRead = false;
static bool irqEnabled = false, irqConfigured = true;
static void (*irqCallback)() = nullptr;
static std::vector<std::string> irqEvents;
static void deliverInterrupt();
struct StatusRegister {
  operator uint8_t() const { return statusRegister; }
  StatusRegister &operator=(uint8_t value) { statusRegister = value; irqEvents.push_back("restore:" + std::to_string(value)); deliverInterrupt(); return *this; }
} SREG;
struct PendingRegister {
  PendingRegister &operator=(uint8_t mask) { irqEvents.push_back("clear:" + std::to_string(mask)); irqFlags &= static_cast<uint8_t>(~mask); return *this; }
} EIFR;
void cli() { statusRegister &= 0x7f; irqEvents.push_back("cli"); }
unsigned long micros() { return static_cast<uint32_t>(hostNow) * 1000UL + subUs; }
unsigned long modeledMillis() { const auto value = ::millis(); if (advanceEveryMillisRead) ++hostNow; return value; }
int digitalPinToInterrupt(uint8_t pin) { return pin == 18 ? 5 : -1; }
void attachInterrupt(uint8_t index, void (*callback)(), int mode) {
  if (index != 5 || mode != CHANGE) throw std::runtime_error("wrong D18 IRQ mapping");
  irqEvents.push_back("attach"); irqCallback = callback; irqEnabled = irqConfigured = true; deliverInterrupt();
}
void detachInterrupt(uint8_t index) {
  if (index != 5) throw std::runtime_error("wrong IRQ detach");
  irqEnabled = false;
}
static void deliverInterrupt() {
  if ((statusRegister & 0x80) && irqEnabled && (irqFlags & _BV(INTF3)) && irqCallback) {
    irqFlags &= static_cast<uint8_t>(~_BV(INTF3));
    const auto saved = statusRegister; statusRegister &= 0x7f;
    irqEvents.push_back(std::string("isr:") + (hostInputs[18] == HIGH ? "HIGH" : "LOW"));
    irqCallback(); statusRegister = saved;
  }
}
static void physicalLevel(int value) {
  if (hostInputs[18] == value) return;
  hostInputs[18] = value;
  if (irqConfigured) irqFlags |= _BV(INTF3);
  deliverInterrupt();
}
void modeledPinMode(uint8_t pin, int value) {
  ::pinMode(pin, value);
  if (pin != 18) return;
  if (value == OUTPUT) physicalLevel(hostOutputs[18]);
  if (value == INPUT_PULLUP) { irqEvents.push_back("release"); physicalLevel(HIGH); }
}
void modeledDigitalWrite(uint8_t pin, int value) {
  ::digitalWrite(pin, value);
  if (pin == 18 && (hostModes[18] == OUTPUT || value == HIGH)) physicalLevel(value);
}
void tone(uint8_t pin, unsigned int value) { if (pin != 8) throw std::runtime_error("wrong buzzer"); buzzerHz = value; }
void noTone(uint8_t pin) { if (pin != 8) throw std::runtime_error("wrong buzzer"); buzzerHz = 0; }

#define __AVR__ 1
#define pinMode modeledPinMode
#define digitalWrite modeledDigitalWrite
#define millis modeledMillis
#define main prior_fixture_main
#include "../integration/main_aux_sorting/test.cpp"
#undef main
#undef pinMode
#undef digitalWrite
#undef millis
namespace E = MainAux::Environment;
static void fresh() {
  irqEnabled = false; irqCallback = nullptr; irqConfigured = true;
  irqFlags = 0; statusRegister = 0x85; subUs = 0; advanceEveryMillisRead = false; irqEvents.clear();
  reset(); irqEvents.clear();
}
static void startLow() {
  E::lastSampleAt = hostNow - MainAuxSettings::ENV_SAMPLE_MS;
  I::update(); CHECK(E::samplePhase == E::START_LOW && hostInputs[18] == LOW);
  CHECK(irqFlags & _BV(INTF3)); // Our masked host START edge is pending.
}
static void sendRealEdges(uint8_t humidity, uint8_t temperature, bool service = true) {
  uint8_t bytes[5] = {humidity, 0, temperature, 0, static_cast<uint8_t>(humidity + temperature)};
  uint32_t clock = micros();
  const auto edge = [&](bool high, uint32_t width) {
    clock += width; hostNow = clock / 1000; subUs = clock % 1000; physicalLevel(high ? HIGH : LOW);
  };
  edge(false, 30); edge(true, 80); edge(false, 80);
  for (unsigned bit = 0; bit < 40; ++bit) { edge(true, 50); edge(false, (bytes[bit / 8] & (128 >> (bit % 8))) ? 70 : 27); }
  CHECK(E::receivePhase == E::RX_DONE);
  edge(true, 50); // Sensor releases DATA after its last low tail, before next sample.
  if (service) I::update();
  subUs = 0;
}
int main() {
  unsigned passed = 0; const char *current = "";
  const auto run = [&](const char *name, const std::function<void()> &f) { current = name; f(); ++passed; std::cout << "PASS " << name << "\n"; };
  try {
    run("old attach-before-release sequence reproduces host-edge RX_BAD", [] {
      fresh(); startLow();
      E::receivePhase = E::RESPONSE_LOW; E::edgeAtUs = micros();
      // Exact pre-fix arm order, using the Arduino pending-flag behavior above.
      attachInterrupt(5, E::onDataEdge, CHANGE); modeledPinMode(18, INPUT_PULLUP);
      CHECK(E::receivePhase == E::RX_BAD);
      CHECK(std::find(irqEvents.begin(), irqEvents.end(), "isr:LOW") != irqEvents.end());
    });
    run("real AVR branch releases then clears only INT3 before SREG restore", [] {
      fresh(); startLow(); irqFlags |= 0x10; irqEvents.clear(); tick(20);
      CHECK(E::samplePhase == E::RECEIVING && E::receivePhase == E::RESPONSE_LOW);
      const std::vector<std::string> expected = {"cli", "attach", "release", "clear:8", "restore:133"};
      CHECK(irqEvents == expected && statusRegister == 0x85 && irqFlags == 0x10);
      CHECK(irqEnabled && hostInputs[18] == HIGH); allOff();
    });
    run("full DHT frames arrive through actual AVR callback for repeated samples", [] {
      fresh(); startLow(); tick(20); sendRealEdges(50, 24);
      CHECK(E::valid && E::temperature == 240 && E::humidity == 500);
      CHECK(!irqEnabled && !I::estopLatched);
      startLow(); tick(20); sendRealEdges(55, 25);
      CHECK(E::valid && E::temperature == 250 && E::humidity == 550); allOff();
    });
    run("original disabled SREG is preserved rather than blindly enabling IRQ", [] {
      fresh(); startLow(); statusRegister = 0x05; tick(20);
      CHECK(statusRegister == 0x05 && E::receivePhase == E::RESPONSE_LOW);
      CHECK(std::find(irqEvents.begin(), irqEvents.end(), "restore:5") != irqEvents.end());
      statusRegister = 0x85; allOff();
    });
    run("old later-millis freshness timestamp reproduces unsigned false stale", [] {
      fresh(); advanceEveryMillisRead = true;
      const uint32_t loopSnapshot = modeledMillis();
      const uint32_t oldGoodTimestamp = modeledMillis();
      CHECK(oldGoodTimestamp == loopSnapshot + 1);
      CHECK(static_cast<uint32_t>(loopSnapshot - oldGoodTimestamp) >= MainAuxSettings::ENV_STALE_MS);
      advanceEveryMillisRead = false;
    });
    run("actual AVR update keeps new sample valid across millis tick boundary", [] {
      fresh(); startLow(); tick(20); sendRealEdges(50, 24, false);
      CHECK(E::receivePhase == E::RX_DONE && !E::valid);
      const uint32_t loopSnapshot = hostNow;
      advanceEveryMillisRead = true; E::update(); advanceEveryMillisRead = false;
      CHECK(E::valid && E::temperature == 240 && E::humidity == 500);
      CHECK(E::lastGoodAt == loopSnapshot && hostNow > loopSnapshot);
      hostNow = loopSnapshot + 6999; E::update(); CHECK(E::valid);
      hostNow = loopSnapshot + 7000; E::update(); CHECK(!E::valid);
      allOff();
    });
    run("physical ESTOP still stops during nonblocking START before IRQ arm", [] {
      fresh(); homes(); command("START"); state(M::SEEK_TOP); startLow();
      hostInputs[26] = HIGH; const auto before = hostNow; I::update();
      CHECK(hostNow == before && I::estopLatched && M::state == M::STOPPED); allOff();
      tick(20); CHECK(E::receivePhase == E::RESPONSE_LOW); sendRealEdges(50, 24);
      CHECK(E::valid && I::estopLatched && M::state == M::STOPPED); allOff();
    });
    std::cout << "PASS " << passed << " AVR-specific IRQ pending/release groups; modeled hardware only\n"; return 0;
  } catch (const std::exception &e) { std::cerr << "FAIL " << current << ": " << e.what() << " after " << passed << " groups\n"; return 1; }
}
