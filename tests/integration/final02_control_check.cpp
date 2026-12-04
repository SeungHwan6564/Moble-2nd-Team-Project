// MCU v0.3 wire fixtures only. No COM, camera, or device output is opened.
#define wmain BaseMemoryChecks
#include "mfc_mega_serial_check.cpp"
#undef wmain
#include "work_fixture.h"

struct ControlFixture {
    CDataManager data;
    MemoryChannel* memory;
    CSerialManager serial;
    CCommandManager commands;
    std::string session="F02_CASE";
    unsigned expectedReports=0, receivedReports=0;
    ControlFixture():memory(new MemoryChannel),serial(std::unique_ptr<ISerialChannel>(memory)),commands(data) {
        Check(serial.Connect(L"MEMORY",115200),"control memory connect");
        data.SetSerialLink(true,serial.Generation());
        commands.SetSerialSender([this](const CString& line){return serial.SendLine(line);});
        commands.SetRecoveryHandler([this](std::uint64_t g){return serial.AcknowledgeRecovered(g);});
    }
    ~ControlFixture(){commands.SetSerialSender({});commands.SetRecoveryHandler({});serial.Disconnect();}
    void Pump() {
        for(const auto& e:serial.DrainEvents()) {
            if(e.kind==SerialEvent::Kind::Line) {
                data.ApplyMegaMessage(ParseMegaBenchLine(e.text),e.generation,GetTickCount64());
                if(e.text.rfind("CLEAR_MS=",0)==0)++receivedReports;
            }
            commands.ObserveSerialEvent(e);
        }
    }
    void Feed(const std::string& s){memory->Feed(s+"\n");}
    void Until(const std::function<bool()>& f,const char* name){Wait([&]{Pump();return f();},name);}
    bool Wrote(const std::string& s){std::lock_guard<std::mutex> l(memory->mutex);return std::find(memory->writes.begin(),memory->writes.end(),s+"\n")!=memory->writes.end();}
    size_t Count(const std::string& s){std::lock_guard<std::mutex> l(memory->mutex);return std::count(memory->writes.begin(),memory->writes.end(),s+"\n");}
    void Written(){Until([&]{return commands.Last().phase==L"WRITTEN";},"control command OS write");}
    void Done(){Until([&]{return !commands.IsPending();},"control command report");Check(commands.Last().phase==L"REPORT_RECEIVED","control completion not reported");}
    void Report(const std::string& state="IDLE",const std::string& mode="BENCH",bool h1=true,bool h2=true,
                unsigned phase=0,bool readyFlag=true,bool latch=false,const std::string& link="NONE",
                unsigned passage=0,unsigned request=0,const std::string& id="") {
        const auto name=id.empty()?session:id;
        ++expectedReports;
        Feed("LINK_STATUS PHASE="+link+" ORIGIN=UNKNOWN PASSAGE="+std::to_string(passage)+" INPUT_ALLOWED=0");
        Feed("LINK_AUX PHASE="+std::to_string(phase)+" READY="+(readyFlag?"1":"0")+" PREPARED=0 DONE=0 PWM=0 PENDING=0 STOP_LATCH="+(latch?"1":"0"));
        Feed("STATUS STATE="+state+" MODE="+mode+" SESSION="+name+" PASSAGE="+std::to_string(passage)+" REQUEST="+std::to_string(request));
        Feed("MAIN_PWM=0 PWM_SETTING=128 INPUT_ALLOWED=0 REASON=FIXTURE LOG_DROPPED=0");
        Feed("SET_TOP=670 ms");Feed("SET_SIDE=900 ms");Feed("SET_MOVE2=2500 ms");
        Feed("S1 PIN=12 SIGNAL=1 KNOWN=1 TARGET_CMD=180 OUTPUT_CMD=180 MOVING=0");
        Feed(std::string("S1 HOME=180 EJECT=0 RANGE=0..180 SPEED_CMD_DPS=220 HOME_READY=")+(h1?"1":"0"));
        Feed("S2 PIN=13 SIGNAL=1 KNOWN=1 TARGET_CMD=0 OUTPUT_CMD=0 MOVING=0");
        Feed(std::string("S2 HOME=0 EJECT=180 RANGE=0..180 SPEED_CMD_DPS=220 HOME_READY=")+(h2?"1":"0"));
        Feed("TOP_LOW=0 TOP_CLEAR=1 SIDE_LOW=0 SIDE_CLEAR=1 PHYSICAL_EXIT=UNVERIFIED");
        Feed("CLEAR_MS=100 TOP_FILTERED_LOW=0 TOP_HIGH_MS=1000 SIDE_FILTERED_LOW=0 SIDE_HIGH_MS=1000");
    }
    void Prepared(){Until([&]{return receivedReports>=expectedReports&&data.machine.preparationComplete;},"full preparation report");}
    void Bind(bool h1=true,bool h2=true){
        Report("IDLE","BENCH",h1,h2,0,true,false,"NONE",0,0,"BENCH_LOCAL");Prepared();
        Check(!commands.CanSubmit(L"AUTO_START"),"unbound START enabled");
        Check(commands.Submit(L"SESSION",CString(CStringA(session.c_str()))),"session request");Written();
        Feed("SESSION="+session+": use a fresh non-reused session name after reset; same-session counters retained");
        Until([&]{return data.machine.sessionEcho;},"session echo");
        Check(!data.machine.externalSessionConfirmed,"echo alone confirmed session");
        Report("IDLE","BENCH",h1,h2);Done();
        Check(data.machine.externalSessionConfirmed,"session/STATUS match missing");
    }
    void Live(){
        Check(commands.Submit(L"SET_MODE",L"LIVE"),"MODE LIVE request");Written();Feed("MODE=LIVE");Report("IDLE","LIVE");Done();
        commands.Tick(GetTickCount64());Until([&]{return Wrote("PING "+session);},"initial live PING");
        Feed("PONG SESSION=OTHER");std::this_thread::sleep_for(std::chrono::milliseconds(10));Pump();
        Check(data.machine.lastPongTick==0,"foreign PONG accepted");
        Feed("PONG SESSION="+session);Until([&]{return data.machine.lastPongTick!=0;},"matching PONG");
        commands.Tick(GetTickCount64());
    }
    void WorkAndFrames(){
        // Explicit mocked operational inputs, not a claim that the actual API job is bound.
        BindMockWork(data,std::filesystem::path(__FILE__).parent_path().parent_path().parent_path(),L"MIXED");
        data.apiConnected=true;
        data.pcInspectionOwner=true;
        for(const auto* role:{L"TOP",L"LEFT",L"RIGHT"}){
            CameraFrameSnapshot frame;frame.channel=role;frame.sequence=1;frame.receivedTick=GetTickCount64();frame.connected=true;
            frame.encodedImage=std::make_shared<const std::vector<BYTE>>(std::vector<BYTE>{1});
            Check(data.PublishCameraFrame(frame),"mock fresh camera precondition");
        }
    }
};

static void SessionAndPreparation(){
    ControlFixture f;f.Report("IDLE","BENCH",false,false,0,true,false,"NONE",0,0,"BENCH_LOCAL");f.Prepared();
    for(const auto* name:{L"",L"lower",L"BENCH_LOCAL",L"ABCDEFGHIJKLMNOPQ",L"BAD VALUE",L"PC\nSTART"})
        Check(!f.commands.Submit(L"SESSION",name),"invalid session escaped");
    Check(!f.serial.SendLine(L"SESSION BAD\nSTART"),"transport session injection");
    Check(!f.serial.SendLine(L"START"),"transport START without session");
    Check(f.commands.Submit(L"SESSION",L"F02_CASE"),"valid SESSION");f.Written();
    Check(!f.commands.Submit(L"SESSION",L"OTHER"),"duplicate pending command");
    f.Feed("ERROR SESSION_IDLE_ONLY_OR_LENGTH");f.Until([&]{return !f.commands.IsPending();},"session rejection");
    Check(!f.data.machine.externalSessionConfirmed,"rejected session confirmed");
    f.Bind(false,false);
    Check(!f.commands.CanSubmit(L"AUTO_START"),"HOME incomplete START allowed");
    Check(f.commands.Submit(L"HOME1"),"HOME1 request");f.Written();
    f.Feed("S1 TARGET_CMD=180 SPEED_CMD_DPS=220 FIRST_TARGET=1");f.Report("IDLE","BENCH",true,false);f.Done();
    Check(f.data.machine.homeReady[0]&&!f.data.machine.homeReady[1],"HOME1 fabricated HOME2");
    Check(f.commands.Submit(L"HOME2"),"HOME2 request");f.Written();
    f.Feed("S2 TARGET_CMD=0 SPEED_CMD_DPS=220 FIRST_TARGET=1");f.Report();f.Done();
    f.Live();
    Check(!f.commands.CanSubmit(L"AUTO_START"),"missing operational job/cameras ignored");
    f.WorkAndFrames();Check(f.commands.CanSubmit(L"AUTO_START"),"complete preparation START blocked");
    Check(f.commands.Submit(L"AUTO_START"),"START request");f.Written();
    Check(f.data.machine.reportedMcuState==L"IDLE","OS write fabricated running");
    const auto pings=f.Count("PING "+f.session);
    f.commands.Tick(GetTickCount64()+1001);
    f.Until([&]{return f.Count("PING "+f.session)>pings;},"PING during pending START");
    Check(f.commands.IsPending()&&f.commands.Last().command==L"START","PING overwrote pending START outcome");
    f.Feed("PONG SESSION="+f.session);std::this_thread::sleep_for(std::chrono::milliseconds(10));f.Pump();
    Check(f.commands.IsPending(),"PONG falsely completed START");
    f.Feed("STATE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=128");f.Done();
    Check(f.data.machine.reportedMcuState==L"WAIT_PRODUCT","START actual state report missing");
    f.Feed("STATE=WAIT_TOP_RESULT SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=0");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN");
    f.Until([&]{return f.data.machine.requestContext.valid;},"TOP request after actual SESSION");
    auto top=f.data.machine.requestContext;f.serial.ArmInspection(top);
    Check(!f.serial.SendInspectionResult(top,"TOP_RESULT OTHER 1 1 MCP3008 PASS"),"wrong session result");
    Check(f.serial.SendInspectionResult(top,"TOP_RESULT F02_CASE 1 1 MCP3008 PASS"),"TOP result after control preparation");
    f.Until([&]{return f.Wrote("TOP_RESULT F02_CASE 1 1 MCP3008 PASS");},"typed TOP written");
    f.Feed("STATE=WAIT_SIDE_RESULT SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=0");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=2 VIEW=SIDE_LEFT_RIGHT PRODUCT=MCP3008");
    f.Until([&]{return f.data.machine.requestContext.request==2;},"SIDE request");
    auto side=f.data.machine.requestContext;f.serial.ArmInspection(side);
    Check(!f.serial.SendInspectionResult(top,"TOP_RESULT F02_CASE 1 1 MCP3008 PASS"),"old TOP result accepted in SIDE");
    Check(f.serial.SendInspectionResult(side,"SIDE_RESULT F02_CASE 1 2 PASS PASS"),"SIDE result after control preparation");
    f.Until([&]{return f.Wrote("SIDE_RESULT F02_CASE 1 2 PASS PASS");},"typed SIDE written");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=2 REQUEST=3 VIEW=SIDE_LEFT_RIGHT PRODUCT=MCP3008");
    std::this_thread::sleep_for(std::chrono::milliseconds(15));f.Pump();Check(f.data.machine.requestContext.passage==1,"foreign passage request accepted");
}
static void StopAndRecovery(){
    ControlFixture f;f.Bind();f.Live();
    f.Feed("STATE=WAIT_TOP_RESULT SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=0");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN");f.Until([&]{return f.data.machine.requestContext.valid;},"STOP fixture request");
    const auto old=f.data.machine.requestContext;f.serial.ArmInspection(old);
    {std::lock_guard<std::mutex> l(f.memory->mutex);f.memory->atGate=false;f.memory->gateRead=true;}
    f.Until([&]{std::lock_guard<std::mutex> l(f.memory->mutex);return f.memory->atGate;},"parked read");
    const auto count=f.memory->Writes();
    Check(f.commands.Submit(L"STATUS"),"ordinary request before STOP");
    Check(f.serial.SendInspectionResult(old,"TOP_RESULT F02_CASE 1 1 CAMERA_MODULE PASS"),"pending result before STOP");
    Check(f.commands.Submit(L"AUTO_STOP"),"STOP preempts pending command/result");
    {std::lock_guard<std::mutex> l(f.memory->mutex);f.memory->gateRead=false;f.memory->gate.notify_all();}
    f.Written();Check(f.memory->Writes()==count+1&&f.memory->Last()=="!\n","STOP did not discard queued work");
    f.Feed("STATE=STOPPED SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=0");
    f.Feed("HALT REASON=USER_BANG REQUEST_INVALIDATED=1 PHYSICAL_STOP=UNMEASURED");
    f.Until([&]{return f.commands.Last().phase==L"HALT_REPORTED";},"HALT report");
    Check(f.data.machine.stopRequested&&!f.data.machine.requestContext.valid,"STOP did not invalidate request");
    Check(!f.serial.SendInspectionResult(old,"TOP_RESULT F02_CASE 1 1 CAMERA_MODULE PASS"),"late result after STOP");
    f.Report("STOPPED","LIVE",true,true,7,false,true,"ABORTED",1);f.Prepared();
    Check(!f.commands.Submit(L"RESUME")&&!f.commands.Submit(L"CLEAR")&&!f.commands.CanSubmit(L"VERIFYEMPTY"),"recovery order violation");
    Check(f.commands.Submit(L"SET_MODE",L"BENCH"),"LIVE cancellation BENCH");f.Written();
    f.Feed("STATE=STOPPED SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=0");f.Feed("HALT REASON=BENCH_MANUAL_TAKEOVER REQUEST_INVALIDATED=0 PHYSICAL_STOP=UNMEASURED");
    f.Report("STOPPED","BENCH",true,true,7,false,true,"ABORTED",1);f.Done();
    Check(f.commands.Submit(L"VERIFYEMPTY"),"explicit verifyempty");f.Written();
    f.Feed("OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART");
    f.Report("STOPPED","BENCH",true,true,0,false,true,"EMPTY_CONFIRMED",1);f.Done();
    Check(!f.commands.Submit(L"CLEAR"),"CLEAR before explicit RESUME");
    Check(f.commands.Submit(L"RESUME"),"explicit RESUME");f.Written();
    f.Feed("BENCH_RETRY_READY: operator checked product/device; no automatic motion; old AUTO stays aborted");
    f.Report("STOPPED","BENCH",true,true,0,true,false,"EMPTY_CONFIRMED",1);f.Done();
    Check(f.data.machine.stopRequested,"RESUME alone released PC STOP latch");
    Check(f.commands.Submit(L"CLEAR"),"explicit CLEAR");f.Written();
    f.Feed("OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE=1; not an automatic exit sensor");f.Feed("STATE=IDLE SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=0");f.Report();f.Done();
    Check(!f.data.machine.stopRequested&&f.data.machine.state==L"IDLE","verified CLEAR did not release latch");
    Check(!f.Wrote("START")&&!f.Wrote("HOME1")&&!f.Wrote("HOME2"),"recovery automatically moved equipment");
}
static void FailureAndReconnect(){
    ControlFixture f;f.Bind();f.Live();
    const auto now=GetTickCount64();
    f.commands.Tick(now+1100); // General command outcome remains independent of PING.
    f.commands.Tick(now+3700);
    f.Until([&]{return f.Wrote("!");},"PING timeout STOP");
    Check(f.data.machine.stopRequested,"PING timeout did not inhibit requests");
    f.serial.Disconnect();f.data.SetSerialLink(false,f.serial.Generation());
    const auto before=f.memory->Writes();Check(f.serial.Connect(L"MEMORY",115200),"reconnect");f.data.SetSerialLink(true,f.serial.Generation());
    std::this_thread::sleep_for(std::chrono::milliseconds(15));f.Pump();
    Check(f.memory->Writes()==before,"reconnect automatically sent commands");
    Check(f.data.machine.stopRequested&&!f.data.machine.externalSessionConfirmed,"reconnect released STOP/session");
    Check(!f.serial.AcknowledgeRecovered(f.serial.Generation()),"release without CLEAR wire proof");
    f.Report();f.Prepared();Check(!f.commands.Submit(L"AUTO_START"),"stale pre-reconnect SESSION allowed START");
    ControlFixture boot;boot.Bind(false,false);
    Check(boot.commands.Submit(L"HOME1"),"pending HOME before reboot");boot.Written();
    boot.Feed("MAIN_SORTING_TEST v1.4 | MAIN_AUX_INTEGRATION v0.3 LABEL_SIDE_REQUIRED | Mega / 115200 / Newline");
    boot.Until([&]{return !boot.data.machine.externalSessionConfirmed;},"boot invalidation");
    Check(boot.commands.Last().phase==L"OUTCOME_UNKNOWN","pending command survived reboot");
    boot.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN");
    std::this_thread::sleep_for(std::chrono::milliseconds(15));boot.Pump();Check(!boot.data.machine.requestContext.valid,"pre-boot result rearmed");
    ControlFixture stale;stale.Bind();stale.Live();
    stale.data.ExpireSerialStatus(GetTickCount64()+3100);
    Check(!stale.data.machine.externalSessionConfirmed&&!stale.data.machine.preparationComplete,"status expiry retained preparation");
    Check(!stale.commands.CanSubmit(L"AUTO_START"),"expired status START allowed");
    stale.commands.Tick(GetTickCount64()+3101);stale.Until([&]{return stale.Wrote("!");},"stale status priority STOP");
    ControlFixture foreign;foreign.Bind(false,false);
    Check(foreign.commands.Submit(L"HOME1"),"HOME before foreign session");foreign.Written();
    foreign.Report("IDLE","BENCH",true,true,0,true,false,"NONE",0,0,"OTHER");
    foreign.Until([&]{return !foreign.commands.IsPending();},"foreign session cancels pending command");
    Check(foreign.commands.Last().phase==L"OUTCOME_UNKNOWN"&&!foreign.data.machine.externalSessionConfirmed,"foreign session completed old HOME");
}
#ifndef FINAL025_EMBED_CONTROL
int wmain(){
    try{SessionAndPreparation();StopAndRecovery();FailureAndReconnect();
        std::cout<<"PASS "<<checks<<" FINAL-02 control assertions; MemoryChannel/wire fixtures only\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<"\n";return 1;}
}
#endif
