// Device-free tests: every Connect below uses MemoryChannel, never Win32 COM.
#include "pch.h"
#include "Core/CCommandManager.h"
#include "Communication/CInspectionParser.h"
#include <chrono>
#include <iostream>
#include <condition_variable>
#include <cstring>
#include <stdexcept>
#include <sstream>

static int checks=0;
static void Check(bool ok,const char* name) {
    ++checks;if(!ok)throw std::runtime_error(name);
}
class MemoryChannel final:public ISerialChannel {
public:
    std::mutex mutex;
    std::string input;
    std::vector<std::string> writes;
    bool failOpen=false,failRead=false,failWrite=false,pause=false,reading=false;
    int opened=0,closed=0;
    bool gateRead=false,atGate=false;
    std::condition_variable gate;
    bool Open(const CString&,unsigned,CString& error) override {
        std::lock_guard<std::mutex> l(mutex);++opened;
        if(failOpen){error=L"MOCK_OPEN_FAILED";return false;}return true;
    }
    bool Read(char* b,size_t max,size_t& count,CString& error) override {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        std::unique_lock<std::mutex> l(mutex);reading=true;
        if(gateRead) {
            atGate=true;gate.notify_all();
            gate.wait_for(l,std::chrono::milliseconds(500),[&]{return !gateRead;});
        }
        if(failRead){error=L"MOCK_READ_FAILED";return false;}
        count=pause?0:(std::min)(max,input.size());
        std::memcpy(b,input.data(),count);input.erase(0,count);return true;
    }
    bool Write(const std::string& s,CString& error) override {
        std::lock_guard<std::mutex> l(mutex);
        if(failWrite){error=L"MOCK_WRITE_FAILED";return false;}writes.push_back(s);return true;
    }
    void Close() override {std::lock_guard<std::mutex> l(mutex);++closed;}
    void Feed(const std::string& s){std::lock_guard<std::mutex> l(mutex);input+=s;}
    size_t Writes(){std::lock_guard<std::mutex> l(mutex);return writes.size();}
    std::string Last(){std::lock_guard<std::mutex> l(mutex);return writes.empty()?"":writes.back();}
};
static void Wait(const std::function<bool()>& predicate,const char* name) {
    for(int i=0;i<1000;++i){if(predicate())return;std::this_thread::sleep_for(std::chrono::milliseconds(2));}
    throw std::runtime_error(name);
}
static const char* ready="STATUS STATE=IDLE MODE=BENCH SESSION=BENCH_LOCAL PASSAGE=0 REQUEST=0";
static std::string Status(const char* state,unsigned passage,unsigned request) {
    std::ostringstream s;s<<"STATUS STATE="<<state<<" MODE=BENCH SESSION=UNIT PASSAGE="<<passage<<" REQUEST="<<request;return s.str();
}
static void Apply(CDataManager& data,const std::string& line,ULONGLONG tick=100) {
    data.ApplyMegaMessage(ParseMegaBenchLine(line),data.machine.serialGeneration,tick);
}
// Existing inspection fixtures now explicitly include the external SESSION
// write/echo/STATUS precondition. Full transport negotiation is tested separately.
static void BindFixtureSession(CDataManager& data,const std::string& session,ULONGLONG tick=100) {
    data.ExpectMegaSession(CString(CStringA(session.c_str())));data.machine.sessionWritten=true;
    Apply(data,"SESSION="+session+": use a fresh non-reused session name after reset; same-session counters retained",tick);
    Apply(data,"STATUS STATE=IDLE MODE=BENCH SESSION="+session+" PASSAGE=0 REQUEST=0",tick);
}
static void ProtocolTests() {
    Check(ParseMegaBenchLine(ready).valid,"boot status");
    Check(ParseMegaBenchLine("STATE=IDLE SESSION= PASSAGE=0 MOTOR_PWM=0").valid,"empty boot session");
    Check(ParseMegaBenchLine("INSPECT SESSION=UNIT PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN").valid,"TOP request");
    Check(ParseMegaBenchLine("INSPECT SESSION=UNIT PASSAGE=1 REQUEST=2 VIEW=SIDE_LEFT_RIGHT PRODUCT=MCP3008").valid,"SIDE request");
    for(const auto s:{
        "INSPECT SESSION=UNIT PASSAGE=0 REQUEST=1 VIEW=TOP",
        "INSPECT SESSION=UNIT PASSAGE=-1 REQUEST=1 VIEW=TOP",
        "INSPECT SESSION=UNIT PASSAGE=1 REQUEST=4294967296 VIEW=TOP",
        "INSPECT SESSION=UNIT PASSAGE=1 REQUEST=1 VIEW=LEFT",
        "INSPECT SESSION=UNIT PASSAGE=1 REQUEST=1 VIEW=TOP REQUEST=2",
        "INSPECT SESSION=bad PASSAGE=1 REQUEST=1 VIEW=TOP",
        "STATUS STATE=IDLE MODE=BENCH SESSION=X PASSAGE=oops REQUEST=0",
        "SENSOR=TOP LOW=2","MAIN_PWM=256","HALT PHYSICAL_STOP=UNMEASURED"
    })Check(!ParseMegaBenchLine(s).valid,"bad protocol");
    Check(ParseMegaBenchLine("FUTURE_DIAGNOSTIC x=1").kind==MegaMessageKind::Other,"unknown preserved");
    Check(!ParseMegaBenchLine(std::string("STATE=IDLE\0",11)).valid,"NUL rejected");
    Check(!ParseMegaBenchLine(std::string(2049,'a')).valid,"protocol bounded");
    CJsonLinesFramer framer(8);
    Check(framer.Append("STA",3).lines.empty(),"partial line");
    const auto f=framer.Append("TUS\r\nHELP\n",10);
    Check(f.lines.size()==2 && f.lines[0]=="STATUS" && f.lines[1]=="HELP","CRLF and multiple");
    Check(framer.Append("123456789\nOK\n",13).lines==std::vector<std::string>{"OK"},"oversize recovery");
    framer.Append("PART",4);framer.Reset();Check(framer.BufferedBytes()==0,"framer reset");
}
static void RequestTests() {
    CDataManager d;d.SetSerialLink(true,7);
    Check(d.machine.connected&&!d.machine.fresh,"open is not fresh");
    BindFixtureSession(d,"UNIT");
    Apply(d,Status("WAIT_TOP_RESULT",1,1));
    Apply(d,"INSPECT SESSION=UNIT PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN");
    Check(d.machine.requestContext.valid && d.machine.requestContext.connection==7,"context accepted");
    const auto original=d.machine.requestContext;
    Apply(d,"INSPECT SESSION=UNIT PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN");
    Check(d.machine.lastInspectionRequest==1 && d.machine.requestContext.request==original.request,"duplicate no new request");
    Apply(d,"INSPECT SESSION=OLD PASSAGE=1 REQUEST=2 VIEW=TOP PRODUCT=UNKNOWN");
    Check(d.machine.requestContext.session=="UNIT","wrong session ignored");
    Apply(d,"INSPECT SESSION=UNIT PASSAGE=2 REQUEST=2 VIEW=TOP PRODUCT=UNKNOWN");
    Check(d.machine.mcuPassage==1,"wrong passage ignored");
    Apply(d,"STATE=SEEK_SIDE SESSION=UNIT PASSAGE=1 MOTOR_PWM=128");
    Check(!d.machine.requestContext.valid,"request invalidated after leave wait");
    Apply(d,Status("WAIT_SIDE_RESULT",1,2));
    Apply(d,"INSPECT SESSION=UNIT PASSAGE=1 REQUEST=2 VIEW=SIDE_LEFT_RIGHT PRODUCT=MCP3008");
    Check(d.machine.requestContext.valid && d.machine.requestContext.view=="SIDE_LEFT_RIGHT","side accepted");
    Apply(d,"SENSOR=TOP LOW=1 EDGE_MS=100 CONFIRMED_MS=105");
    Apply(d,"SENSOR=SIDE LOW=0 EDGE_MS=100 CONFIRMED_MS=105");
    Check(d.machine.topIr && !d.machine.sideIr,"separate sensor snapshots");
    Apply(d,"TOP_LOW=0 TOP_CLEAR=1 SIDE_LOW=1 SIDE_CLEAR=0 PHYSICAL_EXIT=UNVERIFIED");
    Check(!d.machine.topIr && d.machine.sideIr,"status sensor snapshot without a fresh edge");
    Apply(d,"TOP_LOW=7 SIDE_LOW=0");
    Check(d.machine.sideIr,"invalid sensor snapshot ignored");
    Check(d.machine.mode==L"BENCH" && d.machine.subConveyor==L"UNKNOWN","no fabricated mode or aux state");
    d.ExpireSerialStatus(3101);Check(!d.machine.fresh && !d.machine.requestContext.valid,"stale invalidates request");
    Apply(d,Status("WAIT_TOP_RESULT",2,3),4000);
    d.ApplyMegaMessage(ParseMegaBenchLine("STATE=RUNNING SESSION=OLD PASSAGE=99 MOTOR_PWM=128"),6,4001);
    Check(d.machine.mcuPassage==2,"old connection ignored");
    Apply(d,"MAIN_SORTING_TEST v1.4 | help/boot",4002);
    Check(!d.machine.fresh && !d.machine.requestContext.valid && d.machine.mcuSession.IsEmpty(),"boot invalidation");
    d.SetSerialLink(false,8);Check(!d.machine.connected && d.machine.mainConveyor==L"UNKNOWN","disconnect is not physical stop");
}
static void StopAndSimulationTests() {
    CDataManager d;d.SetSerialLink(true,9);CCommandManager c(d);
    std::vector<CString> sent;c.SetSerialSender([&](const CString& s){sent.push_back(s);return true;});
    Check(c.Submit(L"STATUS") && c.IsPending(),"query pending before fresh status");
    Check(!c.Submit(L"HELP"),"ordinary waits");
    Check(d.CanRequestStop() && c.Submit(L"AUTO_STOP"),"STOP preempts pending without fresh state");
    Check(sent.back()==L"!" && d.machine.stopRequested && !d.machine.requestContext.valid,"stop queue and invalidation");
    c.ObserveSerialEvent({SerialEvent::Kind::Line,9,1,"HALT REASON=USER_BANG REQUEST_INVALIDATED=1 PHYSICAL_STOP=UNMEASURED"});
    Check(c.IsPending(),"pre-write HALT not completion");
    c.ObserveSerialEvent({SerialEvent::Kind::Written,9,2,"STATUS"});
    Check(c.Last().command==L"!" && c.IsPending(),"old write cannot replace stop command");
    c.ObserveSerialEvent({SerialEvent::Kind::Written,8,3,"!"});
    Check(!d.machine.stopWritten,"old generation write ignored");
    c.ObserveSerialEvent({SerialEvent::Kind::Written,9,4,"!"});
    Check(d.machine.stopWritten && c.Last().phase==L"WRITTEN","OS stop write is not MCU ACK");
    const std::string halt="HALT REASON=USER_BANG REQUEST_INVALIDATED=1 PHYSICAL_STOP=UNMEASURED";
    Apply(d,"STATE=STOPPED SESSION=UNIT PASSAGE=1 MOTOR_PWM=0");
    Apply(d,halt);c.ObserveSerialEvent({SerialEvent::Kind::Line,9,5,halt});
    Check(!c.IsPending() && c.Last().phase==L"HALT_REPORTED" && d.machine.state==L"STOPPED","HALT observation");
    Apply(d,"STATE=MOVE_SERVO2 SESSION=UNIT PASSAGE=1 MOTOR_PWM=128");
    Apply(d,"MAIN_PWM=128 PWM_SETTING=128");
    Apply(d,Status("WAIT_TOP_RESULT",1,2));
    Apply(d,"INSPECT SESSION=UNIT PASSAGE=1 REQUEST=2 VIEW=TOP PRODUCT=UNKNOWN");
    c.Tick(GetTickCount64()+5000);
    Check(d.machine.state==L"STOPPED" && d.machine.mainConveyor==L"STOP" && !d.machine.requestContext.valid,"late reports cannot undo stop");
    Check(d.machine.reportedMcuState==L"WAIT_TOP_RESULT","raw reports retained separately");
    Check(!c.Submit(L"AUTO_START") && !c.Submit(L"MAIN_RUN") && !c.Submit(L"TOP_RESULT"),"movement and results unsupported");
    Check(sent.size()==2,"unsupported commands never dispatched");
    Check(c.Submit(L"AUTO_STOP"),"stop repeat allowed");
    c.Tick(GetTickCount64()+4000);
    Check(c.Last().phase==L"OUTCOME_UNKNOWN" && d.machine.stopRequested,"timeout no simulated ACK or release");
    d.SetSerialLink(false,10);Check(!d.CanRequestStop()&&!c.Submit(L"AUTO_STOP"),"no false send disconnected");
    d.SetSerialLink(true,11);Check(d.machine.stopRequested && !d.machine.fresh,"reconnect no restart or stop release");
    CDataManager fault;fault.SetSerialLink(true,12);
    Apply(fault,"STATE=FAULT SESSION=UNIT PASSAGE=1 MOTOR_PWM=0");
    CCommandManager stopFault(fault);stopFault.SetSerialSender([](const CString&){return true;});
    Check(stopFault.Submit(L"AUTO_STOP") && fault.machine.state==L"FAULT","STOP in FAULT preserves fault");
    stopFault.ObserveSerialEvent({SerialEvent::Kind::Written,12,1,"!"});
    Apply(fault,"STATE=STOPPED SESSION=UNIT PASSAGE=1 MOTOR_PWM=0");
    Apply(fault,halt);Check(fault.machine.state==L"FAULT","HALT not recovery");
    CDataManager demo(true);CCommandManager sim(demo);
    demo.machine.mode=L"AUTO";demo.machine.state=L"STOPPED";
    demo.machine.mainConveyor=demo.machine.subConveyor=L"STOP";
    demo.machine.connected=demo.machine.fresh=true;demo.job.active=true;
    Check(sim.Submit(L"AUTO_START"),"existing demo start");
    Check(sim.Submit(L"AUTO_STOP"),"demo STOP preempts");
    const auto now=GetTickCount64();sim.Tick(now+401);sim.Tick(now+901);
    Check(demo.machine.state==L"STOPPED" && demo.machine.mainConveyor==L"STOP","old demo start never applied");
}
static void TransportTests() {
    auto channel=std::make_unique<MemoryChannel>();auto* memory=channel.get();CSerialManager serial(std::move(channel));
    Check(memory->opened==0 && !serial.IsConnected(),"no auto open");
    Check(serial.Connect(L"MEMORY",115200),"mock open only");
    const auto generation=serial.Generation();
    Check(!serial.SendLine(L"START") && !serial.SendLine(L"STATUS\nSTART"),"transport whitelist");
    Check(serial.SendLine(L"STATUS"),"query enqueue");
    Wait([&]{return memory->Writes()>=1;},"mock query write");
    Check(memory->Last()=="STATUS\n","query bytes");
    memory->Feed("STAT");
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    auto events=serial.DrainEvents();
    Check(events.size()==1 && events[0].kind==SerialEvent::Kind::Written,"partial input not emitted");
    memory->Feed("US STATE=IDLE MODE=BENCH SESSION=UNIT PASSAGE=0 REQUEST=0\r\nSENSOR=SIDE LOW=1 EDGE_MS=1 CONFIRMED_MS=2\n");
    std::vector<SerialEvent> lines;
    Wait([&]{auto e=serial.DrainEvents();lines.insert(lines.end(),e.begin(),e.end());return lines.size()>=2;},"mock receive");
    Check(lines[0].generation==generation && ParseMegaBenchLine(lines[0].text).kind==MegaMessageKind::Status,"worker-framer-protocol");
    Check(ParseMegaBenchLine(lines[1].text).kind==MegaMessageKind::Sensor,"multi-line receive");
    // Queue under the writer mutex via repeated calls; STOP clears unsent queries.
    Check(serial.SendPriorityStop(),"priority stop accepted");
    Wait([&]{return memory->Last()=="!\n";},"mock stop write");
    Check(serial.IsConnected(),"stop does not close channel");
    serial.Disconnect();Check(!serial.IsConnected() && serial.DrainEvents().empty(),"join and clear");
    Check(serial.Connect(L"MEMORY",115200) && serial.Generation()!=generation,"new connection generation");
    {std::lock_guard<std::mutex> l(memory->mutex);memory->failRead=true;}
    Wait([&]{return !serial.IsConnected();},"read failure");
    Check(!serial.LastError().IsEmpty(),"I/O error retained");
    serial.Disconnect();
    auto bad=std::make_unique<MemoryChannel>();bad->failOpen=true;
    CSerialManager failed(std::move(bad));Check(!failed.Connect(L"MEMORY",115200) && !failed.IsConnected(),"open failure");
    auto queued=std::make_unique<MemoryChannel>();auto* q=queued.get();q->gateRead=true;
    CSerialManager priority(std::move(queued));Check(priority.Connect(L"MEMORY",115200),"priority mock open");
    Wait([&]{std::lock_guard<std::mutex> l(q->mutex);return q->atGate;},"writer parked before queued commands");
    Check(priority.SendLine(L"STATUS") && priority.SendLine(L"HELP"),"two ordinary queries queued");
    Check(priority.SendPriorityStop(),"stop queued ahead of queries");
    {std::lock_guard<std::mutex> l(q->mutex);q->gateRead=false;q->gate.notify_all();}
    Wait([&]{return q->Writes()>=1;},"priority write");
    Check(q->Writes()==1 && q->Last()=="!\n","only STOP written; unsent ordinary commands canceled");
    priority.Disconnect();
    auto overflow=std::make_unique<MemoryChannel>();auto* o=overflow.get();
    CSerialManager bounded(std::move(overflow));Check(bounded.Connect(L"MEMORY",115200),"overflow mock open");
    o->Feed(std::string(9000,'x')+"\n");
    Wait([&]{return !bounded.IsConnected();},"oversize transport failure");
    Check(bounded.FramingErrorCount()>0,"framing loss invalidates link");
    auto writer=std::make_unique<MemoryChannel>();writer->failWrite=true;
    CSerialManager writeFailure(std::move(writer));Check(writeFailure.Connect(L"MEMORY",115200),"write mock open");
    Check(writeFailure.SendPriorityStop(),"write failure queued");Wait([&]{return !writeFailure.IsConnected();},"write failure");
    Check(!writeFailure.LastError().IsEmpty(),"write failure not success");
}
static void WholeConnectionTests() {
    auto channel=std::make_unique<MemoryChannel>();auto* memory=channel.get();
    CSerialManager serial(std::move(channel));CDataManager data;CCommandManager commands(data);
    Check(serial.Connect(L"MEMORY",115200),"full chain mock connect");
    const auto generation=serial.Generation();data.SetSerialLink(true,generation);
    BindFixtureSession(data,"UNIT",GetTickCount64());
    commands.SetSerialSender([&](const CString& line){return serial.SendLine(line);});
    auto pump=[&] {
        for(const auto& event:serial.DrainEvents()) {
            if(event.kind==SerialEvent::Kind::Line)
                data.ApplyMegaMessage(ParseMegaBenchLine(event.text),event.generation,GetTickCount64());
            commands.ObserveSerialEvent(event);
        }
    };
    Check(commands.Submit(L"STATUS"),"full chain query");
    Wait([&]{pump();return commands.Last().phase==L"WRITTEN";},"full query written");
    memory->Feed(Status("WAIT_TOP_RESULT",1,1)+"\nINSPECT SESSION=UNIT PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN\n");
    Wait([&]{pump();return data.machine.requestContext.valid;},"full INSPECT reception");
    Check(!commands.IsPending() && data.machine.requestContext.request==1,"full request correlation without AI");
    Check(commands.Submit(L"STATUS") && commands.Submit(L"AUTO_STOP"),"full chain STOP preempts query");
    Wait([&]{pump();return data.machine.stopWritten;},"full STOP written");
    memory->Feed("STATE=STOPPED SESSION=UNIT PASSAGE=1 MOTOR_PWM=0\nHALT REASON=USER_BANG REQUEST_INVALIDATED=1 PHYSICAL_STOP=UNMEASURED\n");
    Wait([&]{pump();return commands.Last().phase==L"HALT_REPORTED";},"full HALT");
    memory->Feed("STATE=MOVE_SERVO2 SESSION=UNIT PASSAGE=1 MOTOR_PWM=128\n");
    Wait([&]{pump();return data.machine.reportedMcuState==L"MOVE_SERVO2";},"full late report");
    Check(data.machine.state==L"STOPPED" && !data.machine.requestContext.valid,"full STOP latch retained");
    Check(memory->Last()=="!\n","no AI results or restart sent");
}
static void ApiRegressionTests() {
    const wchar_t* fixtures[]={
        LR"JSON({"data_source":"DATABASE","inspection_id":"passage:1","passage_id":1,"component_type":"MCP3008","execution_status":"COMPLETED","final_judgment":"DEFECT","cameras":[{"camera_role":"TOP","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"LEFT","status":"DEFECT","missing_pin_numbers":[3,6],"defect_codes":["MCP_PIN_MISSING"],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"RIGHT","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null}]})JSON",
        LR"JSON({"data_source":"DEMO","inspection_id":"demo:pass","passage_id":null,"component_type":"MCP3008","execution_status":"COMPLETED","final_judgment":"PASS","cameras":[{"camera_role":"TOP","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"LEFT","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"RIGHT","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null}]})JSON",
        LR"JSON({"data_source":"DEMO","inspection_id":"demo:defect","passage_id":null,"component_type":"MCP3008","execution_status":"COMPLETED","final_judgment":"DEFECT","cameras":[{"camera_role":"TOP","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"LEFT","status":"DEFECT","missing_pin_numbers":[3,6],"defect_codes":["MCP_PIN_MISSING"],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"RIGHT","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null}]})JSON",
        LR"JSON({"data_source":"DEMO","inspection_id":"demo:hold","passage_id":null,"component_type":"MCP3008","execution_status":"COMPLETED","final_judgment":"HOLD","cameras":[{"camera_role":"TOP","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"LEFT","status":"HOLD","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":"test"},{"camera_role":"RIGHT","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null}]})JSON",
        LR"JSON({"data_source":"DEMO","inspection_id":"demo:pending","passage_id":null,"component_type":"MCP3008","execution_status":"PENDING","final_judgment":null,"cameras":[{"camera_role":"TOP","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"LEFT","status":"PENDING","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"RIGHT","status":"PENDING","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null}]})JSON",
        LR"JSON({"data_source":"DEMO","inspection_id":"demo:error","passage_id":null,"component_type":"MCP3008","execution_status":"FAULT","final_judgment":null,"cameras":[{"camera_role":"TOP","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"LEFT","status":"ERROR","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":"test"},{"camera_role":"RIGHT","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null}]})JSON",
        LR"JSON({"data_source":"DEMO","inspection_id":"demo:module","passage_id":null,"component_type":"CAMERA_MODULE","execution_status":"COMPLETED","final_judgment":"PASS","cameras":[{"camera_role":"TOP","status":"PASS","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"LEFT","status":"NOT_REQUIRED","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null},{"camera_role":"RIGHT","status":"NOT_REQUIRED","missing_pin_numbers":[],"defect_codes":[],"image_url":null,"inspected_at":"2026-10-20T01:40:01+00:00","reason":null}]})JSON"
    };
    for(const auto* fixture:fixtures) {
        CString error;ApiInspectionSnapshot snapshot;
        Check(ParseInspectionJson(fixture,snapshot,error),"existing API fixture parser");
    }
}

int wmain() {
    try {
        ProtocolTests();RequestTests();StopAndSimulationTests();TransportTests();WholeConnectionTests();ApiRegressionTests();
        std::cout<<"PASS "<<checks<<" device-free checks; memory channels only (no device Connect)\n";return 0;
    } catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<"\n";return 1;}
}
