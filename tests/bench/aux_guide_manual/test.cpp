#include <Arduino.h>
#include <Servo.h>
#include <algorithm>
#include <iostream>
#include <functional>
#include <cstring>
uint32_t hostNow=0;
int hostInputs[70],hostOutputs[70],hostModes[70];
std::vector<std::pair<int,int>> hostWrites;
std::vector<std::string> hostServoEvents;
FakeSerial Serial;
#define __AVR_ATmega2560__ 1
#include "../../../sorting/bench/aux_guide_manual_test/aux_guide_manual_test.ino"

static int groups=0;
#define CHECK(expr) do {if(!(expr)) throw std::runtime_error(#expr);} while(0)
void drain() {
  if(Serial.txBlocked)return;
  for(int i=0;i<10000 && logTail!=logHead;++i)loop();
  CHECK(logTail==logHead);
}
void feed(const std::string &s) {
  Serial.input+=s;
  while(Serial.available())loop();
  drain();
}
void send(const std::string &s) {feed(s+"\n");}
void tick(uint32_t ms) {hostNow+=ms;loop();drain();}
void steps(uint32_t total) {
  while(total) {const uint32_t step=std::min<uint32_t>(total,20);tick(step);total-=step;}
}
void reset() {
  hostNow=0;
  std::fill(hostInputs,hostInputs+70,HIGH);
  std::fill(hostOutputs,hostOutputs+70,0);
  std::fill(hostModes,hostModes+70,-1);
  hostWrites.clear();hostServoEvents.clear();Serial=FakeSerial{};
  belt=BeltState{};guide=GuideState{};
  std::fill(positions,positions+SLOT_COUNT,-1);
  speedDps=DEFAULT_SPEED_DPS;stopLatched=false;
  inputLength=0;discardLine=false;lastInputAt=0;
  logHead=logTail=0;droppedLogs=0;
  setup();drain();
}
void onlyAuxOwned() {
  for(const auto &w:hostWrites) {
    if(w.first==2 || w.first==3 || w.first==12 || w.first==13)CHECK(w.second==0);
  }
  CHECK(hostModes[22]==-1 && hostModes[24]==-1);
}
void run(const char *name,const std::function<void()> &fn) {
  reset();
  try {fn();onlyAuxOwned();++groups;}
  catch(const std::exception &e) {throw std::runtime_error(std::string(name)+": "+e.what());}
}
int main() {
 try {
  run("boot OFF, no servo signal",[] {
    CHECK(belt.output==0 && belt.pending==0 && !guide.servo.attached());
    CHECK(!guide.known && !guide.moving && Serial.baud==115200);
    CHECK(hostServoEvents.empty());
    for(auto value:positions)CHECK(value==-1);
    tick(20000);CHECK(belt.output==0 && !guide.servo.attached());
  });
  run("AUX PWM polarity and range",[] {
    send("b128");CHECK(belt.output==128 && hostOutputs[5]==128 && hostOutputs[6]==0);
    send("b0");CHECK(belt.output==0 && belt.pending==0);
    tick(1000);send("b -128");CHECK(belt.output==-128 && hostOutputs[5]==0 && hostOutputs[6]==128);
    send("b193");CHECK(stopLatched && belt.output==0 && belt.pending==0);
  });
  run("direction OFF gap and cancel",[] {
    send("b128");send("b-96");CHECK(belt.output==0 && belt.pending==-96);
    tick(999);CHECK(belt.output==0);
    tick(1);CHECK(belt.output==-96 && belt.startedAt==1000);
    send("b128");CHECK(belt.output==0 && belt.pending==128);
    send("b0");tick(2000);CHECK(belt.output==0 && belt.pending==0);
  });
  run("speed edits never extend motor deadline",[] {
    send("b128");tick(9990);send("b64");CHECK(belt.startedAt==0 && belt.output==64);
    tick(10);CHECK(belt.output==0 && belt.pending==0);
    tick(10000);CHECK(belt.output==0);
  });
  run("stop latch and explicit new command",[] {
    send("b128");send("b-128");send("stop");
    CHECK(stopLatched && belt.pending==0 && belt.output==0);
    tick(2000);send("b128");CHECK(belt.output==0);
    send("resume");CHECK(!stopLatched && belt.output==0);
    send("b128");CHECK(belt.output==128);
  });
  run("integer overflow and malformed input stop",[] {
    send("b128");send("b999999999999999999999");
    CHECK(stopLatched && belt.output==0);
    send("resume");send("b128");send("b12.5");
    CHECK(stopLatched && belt.output==0);
    send("resume");send("b128");send("speed 10 extra");
    CHECK(stopLatched && belt.output==0);
  });
  run("partial line timeout quarantines tail",[] {
    send("b128");feed("b1");tick(1000);
    CHECK(stopLatched && belt.output==0 && discardLine);
    feed("28\n");CHECK(belt.output==0 && !discardLine);
    send("resume");CHECK(belt.output==0);
  });
  run("bang stops during partial line",[] {
    send("b128");feed("b1!28\n");
    CHECK(stopLatched && belt.output==0 && belt.pending==0 && inputLength==0);
    send("resume");CHECK(belt.output==0);
  });
  run("overlong and non-ASCII input",[] {
    send("b128");feed(std::string(100,'x')+"\n");
    CHECK(stopLatched && belt.output==0);
    send("resume");send("b128");feed(std::string(1,char(-1))+"\n");
    CHECK(stopLatched && belt.output==0);
  });
  run("unrelated legacy commands cannot move main",[] {
    send("b128");send("m128");CHECK(belt.output==0 && stopLatched);
    send("resume");send("s1 180");CHECK(stopLatched && !guide.servo.attached());
    send("resume");send("g2 90");CHECK(stopLatched && !guide.servo.attached());
    send("resume");send("route1");CHECK(stopLatched && !guide.servo.attached());
  });
  run("UART backpressure cannot block 10s stop",[] {
    Serial.txBlocked=true;
    send("b128");
    for(int n=0;n<150;++n)send("status");
    CHECK(droppedLogs>0 && belt.output==128);
    tick(10000);CHECK(belt.output==0);
    Serial.txBlocked=false;drain();
    send("status");CHECK(Serial.output.find("LOG_DROPPED=")!=std::string::npos);
  });
  run("32-bit motor timing rollover",[] {
    hostNow=0xFFFFFF00u;send("b128");tick(9999);CHECK(belt.output==128);
    tick(1);CHECK(belt.output==0);
    send("b-128");CHECK(belt.pending==-128);
    tick(1000);CHECK(belt.output==-128);
  });
  if(!guideConfigValid()) {
    run("UNSET/reserved pin rejects servo",[] {
      send("g1 90");CHECK(!guide.known && !guide.servo.attached());
      send("g1 +1");CHECK(!guide.known);
      send("setleft");send("left");CHECK(positions[LEFT_SLOT]==-1);
      CHECK(hostServoEvents.empty());
      send("b64");CHECK(belt.output==64);send("stop");
    });
    std::cout<<"PASS "<<groups<<" host groups; AUX_GUIDE_PIN="<<AUX_GUIDE_PIN<<" disabled\n";
    return 0;
  }
  run("first explicit target cached before attach",[] {
    send("g1 90");
    CHECK(guide.known && !guide.moving && guide.target==90000 && guide.output==90000);
    CHECK(guide.servo.attached() && guide.servo.pin==AUX_GUIDE_PIN);
    CHECK(hostServoEvents.size()==2);
    CHECK(hostServoEvents[0]=="pulse:1472");
    CHECK(hostServoEvents[1].find("attach:")==0);
    CHECK(Serial.output.find("FIRST_TARGET: physical start unknown")!=std::string::npos);
  });
  run("relative target and retarget while ramp active",[] {
    send("g1 90");send("g1 +5");
    CHECK(guide.target==95000 && guide.output==90000 && guide.moving);
    tick(20);CHECK(guide.output==91200);
    send("g1 -1");CHECK(guide.target==94000);
    steps(100);CHECK(guide.output==94000 && !guide.moving);
  });
  run("absolute first required for relative",[] {
    send("g1 +1");CHECK(!guide.known && !guide.servo.attached());
  });
  run("command rate ramp and new target",[] {
    send("g1 0");send("speed 60");send("g1 120");steps(1000);
    CHECK(guide.output==60000 && guide.moving);
    send("g1 30");steps(500);CHECK(guide.output==30000 && !guide.moving);
  });
  run("zero speed sends explicit target directly",[] {
    send("g1 0");send("g1 180");CHECK(guide.moving);
    send("speed 0");CHECK(guide.output==180000 && !guide.moving);
  });
  run("position slots are RAM registered",[] {
    send("left");CHECK(!guide.known);
    send("g1 52");send("setleft");CHECK(positions[LEFT_SLOT]==52000);
    send("speed 0");send("g1 142");send("setright");
    send("g1 0");send("setcenter");
    send("left");CHECK(guide.target==52000 && belt.output==0);
    send("right");CHECK(guide.target==142000 && belt.output==0);
    send("center");CHECK(guide.target==0 && belt.output==0);
  });
  run("save moving command is rejected",[] {
    send("g1 0");send("g1 52");send("setleft");
    CHECK(positions[LEFT_SLOT]==-1 && guide.moving);
    steps(1000);send("setleft");CHECK(positions[LEFT_SLOT]==52000);
  });
  run("range narrows without movement",[] {
    send("range 20 160");CHECK(guide.minDeg==20 && guide.maxDeg==160 && !guide.known);
    send("g1 90");send("g1 10");CHECK(guide.target==90000);
    send("range 100 160");CHECK(guide.minDeg==20 && guide.maxDeg==160);
  });
  run("old preset outside new range is rejected",[] {
    send("g1 0");send("setcenter");send("speed 0");send("g1 90");
    send("range 20 160");send("center");CHECK(guide.target==90000);
  });
  run("guide blocked during AUX run or queued start",[] {
    send("g1 52");send("b128");send("g1 142");CHECK(guide.target==52000);
    send("b-128");CHECK(belt.pending==-128);
    send("g1 0");CHECK(guide.target==52000);
    send("b0");send("g1 142");CHECK(guide.target==142000);
  });
  run("AUX cannot start during guide ramp",[] {
    send("g1 0");send("g1 52");send("b128");CHECK(belt.output==0 && belt.pending==0);
    steps(1000);send("b128");CHECK(belt.output==128);
  });
  run("stop freezes ramp; resume does not restart",[] {
    send("g1 0");send("g1 90");tick(20);const auto frozen=guide.output;
    send("stop");CHECK(!guide.moving && guide.servo.attached() && guide.target==frozen);
    tick(1000);send("resume");tick(1000);CHECK(guide.output==frozen && !guide.moving);
    send("g1 90");CHECK(guide.moving);
  });
  run("detach releases command signal and invalidates relative origin",[] {
    send("g1 90");send("detach");
    CHECK(stopLatched && !guide.servo.attached() && !guide.known);
    send("resume");send("g1 +1");CHECK(!guide.known);
    send("g1 52");CHECK(guide.known && guide.output==52000 && !guide.moving);
  });
  run("millis rollover preserves guide ramp",[] {
    hostNow=0xFFFFFFF0u;send("g1 0");send("g1 60");tick(20);
    CHECK(guide.output==1200 && guide.moving);
    steps(980);CHECK(guide.output==60000 && !guide.moving);
  });
  run("coarse loop bounds guide jump",[] {
    send("g1 0");send("g1 180");tick(2000);
    CHECK(guide.output==6000 && guide.moving);
  });
  run("all command values and software limits",[] {
    send("g1 180");CHECK(guide.target==180000);
    send("g1 +1");CHECK(guide.target==180000);
    send("g1 181");CHECK(stopLatched);
    send("resume");send("speed 361");CHECK(stopLatched);
    send("resume");send("range 100 90");CHECK(stopLatched);
  });
  std::cout<<"PASS "<<groups<<" host groups; AUX_GUIDE_PIN="<<AUX_GUIDE_PIN<<" valid test configuration\n";
  return 0;
 } catch(const std::exception &e) {
   std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;
 }
}
