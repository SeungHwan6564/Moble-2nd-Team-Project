// Versioned continuous-run MCU reports; every serial channel is in memory.
#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"

static std::string RunLine(bool enabled,bool input,const char* phase,unsigned passage=0,const char* session="F02_CASE"){
    return std::string("RUN_STATUS V=1 ENABLED=")+(enabled?"1":"0")+" INPUT_ALLOWED="+(input?"1":"0")+
        " PHASE="+phase+" SESSION="+session+" PASSAGE="+std::to_string(passage);
}

struct ContinuousFixture : ControlFixture {
    void RunReport(bool enabled,bool input,const char* phase,unsigned passage=0){Feed(RunLine(enabled,input,phase,passage));}
    void WaitRun(const char* phase,bool input){Until([&]{return data.ContinuousRunFresh(GetTickCount64())&&
        data.machine.continuousPhase==CString(CStringA(phase))&&data.machine.inputAllowed==input;},"matching fresh RUN_STATUS");}
    void StartContinuous(){
        Bind();Live();WorkAndFrames();RunReport(false,false,"IDLE");WaitRun("IDLE",false);
        Check(commands.Submit(L"AUTO_START"),"one explicit START enables automatic run");Written();
        Feed("STATE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=128");
        Until([&]{return data.machine.reportedMcuState==L"WAIT_PRODUCT";},"START STATE before run report");
        Check(commands.IsPending(),"new firmware START waits for enabled RUN_STATUS as well as STATE");
        RunReport(true,true,"WAIT_PRODUCT");Done();WaitRun("WAIT_PRODUCT",true);
    }
    MegaRequestContext Inspect(unsigned passage,unsigned request,const char* view="TOP"){
        const auto state=std::string(view)=="TOP"?"WAIT_TOP_RESULT":"WAIT_SIDE_RESULT";
        Feed(std::string("STATE=")+state+" SESSION=F02_CASE PASSAGE="+std::to_string(passage)+" MOTOR_PWM=0");
        RunReport(true,false,"PROCESSING",passage);
        Feed("INSPECT SESSION=F02_CASE PASSAGE="+std::to_string(passage)+" REQUEST="+std::to_string(request)+
            " VIEW="+view+" PRODUCT="+(std::string(view)=="TOP"?"UNKNOWN":"MCP3008"));
        Until([&]{return data.machine.requestContext.valid&&data.machine.requestContext.request==request;},"new continuous passage request");
        serial.ArmInspection(data.machine.requestContext);return data.machine.requestContext;
    }
};

static void Parsing(){
    for(const auto& line:{RunLine(false,false,"IDLE"),RunLine(false,false,"IDLE",7,"BENCH_LOCAL"),
        RunLine(false,false,"IDLE",0,"UNSET"),RunLine(true,true,"WAIT_PRODUCT"),RunLine(true,false,"PROCESSING",1),
        RunLine(true,false,"AUX_FINISH_WAIT",1),RunLine(true,false,"SENSOR_CLEAR_WAIT",1)}){
        const auto m=ParseMegaBenchLine(line);Check(m.valid&&m.kind==MegaMessageKind::RunStatus,"exact RUN_STATUS supported fields");
    }
    for(const auto* line:{
        "RUN_STATUS V=2 ENABLED=1 INPUT_ALLOWED=1 PHASE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0",
        "RUN_STATUS V=1 ENABLED=2 INPUT_ALLOWED=1 PHASE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=2 PHASE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0",
        "RUN_STATUS V=1 ENABLED=0 INPUT_ALLOWED=1 PHASE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=IDLE SESSION=F02_CASE PASSAGE=0",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=1 PHASE=PROCESSING SESSION=F02_CASE PASSAGE=1",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=1 PHASE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=3",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=UNKNOWN SESSION=F02_CASE PASSAGE=1",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=F02_CASE PASSAGE=4294967296",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=bad PASSAGE=1",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=ABCDEFGHIJKLMNOPQ PASSAGE=1",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=F02_CASE PASSAGE=-1",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=F02_CASE",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=F02_CASE PASSAGE=1 V=1",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=F02_CASE PASSAGE=1 EXTRA=1",
        "RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=F02_CASE PASSAGE=1 word"})
        Check(!ParseMegaBenchLine(line).valid,"invalid or inconsistent run report rejected");
}

static void ReportsDoNotOperate(){
    ContinuousFixture f;f.Bind();
    const auto before=f.memory->Writes();const auto status=f.data.machine.lastSerialTick;
    f.RunReport(false,false,"IDLE");f.WaitRun("IDLE",false);
    Check(f.data.machine.continuousSupported&&!f.data.machine.continuousEnabled&&!f.data.machine.inputAllowed,
        "disabled report describes support without starting equipment");
    Check(f.data.machine.lastSerialTick==status&&f.memory->Writes()==before,"run report neither refreshes STATUS nor sends a command");
    auto wrong=ParseMegaBenchLine(RunLine(true,true,"WAIT_PRODUCT"));
    f.data.ApplyMegaMessage(wrong,f.serial.Generation()+1,GetTickCount64());
    Check(!f.data.machine.continuousEnabled,"old or foreign serial generation rejected");
    f.data.ApplyMegaMessage(wrong,f.serial.Generation(),GetTickCount64());
    Check(!f.data.machine.continuousEnabled,"BENCH cannot be made LIVE by run report alone");
    f.data.machine.mode=L"LIVE";f.data.ApplyMegaMessage(wrong,f.serial.Generation(),GetTickCount64());
    Check(!f.data.machine.continuousEnabled&&!f.data.machine.inputAllowed,"input permission requires actual WAIT_PRODUCT state rather than IDLE");
    f.data.machine.mode=L"BENCH";
    f.Feed("RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=PROCESSING SESSION=OTHER PASSAGE=2");
    std::this_thread::sleep_for(std::chrono::milliseconds(10));f.Pump();
    Check(!f.data.machine.continuousEnabled&&f.data.machine.mcuPassage==0,"future or foreign run context cannot advance MCU passage");
}

static void RepeatAndInspectionIdentity(){
    ContinuousFixture f;f.StartContinuous();
    Check(f.data.machine.continuousEnabled&&f.data.machine.inputAllowed,"first START actual enabled input report");
    Check(!f.commands.CanSubmit(L"AUTO_START")&&!f.commands.Submit(L"AUTO_START")&&!f.serial.SendLine(L"START"),"duplicate START blocked by HMI and serial");
    Check(!f.commands.CanSubmit(L"HOME1")&&!f.commands.CanSubmit(L"MANUAL",L"SERVO 3 60"),"run-enabled mode preserves manual and preparation limits");
    const auto first=f.Inspect(1,1);
    Check(!f.data.machine.inputAllowed&&f.data.machine.continuousEnabled,"inspection is not additional product permission");
    Check(f.serial.SendInspectionResult(first,"TOP_RESULT F02_CASE 1 1 MCP3008 DEFECT"),"TOP inspection result accepted in first passage");
    f.Until([&]{return f.Wrote("TOP_RESULT F02_CASE 1 1 MCP3008 DEFECT");},"TOP result written once");
    const auto side=f.Inspect(1,2,"SIDE_LEFT_RIGHT");
    Check(f.serial.SendInspectionResult(side,"SIDE_RESULT F02_CASE 1 2 DEFECT PASS"),"SIDE result in same passage preserves both verdicts");
    f.Until([&]{return f.Wrote("SIDE_RESULT F02_CASE 1 2 DEFECT PASS");},"SIDE result written once");
    f.Feed("STATE=RUN_AUX_FINISH_WAIT SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=128");
    f.RunReport(true,false,"AUX_FINISH_WAIT",1);f.WaitRun("AUX_FINISH_WAIT",false);
    Check(f.data.machine.continuousEnabled&&!f.data.machine.inputAllowed&&!f.data.machine.requestContext.valid,
        "auxiliary finishing retains run without next product permission or old inspection context");
    f.Feed("STATE=RUN_SENSOR_CLEAR_WAIT SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=128");
    f.RunReport(true,false,"SENSOR_CLEAR_WAIT",1);f.WaitRun("SENSOR_CLEAR_WAIT",false);
    f.Feed("STATE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=128");
    f.RunReport(true,true,"WAIT_PRODUCT");f.WaitRun("WAIT_PRODUCT",true);
    Check(f.Count("START")==1&&!f.Wrote("CLEAR")&&!f.Wrote("VERIFYEMPTY")&&!f.Wrote("RESUME"),
        "MCU next-product transition sends no PC START CLEAR or false operator confirmation");
    // Firmware emits RUN_STATUS before its subsequent periodic STATUS header.
    // The completed previous request counter becoming zero must not blink readiness.
    f.RunReport(true,true,"WAIT_PRODUCT");f.Report("WAIT_PRODUCT","LIVE");f.Prepared();
    Check(f.data.ContinuousRunFresh(GetTickCount64())&&f.data.machine.inputAllowed,
        "complete periodic STATUS request reset preserves matching RUN_STATUS input permission");
    Check(!f.serial.SendInspectionResult(side,"SIDE_RESULT F02_CASE 1 2 DEFECT PASS"),"previous passage result stays invalid during new input wait");
    const auto second=f.Inspect(2,3);
    Check(second.session==first.session&&second.passage==2&&second.request==3,"same external session uses new passage and monotonic request");
    Check(!f.serial.SendInspectionResult(first,"TOP_RESULT F02_CASE 1 1 MCP3008 DEFECT"),"first passage result cannot apply to second product");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=2 REQUEST=3 VIEW=TOP PRODUCT=UNKNOWN");
    std::this_thread::sleep_for(std::chrono::milliseconds(10));f.Pump();
    Check(f.data.machine.requestContext.request==3,"duplicate inspect report cannot replace active context");
    Check(f.serial.SendInspectionResult(second,"TOP_RESULT F02_CASE 2 3 CAMERA_MODULE PASS"),"new product type may differ within same mixed run");
    f.Until([&]{return f.Wrote("TOP_RESULT F02_CASE 2 3 CAMERA_MODULE PASS");},"second mixed product result");
    Check(f.Count("START")==1&&!f.Wrote("!"),"mixed products do not cause extra START or STOP");
}

static void StopAndInvalidation(){
    ContinuousFixture f;f.StartContinuous();const auto request=f.Inspect(1,1);
    Check(f.commands.Submit(L"AUTO_STOP"),"STOP remains explicit and priority");f.Written();
    Check(!f.data.machine.continuousEnabled&&!f.data.machine.inputAllowed&&!f.data.ContinuousRunFresh(GetTickCount64()),"STOP request immediately invalidates run and input permission");
    f.RunReport(true,false,"PROCESSING",1);std::this_thread::sleep_for(std::chrono::milliseconds(10));f.Pump();
    Check(!f.data.machine.continuousEnabled&&!f.serial.SendInspectionResult(request,"TOP_RESULT F02_CASE 1 1 CAMERA_MODULE PASS"),"late enabled report and inspection result cannot undo STOP");
    f.Feed("STATE=STOPPED SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=0");
    f.Feed("HALT REASON=USER_BANG REQUEST_INVALIDATED=1 PHYSICAL_STOP=UNMEASURED");
    f.Until([&]{return f.commands.Last().phase==L"HALT_REPORTED";},"STOP HALT");
    f.RunReport(false,false,"IDLE",1);f.WaitRun("IDLE",false);
    Check(f.data.machine.stopRequested&&!f.commands.CanSubmit(L"AUTO_START"),"disabled run report is not recovery approval");
    const auto writes=f.memory->Writes();f.Feed("MAIN_SORTING_TEST v1.4 | MAIN_AUX_INTEGRATION v0.6");
    f.Until([&]{return !f.data.machine.fresh;},"boot invalidation");
    Check(!f.data.machine.continuousSupported&&!f.data.machine.continuousEnabled&&!f.data.machine.inputAllowed&&
        !f.data.machine.externalSessionConfirmed&&f.memory->Writes()==writes,"MCU boot invalidates all run evidence without restarting");
    f.serial.Disconnect();f.data.SetSerialLink(false,f.serial.Generation());
    Check(f.serial.Connect(L"MEMORY",115200),"memory reconnect");f.data.SetSerialLink(true,f.serial.Generation());
    Check(!f.data.machine.continuousSupported&&!f.data.machine.continuousEnabled&&!f.serial.SendLine(L"START"),"reconnect requires new verified preparation and explicit start");

    ContinuousFixture expired;expired.StartContinuous();
    const auto tick=expired.data.machine.continuousTick;
    expired.data.ExpireSerialStatus(tick+3001);
    Check(!expired.data.ContinuousRunFresh(tick+3001)&&!expired.data.machine.continuousEnabled&&!expired.data.machine.inputAllowed,
        "run and process evidence expire independently after bounded freshness");
    ContinuousFixture nc;nc.StartContinuous();
    nc.Feed("ESTOP_PIN=26 NC_OPEN=1 LATCH=1 RESET=VERIFYEMPTY_THEN_RESUME");
    nc.Until([&]{return nc.data.machine.estopOpen;},"NC report");
    Check(!nc.data.machine.continuousEnabled&&!nc.data.machine.inputAllowed,"NC assertion immediately removes run and input permission");
    nc.RunReport(true,true,"WAIT_PRODUCT");std::this_thread::sleep_for(std::chrono::milliseconds(10));nc.Pump();
    Check(!nc.data.machine.continuousEnabled,"late enabled report never bypasses NC latch");
}

int wmain(){try{Parsing();ReportsDoNotOperate();RepeatAndInspectionIdentity();StopAndInvalidation();
    std::cout<<"PASS "<<checks<<" continuous-run control assertions; MemoryChannel only; no COM/camera/API/device use\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<"\n";return 1;}}
