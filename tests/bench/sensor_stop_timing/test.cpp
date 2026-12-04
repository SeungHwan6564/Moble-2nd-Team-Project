// Logic/GPIO simulation only. No device, serial port or motor is accessed.
#include <Arduino.h>
#include <algorithm>
#include <functional>
#include <iostream>
#include <cstring>
#define __AVR_ATmega2560__ 1
uint32_t hostNow=0;
int hostInputs[70], hostOutputs[70], hostModes[70];
std::vector<std::pair<int,int>> hostWrites;
FakeSerial Serial;
#include "../../../arduino/bench/sensor_stop_timing_test/sensor_stop_timing_test.ino"
#define CHECK(x) do { if(!(x)) throw std::runtime_error(#x); } while(0)
void tick(uint32_t amount=1) {
  for(uint32_t i=0;i<amount;++i) { ++hostNow; loop(); }
}
void feed(const std::string &value) {
  Serial.input+=value;
  while(Serial.available()) loop();
}
void command(const std::string &value) { feed(value+"\n"); }
void sensor(uint8_t pin, int value) { hostInputs[pin]=value; loop(); }
void reset(uint32_t when=0, bool topLow=false, bool sideLow=false) {
  hostNow=when;
  std::fill(std::begin(hostInputs),std::end(hostInputs),HIGH);
  std::fill(std::begin(hostOutputs),std::end(hostOutputs),0);
  std::fill(std::begin(hostModes),std::end(hostModes),-1);
  hostInputs[TOP_PIN]=topLow?LOW:HIGH; hostInputs[SIDE_PIN]=sideLow?LOW:HIGH;
  hostWrites.clear(); Serial=FakeSerial{};
  sensors[0]=Sensor{}; sensors[1]=Sensor{};
  mainMotor=BeltState{}; trial=Trial{}; state=IDLE; nextTrialId=0;
  stopDelayMs[0]=stopDelayMs[1]=0; delayIsSet[0]=delayIsSet[1]=false;
  configuredPwm=DEFAULT_PWM; sensorTimeoutMs=DEFAULT_SENSOR_TIMEOUT_MS;
  filterMs=DEFAULT_FILTER_MS; inputLength=0; discardLine=false; lastInputAt=0;
  logHead=logTail=0; droppedLogs=0; setup(); tick(110);
}
void configureTop(unsigned long delay=300) { command("SET_TOP "+std::to_string(delay)); }
void expectOff() { CHECK(mainMotor.output==0 && hostOutputs[MAIN_IA]==0 && hostOutputs[MAIN_IB]==0); }
void completeTop(unsigned long delay=100) {
  configureTop(delay); command("TOP"); CHECK(state==SEEK_SENSOR);
  sensor(TOP_PIN,LOW); tick(static_cast<uint32_t>(std::max(delay,filterMs)));
  CHECK(trial.result==DONE_OUTPUT_OFF); expectOff();
}
void noForeignMotion() {
  for(const auto &entry:hostWrites) {
    if(entry.first!=MAIN_IA) CHECK(entry.second==0);
  }
}
int main() {
  unsigned int passed=0; std::string current;
  const auto run=[&](const char *name,const std::function<void()> &test) {
    current=name; test(); noForeignMotion(); ++passed;
  };
  try {
    run("startup and unset",[]{ reset(); expectOff(); CHECK(Serial.baud==115200); CHECK(droppedLogs==0);
      CHECK(hostModes[TOP_PIN]==INPUT && hostModes[SIDE_PIN]==INPUT);
      command("TOP"); command("SIDE"); tick(11000); expectOff(); CHECK(trial.id==0);
      CHECK(!delayIsSet[0]&&!delayIsSet[1]); });
    run("active LOW at startup and clear interval",[]{ reset(0,true);
      configureTop(); command("TOP"); expectOff(); CHECK(trial.id==0);
      sensor(TOP_PIN,HIGH); tick(99); command("TOP"); expectOff(); CHECK(trial.id==0);
      tick(); command("TOP"); CHECK(state==SEEK_SENSOR); });
    run("TOP ignores SIDE; raw-edge clock",[]{ reset(); configureTop(); command("TOP");
      sensor(SIDE_PIN,LOW); tick(20); CHECK(state==SEEK_SENSOR&&!trial.detected);
      const auto edge=hostNow; sensor(TOP_PIN,LOW); tick(10);
      CHECK(trial.edgeAt==edge && elapsedMs(trial.confirmedAt,edge)==10);
      tick(289); CHECK(mainMotor.output==128); tick(); expectOff();
      CHECK(trial.result==DONE_OUTPUT_OFF && elapsedMs(trial.outputOffAt,edge)==300); });
    run("SIDE independent; 1250ms parser",[]{ reset(0,true); command("SET_SIDE 1250");
      command("SIDE"); CHECK(state==SEEK_SENSOR && trial.target==1);
      sensor(TOP_PIN,HIGH); tick(20); CHECK(!trial.detected);
      const auto edge=hostNow; sensor(SIDE_PIN,LOW); tick(1249); CHECK(mainMotor.output>0);
      tick(); expectOff(); CHECK(elapsedMs(trial.outputOffAt,edge)==1250); });
    run("short LOW bounce ignored",[]{ reset(); configureTop(100); command("TOP");
      sensor(TOP_PIN,LOW); tick(4); sensor(TOP_PIN,HIGH); tick(20);
      CHECK(state==SEEK_SENSOR&&!trial.detected);
      const auto valid=hostNow; sensor(TOP_PIN,LOW); tick(100); expectOff();
      CHECK(trial.edgeAt==valid && trial.result==DONE_OUTPUT_OFF); });
    run("repeat edges cannot reset delay",[]{ reset(); configureTop(300); command("TOP");
      const auto edge=hostNow; sensor(TOP_PIN,LOW); tick(20);
      sensor(TOP_PIN,HIGH); tick(20); sensor(TOP_PIN,LOW); tick(259);
      CHECK(mainMotor.output>0 && trial.edgeAt==edge); tick(); expectOff();
      CHECK(elapsedMs(trial.outputOffAt,edge)==300); });
    run("explicit zero reports filter lateness",[]{ reset(); configureTop(0); command("TOP");
      const auto edge=hostNow; sensor(TOP_PIN,LOW); tick(9); CHECK(mainMotor.output>0);
      tick(); expectOff(); CHECK(trial.delayMs==0 && elapsedMs(trial.outputOffAt,edge)==10);
      tick(300); CHECK(Serial.output.find("LATE_MS=10")!=std::string::npos); });
    run("no automatic restart and blocked LOW re-arm",[]{ reset(); completeTop();
      const auto id=trial.id; tick(2000); command("TOP"); expectOff(); CHECK(trial.id==id); });
    run("STOP during sensor wait",[]{ reset(); configureTop(); command("TOP");
      command("STOP"); expectOff(); CHECK(state==IDLE&&trial.result==STOPPED);
      tick(20000); expectOff(); });
    run("STOP during stop delay",[]{ reset(); configureTop(2000); command("TOP");
      sensor(TOP_PIN,LOW); tick(100); command("stop"); expectOff();
      CHECK(trial.detected&&trial.result==STOPPED); });
    run("bang within partial input",[]{ reset(); configureTop(); command("TOP");
      feed("SET_TOP 20!"); expectOff(); CHECK(trial.result==STOPPED && discardLine);
      feed("TOP\n"); expectOff(); CHECK(state==IDLE); });
    run("sensor timeout",[]{ reset(); configureTop(); command("SET_TIMEOUT 100");
      command("TOP"); tick(99); CHECK(mainMotor.output>0); tick(); expectOff();
      CHECK(trial.result==FAILED && std::string(trial.reason)=="SENSOR_TIMEOUT"); });
    run("qualified edge must precede timeout",[]{ reset(); configureTop(); command("SET_TIMEOUT 100");
      command("TOP"); tick(91); sensor(TOP_PIN,LOW); tick(9); expectOff();
      CHECK(!trial.detected && std::string(trial.reason)=="SENSOR_TIMEOUT"); });
    run("hard 10s cap after late detection",[]{ reset(); configureTop(5000);
      command("SET_TIMEOUT 10000"); command("TOP"); tick(8000);
      sensor(TOP_PIN,LOW); tick(1999); CHECK(mainMotor.output>0); tick(); expectOff();
      CHECK(std::string(trial.reason)=="MAX_RUN_10000MS"); });
    run("restart output timestamp excludes gap",[]{ reset(); completeTop();
      const auto previousOff=hostNow; sensor(TOP_PIN,HIGH); tick(100); command("TOP");
      CHECK(state==WAIT_RESTART_GAP && !trial.started); expectOff();
      tick(899); CHECK(state==WAIT_RESTART_GAP); tick();
      CHECK(state==SEEK_SENSOR && elapsedMs(trial.outputOnAt,previousOff)==1000);
      sensor(TOP_PIN,LOW); tick(100); CHECK(trial.result==DONE_OUTPUT_OFF); });
    run("STOP cancels pending start",[]{ reset(); completeTop(); sensor(TOP_PIN,HIGH);
      tick(100); command("TOP"); CHECK(state==WAIT_RESTART_GAP);
      command("STOP"); tick(2000); expectOff(); CHECK(!trial.started&&trial.result==STOPPED); });
    run("LOW during pending start cancels without output",[]{ reset(); completeTop();
      sensor(TOP_PIN,HIGH); tick(100); command("TOP"); CHECK(state==WAIT_RESTART_GAP);
      sensor(TOP_PIN,LOW); expectOff(); CHECK(state==IDLE && !trial.started);
      tick(2000); expectOff(); });
    run("busy start/config cannot extend or edit",[]{ reset(); configureTop(300); command("TOP");
      const auto start=trial.outputOnAt; command("SIDE"); command("SET_TOP 900"); command("TOP");
      CHECK(trial.outputOnAt==start && trial.delayMs==300 && stopDelayMs[0]==300 && trial.id==1); });
    run("integer bounds signs decimals overflow",[]{ reset();
      for(const auto &v:{"-1","+1","5001","1.5","4294967295","99999999999999999999"}) {
        command(std::string("SET_TOP ")+v); CHECK(!delayIsSet[0]); expectOff(); }
      command("SET_TOP 1000"); CHECK(delayIsSet[0]&&stopDelayMs[0]==1000);
      command("SET_SIDE 5000"); CHECK(stopDelayMs[1]==5000);
      command("SET_PWM 0"); CHECK(configuredPwm==128);
      command("SET_PWM 193"); CHECK(configuredPwm==128);
      command("SET_PWM 64"); CHECK(configuredPwm==64);
      command("SET_TIMEOUT 99"); CHECK(sensorTimeoutMs==5000); });
    run("invalid setting while busy stops without applying it",[]{ reset(); configureTop(300); command("TOP");
      command("SET_TOP -1"); expectOff(); CHECK(trial.result==FAILED && stopDelayMs[0]==300); });
    run("malformed command stops active trial",[]{ reset(); configureTop(); command("TOP");
      command("BAD_COMMAND"); expectOff(); CHECK(trial.result==FAILED); });
    run("extra arguments stop active trial",[]{ reset(); configureTop(); command("TOP");
      command("TOP extra argument"); expectOff(); CHECK(trial.result==FAILED); });
    run("line overflow quarantine",[]{ reset(); configureTop(); command("TOP");
      feed(std::string(70,'X')); expectOff(); CHECK(discardLine);
      feed("TOP\n"); expectOff(); CHECK(state==IDLE); });
    run("partial timeout quarantines stale suffix",[]{ reset(); configureTop(); command("TOP");
      feed("SET_TO"); tick(1000); expectOff(); CHECK(discardLine);
      CHECK(std::string(trial.reason)=="PARTIAL_LINE_TIMEOUT");
      tick(2000); feed("TOP\n"); expectOff(); CHECK(state==IDLE); });
    run("non-ASCII input fails closed",[]{ reset(); configureTop(); command("TOP");
      feed(std::string(1,static_cast<char>(0xFF))); expectOff(); CHECK(discardLine); });
    run("UART congestion does not block control",[]{ reset(); Serial.txBlocked=true;
      configureTop(100); command("TOP"); for(int i=0;i<20;++i)command("STATUS");
      CHECK(droppedLogs>0); const auto edge=hostNow; sensor(TOP_PIN,LOW); tick(100);
      expectOff(); CHECK(trial.result==DONE_OUTPUT_OFF && elapsedMs(trial.outputOffAt,edge)==100);
      Serial.txBlocked=false; tick(1000); command("STATUS"); tick(2000);
      CHECK(Serial.output.find("LOG_DROPPED=")!=std::string::npos); });
    run("filter configurable, clear qualification reset",[]{ reset(); configureTop(50);
      command("SET_FILTER 100"); command("TOP"); expectOff(); tick(100); command("TOP");
      sensor(TOP_PIN,LOW); tick(99); CHECK(mainMotor.output>0); tick(); expectOff();
      CHECK(elapsedMs(trial.outputOffAt,trial.edgeAt)==100); });
    run("unexpected state forces OFF",[]{ reset(); configureTop(); command("TOP");
      state=static_cast<TestState>(99); loop(); expectOff(); CHECK(trial.result==FAILED); });
    run("invalid target forces OFF without indexing it",[]{ reset(); configureTop(); command("TOP");
      trial.target=255; loop(); expectOff(); CHECK(trial.result==FAILED); });
    run("32-bit millis wrap stop delay",[]{ reset(0xFFFFFF00U); configureTop(500); command("TOP");
      const auto edge=hostNow; sensor(TOP_PIN,LOW); tick(500); expectOff();
      CHECK(trial.result==DONE_OUTPUT_OFF && elapsedMs(trial.outputOffAt,edge)==500); });
    run("32-bit wrap restart gap",[]{ reset(0xFFFFFE00U); completeTop();
      const auto off=hostNow; sensor(TOP_PIN,HIGH); tick(100); command("TOP");
      tick(900); CHECK(state==SEEK_SENSOR && elapsedMs(trial.outputOnAt,off)==1000); });
    run("coarse service reports lateness honestly",[]{ reset(); configureTop(100); command("TOP");
      sensor(TOP_PIN,LOW); tick(10); hostNow+=150; loop(); expectOff();
      CHECK(trial.result==DONE_OUTPUT_OFF && elapsedMs(trial.outputOffAt,trial.edgeAt)==160); });
    run("STOP idle retains measured result",[]{ reset(); completeTop(); const auto stamp=trial.outputOffAt;
      command("STOP"); CHECK(trial.result==DONE_OUTPUT_OFF&&trial.outputOffAt==stamp); expectOff(); });
    run("both sensors LOW cannot create a trial",[]{ reset(0,true,true);
      command("SET_TOP 100"); command("SET_SIDE 100"); command("TOP"); command("SIDE");
      expectOff(); CHECK(trial.id==0); });
    run("trial settings reset on reboot",[]{ reset(); configureTop(2500); command("SET_SIDE 1500");
      reset(); CHECK(!delayIsSet[0]&&!delayIsSet[1]); expectOff(); });
    std::cout<<"PASS "<<passed<<" host logic groups; no physical hardware exercised\n";
    return 0;
  } catch(const std::exception &error) {
    std::cerr<<"FAIL "<<current<<": "<<error.what()<<"\n"; return 1;
  }
}
