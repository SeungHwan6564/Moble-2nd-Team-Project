#pragma once
#include <string>
#include <vector>
#define MIN_PULSE_WIDTH 544
#define MAX_PULSE_WIDTH 2400
extern std::vector<std::string> hostServoEvents;
// Command-cache simulation only: this is NOT a servo dynamics model.
class Servo {
 public:
  bool active=false;
  int pin=-1, pulse=1500;
  int attach(int p,int,int) {
    pin=p; active=true;
    hostServoEvents.push_back("attach:"+std::to_string(p)+":"+std::to_string(pulse));
    return 0;
  }
  bool attached() const {return active;}
  void detach() {active=false;hostServoEvents.push_back("detach");}
  void writeMicroseconds(int p) {pulse=p;hostServoEvents.push_back("pulse:"+std::to_string(p));}
};
