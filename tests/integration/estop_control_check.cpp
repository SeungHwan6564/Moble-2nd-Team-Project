// Optional D26 NC input contract; every transport is MemoryChannel.
#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"

struct EstopFixture : ControlFixture {
    unsigned estopReports=0;
    EstopFixture(){commands.SetEnvironmentCancelHandler([this]{serial.CancelEnvironmentSettings();});}
    ~EstopFixture(){commands.SetEnvironmentCancelHandler({});}
    void PumpEstop(){
        for(const auto& event:serial.DrainEvents()){
            if(event.kind==SerialEvent::Kind::Line){
                if(event.text.rfind("ENV",0)==0){commands.ObserveSerialEvent(event);data.ApplyEnvironmentLine(event.text,GetTickCount64());continue;}
                data.ApplyMegaMessage(ParseMegaBenchLine(event.text),event.generation,GetTickCount64());
                if(event.text.rfind("ESTOP_PIN=",0)==0)++estopReports;
                if(event.text.rfind("CLEAR_MS=",0)==0)++receivedReports;
            }
            commands.ObserveSerialEvent(event);
        }
    }
    void UntilEstop(const std::function<bool()>& done,const char* label){Wait([&]{PumpEstop();return done();},label);}
    void Estop(bool open,bool latched){
        const auto expected=estopReports+1;
        Feed(std::string("ESTOP_PIN=26 NC_OPEN=")+(open?"1":"0")+" LATCH="+(latched?"1":"0")+" RESET=VERIFYEMPTY_THEN_RESUME");
        UntilEstop([&]{return estopReports>=expected&&data.machine.estopKnown&&data.machine.estopOpen==open&&data.machine.estopLatched==latched;},"ESTOP input report");
    }
    void WriteEstop(){UntilEstop([&]{return commands.Last().phase==L"WRITTEN";},"command written");}
    void DoneEstop(){UntilEstop([&]{return !commands.IsPending();},"command reported");Check(commands.Last().phase==L"REPORT_RECEIVED","report confirmed");}
    void ManualAndEnvironment(){
        Feed("MANUAL_STATUS V=1 SESSION="+session+" TOKEN=0 ACTIVE=0 KIND=IDLE RESULT=READY S1=180 S2=0 S3=5 MAX_MS=5000");
        Feed("ENV_READY,DHT11,MEGA_INTEGRATED,115200");Feed("ENV,1,1,2000,25.0,40.0,NORMAL,0,1");
        UntilEstop([&]{return data.machine.manualProtocol&&data.environmentLastReceivedTick;},"manual ENV capability");
    }
};

static void ParseAndFreshness(){
    for(const auto* line:{"ESTOP_PIN=26 NC_OPEN=0 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME","ESTOP_PIN=26 NC_OPEN=1 LATCH=1 RESET=VERIFYEMPTY_THEN_RESUME"})
        Check(ParseMegaBenchLine(line).valid,"valid exact ESTOP report");
    for(const auto* line:{"ESTOP_PIN=25 NC_OPEN=0 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME","ESTOP_PIN=26 NC_OPEN=2 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME",
        "ESTOP_PIN=26 NC_OPEN=0 LATCH=-1 RESET=VERIFYEMPTY_THEN_RESUME","ESTOP_PIN=26 NC_OPEN=0 RESET=VERIFYEMPTY_THEN_RESUME",
        "NC_OPEN=0 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME",
        "ESTOP_PIN=26 NC_OPEN=0 LATCH=0 RESET=AUTO","ESTOP_PIN=26 NC_OPEN=0 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME EXTRA=1",
        "ESTOP_PIN=26 NC_OPEN=0 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME NC_OPEN=1"})Check(!ParseMegaBenchLine(line).valid,"invalid ESTOP report rejected");
    EstopFixture f;f.Bind();Check(!f.data.machine.estopSupported&&!f.data.machine.estopKnown,"old firmware remains explicitly unknown");
    Check(f.commands.CanSubmit(L"HOME1"),"old firmware backward compatible without pretending ESTOP support");
    const auto statusTick=f.data.machine.lastSerialTick,preparation=f.data.machine.preparationTick,pong=f.data.machine.lastPongTick;
    f.Estop(false,false);
    Check(f.data.machine.estopSupported&&f.data.machine.estopKnown,"explicit input establishes optional support");
    Check(f.data.machine.lastSerialTick==statusTick&&f.data.machine.preparationTick==preparation&&f.data.machine.lastPongTick==pong,"ESTOP input never renews STATUS or PONG");
    Check(f.data.EstopBlockedReason().IsEmpty(),"fresh closed unlatch report permits existing checks");
    f.data.machine.estopTick=GetTickCount64()-3001;
    Check(!f.commands.CanSubmit(L"HOME1")&&!f.data.MegaPreparationBlockedReason(L"START").IsEmpty(),"stale ESTOP blocks new actuation");
    f.data.ExpireSerialStatus(GetTickCount64());Check(!f.data.machine.estopKnown,"ESTOP known flag expires independently");
    f.Estop(false,false);
    auto message=ParseMegaBenchLine("ESTOP_PIN=26 NC_OPEN=1 LATCH=1 RESET=VERIFYEMPTY_THEN_RESUME");
    f.data.ApplyMegaMessage(message,f.serial.Generation()+1,GetTickCount64());Check(!f.data.machine.estopOpen,"old/foreign serial generation ignored");
    f.Feed("ESTOP_PIN=26 NC_OPEN=2 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME");
    f.UntilEstop([&]{return !f.data.machine.estopKnown;},"malformed ESTOP invalidated");
    Check(f.data.machine.estopSupported&&!f.data.EstopBlockedReason().IsEmpty(),"malformed support report cannot become healthy/legacy");
    f.data.SetSerialLink(false,f.serial.Generation());Check(!f.data.machine.estopSupported&&!f.data.machine.estopKnown&&!f.data.machine.estopTick,"disconnect invalidates input evidence");
    EstopFixture boot;boot.Bind();boot.Estop(false,false);boot.Feed("MAIN_SORTING_TEST v1.4 | MAIN_AUX_INTEGRATION v0.6 ENV_DHT11 ESTOP_NC");
    boot.UntilEstop([&]{return !boot.data.machine.estopSupported;},"boot invalidates old input support");
    Check(!boot.data.machine.externalSessionConfirmed&&!boot.Wrote("START")&&!boot.Wrote("HOME1"),"boot never auto prepares or starts");
}

static void GuardsAndPriority(){
    EstopFixture f;f.Bind();f.ManualAndEnvironment();f.Estop(false,false);
    Check(f.commands.CanSubmit(L"HOME1")&&f.commands.CanSubmit(L"MANUAL",L"SERVO 3 60")&&f.commands.CanApplyEnvironment(),"closed input preserves existing functions");
    f.Estop(true,true);
    Check(!f.commands.CanSubmit(L"HOME1")&&!f.commands.CanSubmit(L"HOME2")&&!f.commands.CanSubmit(L"MANUAL",L"SERVO 3 60")&&f.commands.CanApplyEnvironment(),"open NC blocks motion while environment thresholds remain editable");
    Check(f.data.MegaPreparationBlockedReason(L"START").Find(L"OPEN")>=0,"START explains physical open input");
    Check(!f.commands.CanBeginOperatorAction(CCommandManager::OperatorAction::Prepare),"prepare workflow disabled while open");
    Check(f.commands.CanSubmit(L"STATUS")&&f.commands.CanSubmit(L"AUTO_STOP"),"query STOP stay available");
    f.Estop(false,true);Check(!f.commands.CanSubmit(L"HOME1")&&f.commands.CanApplyEnvironment(),"physical release preserves motion latch without blocking environment thresholds");
    Check(!f.Wrote("START")&&!f.Wrote("HOME1")&&!f.Wrote("RESUME"),"input release sends no recovery or motion");
    EstopFixture home;home.Bind();home.Estop(false,false);Check(home.commands.Submit(L"HOME1"),"pending HOME fixture");home.WriteEstop();
    home.Estop(true,true);home.UntilEstop([&]{return home.Wrote("!");},"OPEN priority STOP during HOME");
    Check(home.data.machine.stopRequested&&!home.commands.OperatorActionActive(),"stop locks old HOME request");
    home.Feed("S1 TARGET_CMD=180 SPEED_CMD_DPS=220 FIRST_TARGET=0");home.Feed("HALT REASON=ESTOP_INPUT_OPEN REQUEST_INVALIDATED=0 PHYSICAL_STOP=UNMEASURED");
    home.UntilEstop([&]{return home.data.machine.faultMessage==L"ESTOP_INPUT_OPEN";},"HALT input reason displayed");
    Check(!home.Wrote("HOME2")&&!home.Wrote("START"),"late HOME report never chains commands");
    EstopFixture env;env.Bind();env.ManualAndEnvironment();env.Estop(false,false);Check(env.commands.ApplyEnvironmentThresholds(30,65,35,80),"ENV pending input fixture");
    env.UntilEstop([&]{return env.data.environmentAwaitingAck;},"ENV actual written");env.Estop(true,true);
    Check(env.commands.IsPending()&&!env.Wrote("!"),"environment-only request does not initiate motion or a redundant STOP for NC input");
    env.Feed("ENV_ACK,SET,30.0,65.0,35.0,80.0");env.DoneEstop();
    Check(env.data.machine.estopOpen&&env.data.machine.estopLatched&&!env.commands.CanSubmit(L"HOME1"),"environment ACK never clears NC input or its motion latch");
    Check(!env.Wrote("RESUME")&&!env.Wrote("CLEAR")&&!env.Wrote("START"),"environment save issues no recovery or restart");
    EstopFixture manual;manual.Bind();manual.ManualAndEnvironment();manual.Estop(false,false);
    Check(manual.commands.Submit(L"MANUAL",L"SERVO 3 60"),"manual pending ESTOP fixture");manual.WriteEstop();manual.Estop(true,true);
    manual.UntilEstop([&]{return manual.Wrote("!");},"OPEN cancels manual request with priority STOP");
    EstopFixture start;start.Bind();start.Estop(false,false);start.Live();start.WorkAndFrames();
    Check(start.commands.Submit(L"AUTO_START"),"START pending ESTOP fixture");start.WriteEstop();start.Estop(true,true);
    start.UntilEstop([&]{return start.Wrote("!");},"OPEN cancels START with priority STOP");
    EstopFixture stale;stale.Bind();stale.Estop(false,false);Check(stale.commands.Submit(L"HOME1"),"stale ESTOP pending fixture");stale.WriteEstop();
    stale.data.machine.estopTick=GetTickCount64()-3001;stale.commands.Tick(GetTickCount64());
    stale.UntilEstop([&]{return stale.Wrote("!");},"stale input cancels pending actuation");
    const auto stops=stale.Count("!");stale.Estop(true,true);stale.commands.Tick(GetTickCount64());stale.Estop(true,true);stale.commands.Tick(GetTickCount64());
    Check(stale.Count("!")==stops,"repeated input reports never create automatic STOP loop");
    EstopFixture sequence;sequence.Bind(false,false);sequence.Estop(false,false);
    Check(sequence.commands.BeginOperatorAction(CCommandManager::OperatorAction::Prepare,true),"prepare ESTOP fixture");sequence.WriteEstop();
    sequence.Estop(true,true);sequence.UntilEstop([&]{return sequence.Wrote("!");},"OPEN cancels prepare query before HOME sequence");
    Check(!sequence.commands.OperatorActionActive()&&!sequence.Wrote("HOME1")&&!sequence.Wrote("HOME2")&&!sequence.Wrote("MODE LIVE"),"no prepare successor after ESTOP");
}

static void Recovery(bool open){
    EstopFixture f;f.Bind();f.data.MarkSerialStopRequested();f.Report("STOPPED","BENCH",true,true,7,false,true,"CANCELLED",1);f.Prepared();f.Estop(open,true);
    Check(f.commands.BeginOperatorAction(CCommandManager::OperatorAction::Recover,true),"explicit recovery can inspect latched input");
    f.WriteEstop();f.Report("STOPPED","BENCH",true,true,7,false,true,"CANCELLED",1);f.Prepared();
    f.UntilEstop([&]{return f.commands.Last().phase==L"REPORT_RECEIVED";},"recovery status complete");f.commands.Tick(GetTickCount64());
    Check(f.commands.Last().command==L"VERIFYEMPTY","verify before resume");f.WriteEstop();
    f.Feed("OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART");
    f.Report("STOPPED","BENCH",true,true,0,false,true,"EMPTY_CONFIRMED",1);f.Prepared();
    f.UntilEstop([&]{return f.commands.Last().phase==L"REPORT_RECEIVED";},"verify response");f.commands.Tick(GetTickCount64());
    if(open){
        Check(!f.commands.OperatorActionActive()&&!f.Wrote("RESUME")&&!f.Wrote("CLEAR"),"NC OPEN blocks RESUME and all following commands");
        Check(f.commands.OperatorNotice().Find(L"OPEN")>=0,"operator gets physical button/wiring instruction");return;
    }
    Check(f.commands.Last().command==L"RESUME","NC CLOSED latch permits ordered RESUME");f.WriteEstop();
    f.Feed("BENCH_RETRY_READY: operator checked product/device; no automatic motion; old AUTO stays aborted");
    f.UntilEstop([&]{return f.data.machine.resumeConfirmed;},"resume echo received");
    Check(!f.data.MegaPreparationBlockedReason(L"CLEAR").IsEmpty(),"resume echo alone cannot clear actual ESTOP latch");
    f.Estop(false,false);
    f.Report("STOPPED","BENCH",true,true,0,true,false,"EMPTY_CONFIRMED",1);f.Prepared();
    f.UntilEstop([&]{return f.commands.Last().phase==L"REPORT_RECEIVED";},"resume confirms MCU response");f.commands.Tick(GetTickCount64());
    Check(f.commands.Last().command==L"CLEAR","clear only after resumed/latch-cleared report");f.WriteEstop();
    f.Feed("OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE=1; not an automatic exit sensor");f.Feed("STATE=IDLE SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=0");
    f.Report();f.Prepared();f.UntilEstop([&]{return f.commands.Last().phase==L"REPORT_RECEIVED";},"clear reports idle");f.commands.Tick(GetTickCount64());
    Check(!f.commands.OperatorActionActive()&&!f.data.machine.stopRequested,"ordered recovery ends at idle");
    Check(f.Count("!")==0&&!f.Wrote("HOME1")&&!f.Wrote("HOME2")&&!f.Wrote("MODE LIVE")&&!f.Wrote("START"),"closed latch recovery has no STOP loop or automatic restart");
}

int wmain(){try{ParseAndFreshness();GuardsAndPriority();Recovery(true);Recovery(false);
    std::cout<<"PASS "<<checks<<" ESTOP assertions; MemoryChannel only; no COM/camera/API/device use\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<"\n";return 1;}}
