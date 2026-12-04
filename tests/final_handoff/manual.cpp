// Real firmware dispatch/control, with host-only Arduino/Servo stubs.
#define main archived_integration_main
#include "../integration/main_aux_sorting/test.cpp"
#undef main
void manualFresh(){reset();command("SESSION MANUAL_CASE");command("PING MANUAL_CASE");}
void request(unsigned token,const std::string& payload){command("MANUAL MANUAL_CASE "+std::to_string(token)+" "+payload);}
void keepTick(uint32_t ms){for(uint32_t n=0;n<ms;++n){if(n%1000==0)command("PING MANUAL_CASE");tick();}}
int main(){int passed=0;const char* current="";
auto run=[&](const char* name,const std::function<void()>& f){current=name;f();++passed;std::cout<<"PASS "<<name<<"\n";};
try{
run("boot never attaches or drives",[]{reset();CHECK(!I::manual.active&&!M::motorOutput&&A::beltIdle());CHECK(!M::axes[0].servo.attached()&&!M::axes[1].servo.attached()&&!A::guide.servo.attached());});
run("unbound and missing ping rejected",[]{reset();request(1,"MAIN 128 300");allOff();command("SESSION MANUAL_CASE");request(1,"MAIN 128 300");allOff();CHECK(!I::manual.active);});
run("main jog preserves automatic PWM and all times",[]{manualFresh();const auto pwm=M::pwm;const auto t0=M::timings[0],t1=M::timings[1],t2=M::timings[2];request(1,"MAIN 96 300");CHECK(M::motorOutput==96&&I::manual.active);keepTick(299);CHECK(M::motorOutput==96);tick();CHECK(!I::manual.active&&M::state==M::IDLE);allOff();CHECK(M::pwm==pwm&&M::timings[0]==t0&&M::timings[1]==t1&&M::timings[2]==t2);});
run("main restart gap timed from actual output",[]{manualFresh();request(1,"MAIN 128 10");tick(10);request(2,"MAIN 128 100");CHECK(M::state==M::CAL_RESTART_WAIT&&!M::motorOutput);keepTick(999);CHECK(!M::motorOutput);tick();CHECK(M::motorOutput==128);tick(99);CHECK(M::motorOutput==128);tick();CHECK(!I::manual.active);});
run("aux forward finite run",[]{manualFresh();request(1,"AUX 128 300");CHECK(A::belt.output==128);tick(299);CHECK(A::belt.output==128);tick();allOff();CHECK(!I::manual.active&&A::auxIsReady());});
run("aux reverse preserves original output off gap",[]{manualFresh();request(1,"AUX 128 10");tick(10);request(2,"AUX -128 100");CHECK(A::belt.pending==-128&&!A::belt.output);keepTick(1000);CHECK(A::belt.output==-128);tick(100);allOff();CHECK(!I::manual.active);});
run("servo1 target only preserves HOME EJECT SPEED",[]{manualFresh();const int home=M::axes[0].home,eject=M::axes[0].eject;const auto speed=M::axes[0].speed;request(1,"SERVO 1 170");tick();CHECK(M::axes[0].target==170000&&!I::manual.active);CHECK(M::axes[0].home==home&&M::axes[0].eject==eject&&M::axes[0].speed==speed);});
run("servo2 and fractional ramp finish",[]{manualFresh();request(1,"SERVO 2 0");tick();request(2,"SERVO 2 180");keepTick(1000);CHECK(!I::manual.active&&M::axes[1].output==180000);allOff();});
run("guide target preserves route presets and auto PWM time",[]{manualFresh();const auto left=A::positions[1],right=A::positions[2];const auto pwm=A::auxAuto.pwm;const auto ms=A::auxAuto.runMs;request(1,"SERVO 3 5");tick();request(2,"SERVO 3 60");keepTick(1100);CHECK(A::guide.output==60000&&!I::manual.active);CHECK(A::positions[1]==left&&A::positions[2]==right&&A::auxAuto.pwm==pwm&&A::auxAuto.runMs==ms);allOff();});
run("duplicate token cannot restart old motion",[]{manualFresh();request(1,"MAIN 128 10");tick(10);request(1,"MAIN 128 300");CHECK(!I::manual.active);allOff();});
run("busy prevents reverse or START or configuration",[]{manualFresh();request(1,"AUX 128 300");request(2,"AUX -128 300");command("START");command("SET_MOVE2 1");CHECK(A::belt.output==128&&M::timings[2]==2500&&M::state==M::IDLE);tick(300);allOff();});
run("wrong session rejected",[]{manualFresh();command("MANUAL FOREIGN 1 MAIN 128 300");CHECK(!I::manual.active);allOff();});
run("LIVE forbids manual",[]{manualFresh();command("MODE LIVE");request(1,"MAIN 128 300");CHECK(!I::manual.active);allOff();});
run("outstanding product forbids manual",[]{manualFresh();M::cycle.id=1;request(1,"SERVO 1 0");CHECK(!M::axes[0].servo.attached());allOff();});
run("bounds rejected without actuator output",[]{for(const auto* p:{"MAIN 0 1","MAIN 193 1","MAIN 128 0","MAIN 128 5001","AUX -193 300","SERVO 0 90","SERVO 4 90","SERVO 1 181","SERVO 1 -1","MAIN 128 1 EXTRA"}){manualFresh();request(1,p);CHECK(!I::manual.active&&!M::axes[0].servo.attached());allOff();}});
run("custom axis range retained",[]{manualFresh();M::axes[0].minAngle=30;M::axes[0].maxAngle=150;request(1,"SERVO 1 0");CHECK(!M::axes[0].servo.attached());});
run("STOP cancels main and does not restart",[]{manualFresh();request(1,"MAIN 128 5000");command("STOP");CHECK(!I::manual.active&&M::state==M::STOPPED&&A::stopLatched);keepTick(6000);allOff();request(2,"MAIN 128 1");allOff();});
run("bang cancels queued reverse",[]{manualFresh();request(1,"AUX 128 10");tick(10);request(2,"AUX -128 100");CHECK(A::belt.pending);Serial.input+="!\n";I::update();keepTick(1200);allOff();CHECK(!I::manual.active);});
run("main communication loss stops at MCU watchdog",[]{manualFresh();request(1,"MAIN 128 5000");tick(2500);allOff();CHECK(M::state==M::FAULT&&!I::manual.active&&std::string(M::lastReason)=="MANUAL_HEARTBEAT_TIMEOUT");});
run("aux communication loss stops at MCU watchdog",[]{manualFresh();request(1,"AUX -128 5000");tick(2500);allOff();CHECK(M::state==M::FAULT&&!I::manual.active);});
run("servo communication loss freezes remaining guide ramp",[]{manualFresh();request(1,"SERVO 3 0");tick();request(2,"SERVO 3 180");tick(2500);CHECK(M::state==M::FAULT&&!A::guide.moving&&!I::manual.active);const auto output=A::guide.output;keepTick(2000);CHECK(A::guide.output==output);});
run("status exposes version and unmeasured command completion",[]{manualFresh();request(1,"SERVO 1 180");tick(10);command("STATUS");tick(100);CHECK(Serial.output.find("MANUAL_ACK SESSION=MANUAL_CASE TOKEN=1")!=std::string::npos);CHECK(Serial.output.find("MANUAL_DONE SESSION=MANUAL_CASE TOKEN=1")!=std::string::npos);CHECK(Serial.output.find("MANUAL_STATUS V=1")!=std::string::npos);});
std::cout<<"PASS "<<passed<<" manual MCU groups; no physical devices\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<current<<": "<<e.what()<<"\n";return 1;}}
