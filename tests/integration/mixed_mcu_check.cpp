// Read-only include of the actual v0.3 and its existing device stubs.
// The runner supplies firmware_fixture.h in the ignored build directory.
#define main inheritedOriginalTests
#include "firmware_fixture.h"
#undef main
#include <fstream>
static uint32_t pingAt=0;
static void step(uint32_t count=1){
    while(count--){tick();if(M::liveMode&&M::elapsedMs(hostNow,pingAt)>=500){command("PING F02_CASE");pingAt=hostNow;}}
}
static void until(const std::function<bool()>& predicate,uint32_t limit=40000){
    while(limit--&&!predicate())step();
    if(!predicate())throw std::runtime_error(std::string("MCU wait ")+M::stateName()+" / "+M::lastReason);
}
static void prepare(){
    reset(); // Archived fixture deliberately clears these integration defaults.
    I::transferMs[0]=MainAuxSettings::TRANSFER_TOP_MS;I::transferMs[1]=MainAuxSettings::TRANSFER_SIDE_MS;
    I::mapping[0]=MainAuxSettings::LABEL_DESTINATION;I::mapping[1]=MainAuxSettings::PIN_DESTINATION;I::mapping[2]=MainAuxSettings::LENS_DESTINATION;
    homes();command("SESSION F02_CASE");command("MODE LIVE");command("PING F02_CASE");pingAt=hostNow;
}
static void topWait(){
    command("START");until([]{return M::state==M::SEEK_TOP;});
    hostInputs[22]=LOW;until([]{return M::state==M::WAIT_TOP_RESULT;});
    hostInputs[22]=HIGH;step(110);
}
static void sideWait(){
    until([]{return M::state==M::SEEK_SIDE;});hostInputs[24]=LOW;
    until([]{return M::state==M::WAIT_SIDE_RESULT;});hostInputs[24]=HIGH;step(110);
}
static void result(bool side,const std::string& value){
    command(std::string(side?"SIDE_RESULT ":"TOP_RESULT ")+"F02_CASE "+std::to_string(M::cycle.id)+" "+std::to_string(M::cycle.request)+" "+value);
}
static void auxiliary(){until([]{return A::auxApi.phase==A::API_RUNNING;});CHECK(M::cycle.route!=M::CAMERA_OK&&M::cycle.route!=M::MCP_OK);}
int main(int argc,char** argv){
    unsigned cases=0;
    try{
        CHECK(argc==2);std::ifstream input(argv[1]);CHECK(input.good());prepare();
        for(unsigned passage=1;passage<=4;++passage){
            const bool camera=passage%2==1;topWait();CHECK(M::cycle.id==passage);
            std::string wire;CHECK(bool(std::getline(input,wire)));command(wire);
            CHECK(!M::cycle.simulated); // Commands came from actual PC ONNX/OpenCV output.
            if(camera){CHECK(M::state==M::EJECT_OUT&&M::ejectAxis==0);}
            else{sideWait();CHECK(bool(std::getline(input,wire)));command(wire);CHECK(M::cycle.route==M::MCP_OK);}
            until([]{return M::state==M::WAIT_CLEAR;});allOff();
            CHECK(M::cycle.route==(camera?M::CAMERA_OK:M::MCP_OK));CHECK(M::ejectAxis==(camera?0:1));
            CHECK(M::homeReady(0)&&M::homeReady(1));checkNoAuxOutput();
            const auto old=wire;command("CLEAR");CHECK(M::state==M::IDLE);command(old);CHECK(M::state==M::IDLE);
            ++cases;std::cout<<"PASS real-v0.3 simulated passage "<<passage<<" "<<(camera?"CAMERA/S1":"MCP/SIDE/S2")<<"\n";
        }
        prepare();topWait();result(false,"CAMERA_MODULE DEFECT");auxiliary();CHECK(M::cycle.route==M::LENS_ROUTE&&M::cycle.defects==4);++cases;
        prepare();topWait();result(false,"MCP3008 DEFECT");sideWait();result(true,"PASS PASS");auxiliary();CHECK(M::cycle.route==M::LABEL_ROUTE&&M::cycle.defects==1);++cases;
        prepare();topWait();result(false,"MCP3008 PASS");sideWait();result(true,"DEFECT PASS");auxiliary();CHECK(M::cycle.route==M::PIN_ROUTE&&M::cycle.defects==2);++cases;
        prepare();topWait();result(false,"MCP3008 DEFECT");sideWait();result(true,"DEFECT PASS");auxiliary();CHECK(M::cycle.route==M::LABEL_ROUTE&&M::cycle.defects==3);++cases;
        prepare();topWait();result(false,"MCP3008 DEFECT");sideWait();result(true,"HOLD PASS");auxiliary();CHECK(M::cycle.route==M::LABEL_ROUTE&&M::cycle.left==M::HOLD);++cases;
        prepare();topWait();result(false,"UNKNOWN HOLD");auxiliary();CHECK(M::cycle.route==M::HOLD_ROUTE&&M::cycle.product==M::UNKNOWN_PRODUCT);++cases;
        prepare();topWait();result(false,"MCP3008 PASS");sideWait();result(true,"HOLD HOLD");auxiliary();CHECK(M::cycle.route==M::HOLD_ROUTE);++cases;
        prepare();topWait();command("INSPECT_ERROR F02_CASE "+std::to_string(M::cycle.id)+" "+std::to_string(M::cycle.request));CHECK(M::state==M::FAULT);allOff();++cases;
        prepare();topWait();result(false,"CAMERA_MODULE PASS");command("!");CHECK(M::state==M::STOPPED&&!M::axes[0].moving);allOff();const auto position=M::axes[0].output;step(2000);CHECK(M::axes[0].output==position);++cases;
        std::cout<<"PASS "<<cases<<" real-v0.3 host scenarios; simulated sensors/motors/servos only; no upload or hardware\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL MCU after "<<cases<<": "<<e.what()<<"\n";return 1;}
}
