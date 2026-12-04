// Actual integration + unchanged original sketches. All device APIs are stubs.
#include <Arduino.h>
#include <algorithm>
#include <functional>
#include <iostream>
#include <cstring>
#define __AVR_ATmega2560__ 1
#define NUM_DIGITAL_PINS 70
uint32_t hostNow = 0;
int hostInputs[70], hostOutputs[70], hostModes[70];
std::vector<std::pair<int,int>> hostWrites;
std::vector<std::string> hostServoEvents;
FakeSerial Serial;
#include "../../../arduino/integration/main_aux_sorting/MainAuxController.cpp"
namespace M = MainCore;
namespace A = AuxCore;
namespace I = MainAux;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (0)

void tick(uint32_t n = 1) { for (uint32_t i = 0; i < n; ++i) { ++hostNow; I::update(); } }
void command(const std::string &s) {
  Serial.input += s + "\n";
  while (Serial.available()) I::update();
}
void waitFor(const std::function<bool()> &predicate, uint32_t limit = 30000) {
  for (uint32_t i = 0; i < limit && !predicate(); ++i) tick();
  if (!predicate()) throw std::runtime_error(std::string("wait state=") + M::stateName() +
      " link=" + I::phaseName() + " reason=" + M::lastReason);
}
void state(M::State s) { waitFor([=]{ return M::state == s; }); }
void allOff() {
  CHECK(!M::motorOutput && A::beltIdle());
  CHECK(hostOutputs[2] == 0 && hostOutputs[3] == 0 && hostOutputs[5] == 0 && hostOutputs[6] == 0);
}
void reset(uint32_t now = 0) {
  hostNow = now;
  std::fill(std::begin(hostInputs),std::end(hostInputs),HIGH);
  hostInputs[26] = LOW; // Current physical NC contact connected/released; OPEN tests override explicitly.
  std::fill(std::begin(hostOutputs),std::end(hostOutputs),0);
  std::fill(std::begin(hostModes),std::end(hostModes),-1);
  hostWrites.clear(); hostServoEvents.clear(); Serial = FakeSerial{};
  M::sensors[0] = M::Sensor{}; M::sensors[1] = M::Sensor{};
  M::axes[0] = M::Axis{}; M::axes[1] = M::Axis{}; M::cycle = M::Cycle{};
  M::calibration = M::Calibration{}; M::nextCalibration = 0;
  M::state = M::IDLE; M::pendingMove = M::TO_TOP; M::labelPolicy = M::POLICY_UNSET;
  M::motorOutput = M::ejectAxis = 0;
  M::stateAt = M::motorAt = M::motorOffAt = M::edgeBase = M::topConsumed = M::sideBaseline = 0;
  M::nextCycle = M::nextRequest = M::lastHeartbeat = 0;
  M::motorHasStopped = M::liveMode = M::heartbeatSeen = M::externalSessionBound = false;
  M::inputLength = 0; M::discardLine = false; M::lastInputAt = 0;
  M::logHead = M::logTail = 0; M::droppedLogs = 0; M::lastReason = "BOOT";
  A::belt = A::BeltState{}; A::guide = A::GuideState{}; A::auxAuto = A::AutoState{};
  A::auxApi = A::AuxApiState{}; A::stopLatched = false; A::speedDps = A::DEFAULT_SPEED_DPS;
  A::inputLength = 0; A::discardLine = false; A::lastInputAt = 0;
  A::logHead = A::logTail = 0; A::droppedLogs = 0;
  I::handoff = I::Handoff{}; I::lastOrigin = I::UNKNOWN_ORIGIN;
  I::transferMs[0] = I::transferMs[1] = 0;
  I::mapping[0] = I::mapping[1] = I::mapping[2] = -1;
  I::txOwner = -1; I::preferAux = false;
  I::begin(); tick(110);
}
void homes() { command("HOME1"); command("HOME2"); tick(310); CHECK(M::homeReady(0) && M::homeReady(1)); }
void configure() {
  command("SET_TRANSFER_TOP 100"); command("SET_TRANSFER_SIDE 200");
  command("MAP CAM_LENS_MISSING END"); command("MAP MCP_LABEL_MISSING LEFT"); command("MAP MCP_PIN_MISSING RIGHT");
}
void top() {
  command("START"); state(M::SEEK_TOP);
  const uint32_t edge = hostNow; hostInputs[22] = LOW; I::update(); tick(669);
  CHECK(M::motorOutput == 128); tick(); CHECK(M::state == M::TOP_SETTLE);
  CHECK(M::elapsedMs(M::motorOffAt,edge) == 670); tick(300); CHECK(M::state == M::WAIT_TOP_RESULT);
  hostInputs[22] = HIGH; tick(110);
}
void side() {
  command("TEST MCP_PASS"); state(M::SEEK_SIDE);
  const uint32_t edge = hostNow; hostInputs[24] = LOW; I::update(); tick(899);
  CHECK(M::motorOutput == 128); tick(); CHECK(M::state == M::SIDE_SETTLE);
  CHECK(M::elapsedMs(M::motorOffAt,edge) == 900); tick(300); CHECK(M::state == M::WAIT_SIDE_RESULT);
  hostInputs[24] = HIGH; tick(110);
}
void running() { waitFor([] {return A::auxApi.phase == A::API_RUNNING && I::handoff.phase == I::TRANSFERRING;}); }
void completeAux() {
  state(M::WAIT_CLEAR);
  command("CLEAR"); CHECK(M::state == M::WAIT_CLEAR); CHECK(!A::auxIsReady());
  waitFor([]{return I::handoff.phase == I::WAIT_EMPTY;}); allOff();
  CHECK(A::auxIsDone() && A::auxAuto.needsEmptyConfirmation);
  command("CLEAR"); command("START"); CHECK(M::state == M::WAIT_CLEAR); allOff();
  command("VERIFYEMPTY"); CHECK(A::auxIsReady()); CHECK(M::state == M::WAIT_CLEAR);
  command("CLEAR"); CHECK(M::state == M::IDLE && !M::cycle.id && I::handoff.phase == I::NONE); allOff();
}
void checkNoAuxOutput() {
  for (const auto &p:hostWrites) if (p.first == 5 || p.first == 6 || p.first == 10) CHECK(p.second == 0);
  for (const auto &s:hostServoEvents) CHECK(s.rfind("attach:11:",0) != 0);
}
int main() {
  unsigned passed = 0; std::string current;
  const auto run=[&](const char *name,const std::function<void()> &test){current=name;test();++passed;};
  try {
    run("boot no belt and no servo attach",[]{reset();allOff();CHECK(hostServoEvents.empty());CHECK(Serial.baud==115200);CHECK(hostModes[22]==INPUT&&hostModes[24]==INPUT);});
    run("source presets and unassigned integration settings",[]{reset();CHECK(M::timings[0]==670&&M::timings[1]==900&&M::timings[2]==2500);CHECK(M::pwm==128);CHECK(M::axes[0].home==180&&M::axes[0].eject==0&&M::axes[1].home==0&&M::axes[1].eject==180);CHECK(A::positions[0]==5000&&A::positions[1]==60000&&A::positions[2]==160000);CHECK(A::auxAuto.pwm==192&&A::auxAuto.runMs==8000&&A::speedDps==60);CHECK(!I::transferMs[0]&&!I::transferMs[1]&&I::mapping[2]==-1);});
    run("camera original normal path and no AUX activity",[]{reset();homes();top();command("TEST CAM_PASS");CHECK(M::ejectAxis==0);state(M::WAIT_CLEAR);CHECK(M::axes[0].output==180000&&M::axes[1].output==0);CHECK(M::cycle.left==M::NOT_REQUIRED);checkNoAuxOutput();command("CLEAR");CHECK(M::state==M::IDLE);});
    run("MCP original normal path with exact 2500ms and S2",[]{reset();homes();top();side();command("TEST SIDE_PASS");state(M::MOVE_SERVO2);const uint32_t at=M::motorAt;tick(2499);CHECK(M::motorOutput==128);tick();CHECK(M::state==M::SERVO2_SETTLE&&M::elapsedMs(M::motorOffAt,at)==2500);state(M::WAIT_CLEAR);CHECK(M::ejectAxis==1&&M::axes[1].output==0&&M::cycle.route==M::MCP_OK);checkNoAuxOutput();});
    run("unassigned timing and route prohibit guide and transfer",[]{reset();homes();top();command("TEST CAM_LENS_MISSING");tick(1000);CHECK(I::handoff.phase==I::NEED_SETTINGS&&M::state==M::WAIT_AUX_READY);allOff();CHECK(!A::guide.servo.attached());});
    run("SIDE setting cannot substitute for TOP",[]{reset();homes();command("SET_TRANSFER_SIDE 200");command("MAP CAM_LENS_MISSING END");top();command("TEST CAM_LENS_MISSING");tick(1000);CHECK(I::handoff.phase==I::NEED_SETTINGS);allOff();});
    run("TOP timing cannot substitute for SIDE",[]{reset();homes();command("SET_TRANSFER_TOP 100");command("MAP MCP_PIN_MISSING RIGHT");top();side();command("TEST LEFT_PIN_MISSING");tick(1000);CHECK(I::handoff.phase==I::NEED_SETTINGS&&I::handoff.origin==I::SIDE_ORIGIN);allOff();});
    run("fill missing TOP settings during current wait then lens END",[]{reset();homes();top();command("TEST CAM_LENS_MISSING");command("SET_TRANSFER_TOP 100");command("MAP CAM_LENS_MISSING END");running();CHECK(I::handoff.origin==I::TOP_ORIGIN&&I::handoff.duration==100&&A::guide.target==5000&&A::belt.output==-192);completeAux();});
    run("AUX actual output before main transfer and original 8s clock",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");running();state(M::TRANSFER_AUX);CHECK(A::belt.output==-192&&M::motorOutput==128);CHECK(M::elapsedMs(M::motorAt,A::belt.startedAt)<1001);state(M::WAIT_CLEAR);CHECK(M::elapsedMs(M::motorOffAt,M::motorAt)==100);const uint32_t start=A::belt.startedAt;waitFor([]{return A::auxIsDone();});CHECK(M::elapsedMs(hostNow,start)==8000);allOff();});
    run("TOP HOLD fixed center positive192 without defect maps",[]{reset();homes();command("SET_TRANSFER_TOP 100");top();command("TEST TOP_HOLD");running();CHECK(A::auxApi.route==A::AUX_HOLD&&A::guide.target==5000&&A::belt.output==192&&M::cycle.product==M::UNKNOWN_PRODUCT);completeAux();});
    run("SIDE pin route uses SIDE duration and right preset",[]{reset();homes();configure();top();side();command("TEST LEFT_PIN_MISSING");running();CHECK(I::handoff.origin==I::SIDE_ORIGIN&&I::handoff.duration==200&&A::guide.target==160000&&A::belt.output==-192);completeAux();});
    run("right pin also same semantic pin route without duplicate",[]{reset();homes();configure();top();side();command("TEST RIGHT_PIN_MISSING");running();const uint32_t at=A::belt.startedAt;command("TEST RIGHT_PIN_MISSING");tick(30);CHECK(A::belt.startedAt==at&&M::cycle.defects==2);completeAux();});
    run("label policy stays undecided with no AUX output",[]{reset();homes();configure();top();command("TEST MCP_LABEL_MISSING");CHECK(M::state==M::WAIT_LABEL_POLICY&&M::labelPolicy==M::POLICY_UNSET);tick(1000);allOff();CHECK(!A::guide.servo.attached());});
    run("explicit bench label DIRECT retains skipped and TOP origin",[]{reset();homes();configure();top();command("TEST MCP_LABEL_MISSING");command("LABEL_POLICY DIRECT");running();CHECK(M::cycle.left==M::SKIPPED&&I::handoff.origin==I::TOP_ORIGIN&&A::guide.target==60000);completeAux();});
    run("explicit label SIDE retains SIDE origin after normal side",[]{reset();homes();configure();top();command("TEST MCP_LABEL_MISSING");command("LABEL_POLICY SIDE");state(M::SEEK_SIDE);hostInputs[24]=LOW;I::update();tick(1200);CHECK(M::state==M::WAIT_SIDE_RESULT);hostInputs[24]=HIGH;tick(110);command("TEST SIDE_PASS");running();CHECK(I::handoff.origin==I::SIDE_ORIGIN&&I::handoff.duration==200&&M::cycle.route==M::LABEL_ROUTE);completeAux();});
    run("mixed label and pin does not auto select priority",[]{reset();homes();configure();top();command("TEST MCP_LABEL_MISSING");command("LABEL_POLICY SIDE");state(M::SEEK_SIDE);hostInputs[24]=LOW;I::update();tick(1200);hostInputs[24]=HIGH;tick(110);command("TEST LEFT_PIN_MISSING");CHECK(M::state==M::WAIT_ROUTE_CHOICE&&M::cycle.defects==3);allOff();command("CHOOSE MCP_PIN_MISSING");running();CHECK(M::cycle.defects==3&&A::auxApi.route==A::AUX_RIGHT);completeAux();});
    run("SIDE HOLD positive direction and separate SIDE timing",[]{reset();homes();configure();top();side();command("TEST SIDE_HOLD");running();CHECK(I::handoff.origin==I::SIDE_ORIGIN&&A::belt.output==192);completeAux();});
    run("external and TEST AUX_READY cannot bypass real prepare",[]{reset();homes();top();command("TEST CAM_LENS_MISSING");command("TEST AUX_READY");command("AUX_READY BENCH_LOCAL 1 CAM_LENS_MISSING");command("SET_TRANSFER 100");tick(50);CHECK(I::handoff.phase==I::NEED_SETTINGS);allOff();});
    run("early operator verify cannot end preparation",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");command("VERIFYEMPTY");CHECK(I::handoff.phase==I::PREPARING&&!A::auxIsReady());allOff();});
    run("map and time cannot change accepted current handoff",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");running();command("MAP CAM_LENS_MISSING LEFT");command("SET_TRANSFER_TOP 4999");CHECK(I::mapping[2]==2&&I::transferMs[0]==100&&I::handoff.duration==100);completeAux();});
    run("STOP during preparation freezes guide and cancels reserved work",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");command("STOP");allOff();CHECK(A::stopLatched&&!A::guide.moving&&I::handoff.phase==I::ABORTED);tick(12000);allOff();CHECK(M::state==M::STOPPED);});
    run("STOP during both belt outputs keeps both off",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");state(M::TRANSFER_AUX);CHECK(M::motorOutput&&A::belt.output);command("STOP");allOff();tick(10000);allOff();CHECK(M::state==M::STOPPED&&A::auxApi.phase==A::API_CANCELLED);});
    run("STOP after main finish then explicit recovery no automatic restart",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");state(M::WAIT_CLEAR);command("STOP");command("RESUME");CHECK(A::stopLatched);command("CLEAR");CHECK(M::state==M::STOPPED);command("VERIFYEMPTY");CHECK(A::stopLatched);command("RESUME");CHECK(!A::stopLatched&&M::state==M::STOPPED);allOff();command("CLEAR");CHECK(M::state==M::IDLE);allOff();command("START");state(M::SEEK_TOP);});
    run("STOP before a passage can recover and later handoff works",[]{reset();homes();configure();command("STOP");command("VERIFYEMPTY");command("RESUME");CHECK(M::state==M::IDLE&&I::handoff.phase==I::NONE);top();command("TEST CAM_LENS_MISSING");running();completeAux();});
    run("DETACH releases all three servo signals",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");running();command("DETACH");allOff();CHECK(!M::axes[0].servo.attached()&&!M::axes[1].servo.attached()&&!A::guide.servo.attached());});
    run("guide prepare timeout becomes main FAULT",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");A::guide.moving=true;A::speedDps=0;tick(15001);CHECK(M::state==M::FAULT&&I::handoff.phase==I::ABORTED);allOff();});
    run("prepare rejection prohibits main release",[]{reset();homes();configure();top();A::positions[A::CENTER_SLOT]=-1;command("TEST CAM_LENS_MISSING");CHECK(M::state==M::FAULT);CHECK(!strcmp(M::lastReason,"AUX_PREPARE_REJECTED"));allOff();});
    run("queued AUX restart gap keeps MAIN off until real AUX output",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");waitFor([]{return A::auxApi.phase==A::API_SETTLING;});A::belt.hasStopped=true;A::belt.stoppedAt=hostNow;waitFor([]{return I::handoff.phase==I::WAIT_OUTPUT;});CHECK(A::belt.pending==-192&&!A::belt.output&&!M::motorOutput);tick(200);CHECK(!A::belt.output&&!M::motorOutput);running();CHECK(A::belt.output==-192);completeAux();});
    run("missing queued AUX output times out before MAIN release",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");waitFor([]{return A::auxApi.phase==A::API_SETTLING;});A::belt.hasStopped=true;A::belt.stoppedAt=hostNow;waitFor([]{return I::handoff.phase==I::WAIT_OUTPUT;});A::belt.pending=0;waitFor([]{return M::state==M::FAULT;},2600);CHECK(!strcmp(M::lastReason,"AUX_OUTPUT_START_FAILED"));allOff();});
    run("STOP removes queued AUX output before restart gap ends",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");waitFor([]{return A::auxApi.phase==A::API_SETTLING;});A::belt.hasStopped=true;A::belt.stoppedAt=hostNow;waitFor([]{return I::handoff.phase==I::WAIT_OUTPUT;});CHECK(A::belt.pending==-192);command("STOP");allOff();tick(11000);allOff();CHECK(M::state==M::STOPPED);});
    run("AUX output interrupted stops main and never becomes HOLD",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");state(M::TRANSFER_AUX);A::belt.output=0;hostOutputs[6]=0;tick();CHECK(M::state==M::FAULT&&!strcmp(M::lastReason,"AUX_OUTPUT_INTERRUPTED"));CHECK(M::cycle.route==M::LENS_ROUTE);allOff();});
    run("AUX state without main request becomes FAULT",[]{reset();A::stopLatched=true;tick();CHECK(M::state==M::FAULT);allOff();});
    run("AUX phase mismatch after main transfer stops rather than hanging",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");state(M::WAIT_CLEAR);A::auxApi.phase=A::API_IDLE;tick();CHECK(M::state==M::FAULT&&!strcmp(M::lastReason,"AUX_PHASE_MISMATCH"));allOff();});
    run("main sensor timeout also cancels AUX",[]{reset();homes();command("START");tick(5000);CHECK(M::state==M::FAULT&&!strcmp(M::lastReason,"SENSOR_TIMEOUT"));CHECK(A::stopLatched);allOff();});
    run("inspection timeout does not become product defect",[]{reset();homes();top();M::resultTimeoutMs=100;tick();CHECK(M::state==M::FAULT&&!strcmp(M::lastReason,"INSPECTION_TIMEOUT"));CHECK(M::cycle.top==M::NOT_RUN);allOff();});
    run("extra TOP while main waits on running AUX faults both",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");state(M::WAIT_CLEAR);hostInputs[22]=LOW;tick(6);CHECK(M::state==M::FAULT&&!strcmp(M::lastReason,"UNEXPECTED_TOP_REENTRY_DURING_AUX"));allOff();});
    run("extra TOP after empty acknowledgement before CLEAR also faults",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");waitFor([]{return I::handoff.phase==I::WAIT_EMPTY;});command("VERIFYEMPTY");hostInputs[22]=LOW;tick(6);CHECK(M::state==M::FAULT);allOff();});
    run("heartbeat remains enforced after main transfer",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");state(M::WAIT_CLEAR);M::liveMode=true;M::heartbeatSeen=true;M::lastHeartbeat=hostNow;tick(5000);CHECK(M::state==M::FAULT&&!strcmp(M::lastReason,"PC_HEARTBEAT_TIMEOUT"));allOff();});
    run("wrong passage context cancels instead of reclassifying",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");running();++M::cycle.id;tick();CHECK(M::state==M::FAULT&&!strcmp(M::lastReason,"AUX_CONTEXT_MISMATCH"));allOff();});
    run("late external result from old request cannot change route",[]{reset();homes();configure();command("SESSION EXTERNAL1");top();const std::string req=std::string(M::session)+" "+std::to_string(M::cycle.id)+" "+std::to_string(M::cycle.request);command("TOP_RESULT "+req+" CAMERA_MODULE DEFECT");running();const uint32_t at=A::belt.startedAt;command("TOP_RESULT "+req+" CAMERA_MODULE PASS");CHECK(M::cycle.route==M::LENS_ROUTE&&A::belt.startedAt==at);completeAux();});
    run("partial input while AUX alone runs stops both",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");state(M::WAIT_CLEAR);Serial.input+="BAD_PARTIAL";while(Serial.available())I::update();tick(1000);CHECK(M::state==M::FAULT&&!strcmp(M::lastReason,"PARTIAL_LINE_TIMEOUT"));allOff();});
    run("bang preempts partial line and never restarts old cycle",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");running();Serial.input+="PART!START\n";while(Serial.available())I::update();allOff();tick(11000);allOff();CHECK(M::state==M::STOPPED);});
    run("STOP cannot clear an existing FAULT",[]{reset();homes();command("START");tick(5000);CHECK(M::state==M::FAULT);command("STOP");CHECK(M::state==M::FAULT);allOff();});
    run("measured TOP 6000 and SIDE 3400 accepted",[]{reset();command("SET_TRANSFER_TOP 6000");command("SET_TRANSFER_SIDE 3400");CHECK(I::transferMs[0]==6000&&I::transferMs[1]==3400);allOff();});
    run("TOP 6000 main finishes before AUX original 8000 clock",[]{reset();homes();command("SET_TRANSFER_TOP 6000");command("SET_TRANSFER_SIDE 3400");command("MAP CAM_LENS_MISSING END");top();command("TEST CAM_LENS_MISSING");running();state(M::TRANSFER_AUX);const uint32_t mainStart=M::motorAt, auxStart=A::belt.startedAt;tick(5999);CHECK(M::state==M::TRANSFER_AUX&&M::motorOutput==128&&!A::auxIsDone());tick();CHECK(M::state==M::WAIT_CLEAR&&M::elapsedMs(M::motorOffAt,mainStart)==6000&&!A::auxIsDone());CHECK(M::elapsedMs(hostNow,auxStart)<8000);completeAux();});
    run("invalid transfer values preserve unset settings",[]{reset();command("SET_TRANSFER_TOP -1");command("SET_TRANSFER_SIDE 7001");command("SET_TRANSFER_TOP 100 X");CHECK(!I::transferMs[0]&&!I::transferMs[1]);allOff();});
    run("32-bit clock wrap through an auxiliary cycle",[]{reset(0xfffff000UL);homes();configure();top();command("TEST TOP_HOLD");running();completeAux();CHECK(hostNow<0xfffff000UL);});
    run("blocked UART never delays eight-second completion",[]{reset();homes();configure();top();command("TEST CAM_LENS_MISSING");running();Serial.txBlocked=true;for(int i=0;i<10;++i)command("STATUS");waitFor([]{return I::handoff.phase==I::WAIT_EMPTY;});CHECK(M::droppedLogs>0);allOff();Serial.txBlocked=false;});
    run("shared TX preserves complete original lines",[]{reset();Serial.output.clear();M::logHead=M::logTail=A::logHead=A::logTail=0;I::txOwner=-1;M::queueLog_P(PSTR("MAIN_SENTINEL_1234567890123456789012345678901234567890"));A::queueLog_P(PSTR("AUX_SENTINEL_abcdefghijklmnopqrstuvwxyz1234567890"));for(int i=0;i<20;++i)I::pumpLogs();CHECK(Serial.output.find("MAIN_SENTINEL_1234567890123456789012345678901234567890\n")!=std::string::npos);CHECK(Serial.output.find("AUX_SENTINEL_abcdefghijklmnopqrstuvwxyz1234567890\n")!=std::string::npos);});
    std::cout<<"PASS "<<passed<<" host main-AUX integration groups; no physical device access\n";
    return 0;
  } catch(const std::exception &e) {
    std::cerr<<"FAIL "<<current<<": "<<e.what()<<" after "<<passed<<" groups\n";
    return 1;
  }
}
