#pragma once
#include <cstdint>
#include <string>
#include <stdexcept>
#include <vector>
#include <utility>
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#ifdef _MSC_VER
#define strtok_r strtok_s
#endif
extern uint32_t hostNow;
extern int hostInputs[70], hostOutputs[70], hostModes[70];
extern std::vector<std::pair<int,int>> hostWrites;
inline unsigned long millis() { return hostNow; }
inline int digitalRead(uint8_t pin) { return hostInputs[pin]; }
inline void digitalWrite(uint8_t pin, int value) {
  hostOutputs[pin]=value; hostWrites.push_back({pin,value});
}
inline void analogWrite(uint8_t pin, int value) {
  hostOutputs[pin]=value; hostWrites.push_back({pin,value});
}
inline void pinMode(uint8_t pin, int value) { hostModes[pin]=value; }
struct FakeSerial {
  std::string input, output;
  size_t cursor=0;
  bool txBlocked=false;
  unsigned long baud=0;
  void begin(unsigned long value) { baud=value; }
  int available() const { return static_cast<int>(input.size()-cursor); }
  int read() { return available() ? static_cast<unsigned char>(input[cursor++]) : -1; }
  int availableForWrite() const { return txBlocked ? 0 : 64; }
  size_t write(uint8_t value) {
    if(txBlocked) throw std::runtime_error("Blocking UART write attempted");
    output.push_back(static_cast<char>(value)); return 1;
  }
};
extern FakeSerial Serial;
