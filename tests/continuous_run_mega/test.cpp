// Actual integrated controller, simulated Arduino/Servo only. No COM access.
#define main archived_integration_main
#include "../integration/main_aux_sorting/test.cpp"
#undef main

void liveTick(uint32_t n = 1) {
  for (uint32_t i=0;i<n;++i) {
    if (hostNow % 1000 == 0) command("PING "+std::string(M::session));
    tick();
  }
}
void liveWait(const std::function<bool()> &predicate,uint32_t limit=40000) {
  for(uint32_t i=0;i<limit&&!predicate();++i) liveTick();
  if(!predicate()) throw std::runtime_error(std::string("wait state=")+M::stateName()+" reason="+M::lastReason);
}
void freshRun(uint32_t now=0) {
  reset(now);
  I::transferMs[0]=MainAuxSettings::TRANSFER_TOP_MS;
  I::transferMs[1]=MainAuxSettings::TRANSFER_SIDE_MS;
  I::mapping[0]=MainAuxSettings::LABEL_DESTINATION;
  I::mapping[1]=MainAuxSettings::PIN_DESTINATION;
  I::mapping[2]=MainAuxSettings::LENS_DESTINATION;
  M::lastS1IgnoredBeamSequence=0;
  homes(); command("SESSION CONTINUOUS01"); command("MODE LIVE"); command("PING CONTINUOUS01");
  command("START"); liveWait([]{return M::state==M::SEEK_TOP;});
  CHECK(I::continuous.enabled && M::motorOutput==128 && !M::cycle.id);
}
std::string context() {
  return std::string(M::session)+" "+std::to_string(M::cycle.id)+" "+std::to_string(M::cycle.request);
}
void reachTop(bool release=true) {
  CHECK(M::state==M::SEEK_TOP && I::continuousWaitingForInput());
  const auto edge=hostNow; hostInputs[22]=LOW; I::update(); liveTick(669);
  CHECK(M::motorOutput==128); liveTick();
  CHECK(M::state==M::TOP_SETTLE && !M::motorOutput && M::elapsedMs(M::motorOffAt,edge)==670);
  liveTick(300); CHECK(M::state==M::WAIT_TOP_RESULT);
  if(release){hostInputs[22]=HIGH;liveTick(110);}
}
void topResult(const char *product,const char *verdict) { command("TOP_RESULT "+context()+" "+product+" "+verdict); }
void reachSide() {
  liveWait([]{return M::state==M::SEEK_SIDE;});
  const auto edge=hostNow;hostInputs[24]=LOW;I::update();liveTick(899);
  CHECK(M::motorOutput==128);liveTick();
  CHECK(M::state==M::SIDE_SETTLE && !M::motorOutput && M::elapsedMs(M::motorOffAt,edge)==900);
  liveTick(300); CHECK(M::state==M::WAIT_SIDE_RESULT);
  hostInputs[24]=HIGH;liveTick(110);
}
void sideResult(const char *left,const char *right) {command("SIDE_RESULT "+context()+" "+left+" "+right);}
void nextInput() {
  liveWait([]{return I::continuousWaitingForInput();});
  CHECK(I::continuous.enabled && M::motorOutput==128 && !M::cycle.id && !M::cycle.request);
  CHECK(M::homeReady(0)&&M::homeReady(1)&&A::auxIsReady());
}
void flushLogs(){for(unsigned i=0;i<2000;++i)I::pumpLogs();}
void noOperatorAck() {
  flushLogs();
  CHECK(Serial.output.find("OPERATOR_EMPTY_ACK")==std::string::npos);
  CHECK(Serial.output.find("OPERATOR_AUX_EMPTY_ACK")==std::string::npos);
  CHECK(Serial.output.find("AUX_API_OPERATOR_EMPTY_CONFIRMED")==std::string::npos);
}
void labelAux() {
  reachTop();topResult("MCP3008","DEFECT");reachSide();sideResult("DEFECT","PASS");
  liveWait([]{return M::state==M::TRANSFER_AUX;});
  CHECK(M::cycle.route==M::LABEL_ROUTE&&M::cycle.defects==3&&A::auxApi.route==A::AUX_LEFT);
}
void assertFault(const char *reason) {
  CHECK(M::state==M::FAULT && !I::continuous.enabled);
  CHECK(!strcmp(M::lastReason,reason));allOff();
}
int main(){
  unsigned passed=0;const char *current="boot";
  const auto run=[&](const char *name,const std::function<void()> &test){current=name;test();++passed;std::cout<<"PASS "<<name<<"\n";};
  try {
    run("boot reports disabled and never moves",[]{reset();CHECK(!I::continuous.enabled);allOff();CHECK(hostServoEvents.empty());flushLogs();CHECK(Serial.output.find("RUN_STATUS V=1 ENABLED=0 INPUT_ALLOWED=0 PHASE=IDLE SESSION=BENCH_LOCAL PASSAGE=0")!=std::string::npos);});
    run("BENCH remains a single cycle",[]{reset();homes();top();command("TEST CAM_PASS");state(M::WAIT_CLEAR);CHECK(!I::continuous.enabled);tick(10000);CHECK(M::state==M::WAIT_CLEAR);allOff();});
    run("LIVE START once enables indefinite empty input wait",[]{freshRun();const auto at=M::motorAt;liveTick(65000);CHECK(I::continuousWaitingForInput()&&M::motorOutput==128&&M::motorAt==at&&!M::cycle.id);});
    run("TOP after long idle retains exact stop timing and watchdog origin",[]{freshRun();liveTick(30000);reachTop();CHECK(M::cycle.id==1&&M::cycle.request==1&&M::cycle.top==M::NOT_RUN);});
    run("camera normal returns HOME and automatically accepts next product",[]{freshRun();reachTop();topResult("CAMERA_MODULE","PASS");CHECK(!M::motorOutput&&M::ejectAxis==0);nextInput();CHECK(M::nextCycle==1&&M::nextRequest==1);noOperatorAck();});
    run("MCP normal retains SIDE and 2500ms move then S2",[]{freshRun();reachTop();topResult("MCP3008","PASS");reachSide();sideResult("PASS","PASS");liveWait([]{return M::state==M::MOVE_SERVO2;});const auto at=M::motorAt;liveTick(2499);CHECK(M::motorOutput==128);liveTick();CHECK(M::state==M::SERVO2_SETTLE&&M::elapsedMs(M::motorOffAt,at)==2500);nextInput();CHECK(M::ejectAxis==1&&M::nextRequest==2);});
    run("two automatic passages increment identifiers and reject old reply",[]{freshRun();reachTop();const auto old=context();topResult("CAMERA_MODULE","PASS");nextInput();reachTop();CHECK(M::cycle.id==2&&M::cycle.request==2);command("TOP_RESULT "+old+" CAMERA_MODULE DEFECT");CHECK(M::state==M::WAIT_TOP_RESULT&&M::cycle.top==M::NOT_RUN);topResult("CAMERA_MODULE","PASS");nextInput();CHECK(M::nextCycle==2&&M::nextRequest==2);});
    run("label SIDE transfer carries MAIN through AUX completion beyond 10s",[]{freshRun();labelAux();const auto at=M::motorAt;liveWait([]{return M::state==M::RUN_AUX_FINISH_WAIT;});CHECK(M::elapsedMs(hostNow,at)==4500&&M::motorOutput==128&&A::belt.output==-192);const auto writes=hostWrites.size();CHECK(!I::continuousWaitingForInput());nextInput();CHECK(M::elapsedMs(hostNow,at)>=10500&&M::motorAt==at);for(size_t i=writes;i<hostWrites.size();++i)if(hostWrites[i].first==2)CHECK(hostWrites[i].second!=0);CHECK(!A::auxAuto.needsEmptyConfirmation&&I::handoff.phase==I::NONE);noOperatorAck();flushLogs();CHECK(Serial.output.find("AUX_SEQUENCE_RELEASED PHYSICAL_EXIT=UNVERIFIED OPERATOR_CONFIRMED=0")!=std::string::npos);});
    run("TOP lens transfer retains 8000ms and 6000ms AUX delay",[]{freshRun();reachTop();topResult("CAMERA_MODULE","DEFECT");liveWait([]{return M::state==M::TRANSFER_AUX;});const auto at=M::motorAt;liveTick(5999);CHECK(A::belt.output==0&&M::motorOutput==128);liveTick();liveWait([]{return A::belt.output!=0;},20);CHECK(M::elapsedMs(A::belt.startedAt,at)>=6000);liveWait([]{return M::state==M::RUN_AUX_FINISH_WAIT;});CHECK(M::elapsedMs(hostNow,at)==8000&&A::auxApi.route==A::AUX_RIGHT);nextInput();CHECK(M::elapsedMs(hostNow,at)>=15500);noOperatorAck();});
    run("HOLD stays positive AUX and automatically releases only sequence",[]{freshRun();reachTop();topResult("UNKNOWN","HOLD");liveWait([]{return A::auxApi.phase==A::API_RUNNING;});CHECK(A::belt.output==192&&M::cycle.route==M::HOLD_ROUTE);nextInput();noOperatorAck();});
    run("MAIN-only sensor clear wait cannot enable new input",[]{freshRun();reachTop(false);topResult("CAMERA_MODULE","PASS");liveWait([]{return M::state==M::RUN_SENSOR_CLEAR_WAIT;});CHECK(!M::motorOutput&&!I::continuousWaitingForInput()&&M::cycle.id==1);liveTick(300);CHECK(M::state==M::RUN_SENSOR_CLEAR_WAIT);hostInputs[22]=HIGH;liveTick(110);nextInput();});
    run("uncleared sensor eventually faults without automatic next",[]{freshRun();reachTop(false);topResult("CAMERA_MODULE","PASS");liveWait([]{return M::state==M::RUN_SENSOR_CLEAR_WAIT;});liveTick(5000);assertFault("CONTINUOUS_NEXT_NOT_READY");});
    run("S1 documented beam crossing does not create false next-product fault",[]{freshRun();reachTop();topResult("CAMERA_MODULE","PASS");CHECK(M::state==M::EJECT_OUT);hostInputs[22]=LOW;liveTick(10);hostInputs[22]=HIGH;liveTick(110);nextInput();CHECK(M::nextCycle==1);});
    run("extra product during AUX retained MAIN faults both",[]{freshRun();labelAux();liveWait([]{return M::state==M::RUN_AUX_FINISH_WAIT;});hostInputs[22]=LOW;liveTick(6);assertFault("UNEXPECTED_TOP_REENTRY_DURING_AUX");});
    run("STOP while waiting input clears enable and never auto resumes",[]{freshRun();command("STOP");CHECK(!I::continuous.enabled&&M::state==M::STOPPED);tick(15000);allOff();command("BENCH");command("VERIFYEMPTY");command("RESUME");command("CLEAR");CHECK(M::state==M::IDLE&&!I::continuous.enabled);command("MODE LIVE");command("PING CONTINUOUS01");liveTick(5000);allOff();CHECK(M::state==M::IDLE&&!I::continuous.enabled);});
    run("STOP during retained MAIN and AUX cancels both",[]{freshRun();labelAux();liveWait([]{return M::state==M::RUN_AUX_FINISH_WAIT;});command("STOP");CHECK(!I::continuous.enabled&&M::state==M::STOPPED&&A::stopLatched);tick(16000);allOff();CHECK(I::handoff.phase==I::ABORTED);});
    run("NC ESTOP release alone cannot restore continuous run",[]{freshRun();hostInputs[26]=HIGH;I::update();CHECK(!I::continuous.enabled&&I::estopLatched);allOff();hostInputs[26]=LOW;liveTick(10000);CHECK(I::estopLatched&&!I::continuous.enabled);allOff();command("START");allOff();});
    run("LIVE heartbeat remains mandatory during empty wait",[]{freshRun();M::lastHeartbeat=hostNow;tick(M::LIVE_HEARTBEAT_MS);assertFault("PC_HEARTBEAT_TIMEOUT");});
    run("LIVE heartbeat remains mandatory during AUX finish wait",[]{freshRun();labelAux();liveWait([]{return M::state==M::RUN_AUX_FINISH_WAIT;});M::lastHeartbeat=hostNow;tick(M::LIVE_HEARTBEAT_MS);assertFault("PC_HEARTBEAT_TIMEOUT");});
    run("SIDE no-detection timeout is still bounded",[]{freshRun();reachTop();topResult("MCP3008","PASS");liveWait([]{return M::state==M::SEEK_SIDE;});liveTick(5000);assertFault("SENSOR_TIMEOUT");});
    run("inspection execution error stays FAULT with run disabled",[]{freshRun();reachTop();command("INSPECT_ERROR "+context());assertFault("INSPECTION_EXECUTION_ERROR");CHECK(M::cycle.top==M::NOT_RUN);});
    run("inspection wait timeout is preserved",[]{freshRun();reachTop();M::resultTimeoutMs=200;liveTick(200);assertFault("INSPECTION_TIMEOUT");});
    run("AUX interrupted output cannot release next product",[]{freshRun();labelAux();liveWait([]{return M::state==M::RUN_AUX_FINISH_WAIT;});A::belt.output=0;hostOutputs[6]=0;liveTick();assertFault("AUX_OUTPUT_INTERRUPTED");CHECK(A::auxAuto.needsEmptyConfirmation);});
    run("cancelled AUX cannot use normal sequence-release API",[]{freshRun();labelAux();command("STOP");CHECK(!A::mainAuxReleaseCompletedSequence()&&A::stopLatched&&A::auxAuto.needsEmptyConfirmation);allOff();});
    run("duplicate START and CLEAR cannot erase active context",[]{freshRun();reachTop();const auto passage=M::cycle.id,request=M::cycle.request;command("START");command("CLEAR");command("VERIFYEMPTY");CHECK(M::state==M::WAIT_TOP_RESULT&&M::cycle.id==passage&&M::cycle.request==request&&I::continuous.enabled);});
    run("partial command faults continuous wait and disables run",[]{freshRun();Serial.input+="BAD_PARTIAL";while(Serial.available())I::update();tick(1000);assertFault("PARTIAL_LINE_TIMEOUT");});
    run("counter exhaustion disables automatic repetition",[]{freshRun();reachTop();topResult("CAMERA_MODULE","PASS");M::nextCycle=0xffffffffUL;liveWait([]{return M::state==M::FAULT;});assertFault("ID_COUNTER_EXHAUSTED");});
    run("clock wrap preserves long empty wait and AUX timing",[]{freshRun(0xffffb000UL);liveTick(25000);labelAux();nextInput();CHECK(hostNow<0xffffb000UL&&I::continuous.enabled);});
    run("RUN_STATUS explicit query and stop report use fixed contract",[]{freshRun();command("STATUS");flushLogs();CHECK(Serial.output.find("RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=1 PHASE=WAIT_PRODUCT SESSION=CONTINUOUS01 PASSAGE=0")!=std::string::npos);reachTop();command("STATUS");flushLogs();CHECK(Serial.output.find("ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=CONTINUOUS01 PASSAGE=1")!=std::string::npos);command("STOP");flushLogs();CHECK(Serial.output.find("ENABLED=0 INPUT_ALLOWED=0 PHASE=IDLE SESSION=CONTINUOUS01 PASSAGE=1")!=std::string::npos);});
    std::cout<<"PASS "<<passed<<" continuous Mega groups; host stubs, no COM/hardware/DB access\n";return 0;
  }catch(const std::exception& e){flushLogs();std::cerr<<"FAIL "<<current<<": "<<e.what()<<" after "<<passed<<" groups state="<<M::stateName()<<" link="<<I::phaseName()<<" reason="<<M::lastReason<<"\n"<<Serial.output.substr(Serial.output.size()>5000?Serial.output.size()-5000:0);return 1;}
}
