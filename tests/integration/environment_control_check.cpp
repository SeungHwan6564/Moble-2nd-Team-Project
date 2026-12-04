// Device-free DHT11 ENV/ENV_SET integration. MemoryChannel never opens COM.
#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"
#include <limits>

struct EnvironmentFixture : ControlFixture {
    EnvironmentFixture(){commands.SetEnvironmentCancelHandler([this]{serial.CancelEnvironmentSettings();});}
    ~EnvironmentFixture(){commands.SetEnvironmentCancelHandler({});}
    void PumpEnvironment(){
        for(const auto& e:serial.DrainEvents()){
            if(e.kind==SerialEvent::Kind::Line){
                if(e.text.rfind("ENV",0)==0){commands.ObserveSerialEvent(e);data.ApplyEnvironmentLine(e.text,GetTickCount64());continue;}
                data.ApplyMegaMessage(ParseMegaBenchLine(e.text),e.generation,GetTickCount64());
            }
            commands.ObserveSerialEvent(e);
        }
    }
    void UntilEnvironment(const std::function<bool()>& f,const char* name){Wait([&]{PumpEnvironment();return f();},name);}
    void ReadyEnvironment(){
        Bind();Feed("ENV_READY,DHT11,MEGA_INTEGRATED,115200");Feed("ENV,1,1,2000,25.8,40.0,NORMAL,0,1");
        UntilEnvironment([&]{return data.environmentLastReceivedTick!=0;},"first actual ENV");
    }
    void EnvironmentWritten(){UntilEnvironment([&]{return data.environmentAwaitingAck;},"ENV actual OS write");}
};

static void Measurements(){
    EnvironmentFixture f;f.Bind();const auto statusTick=f.data.machine.lastSerialTick,preparedTick=f.data.machine.preparationTick,pong=f.data.machine.lastPongTick;
    Check(!f.commands.CanApplyEnvironment(),"unreceived ENV cannot enable setting");
    f.Feed("ENV_READY,DHT11,MEGA_INTEGRATED,115200");
    f.UntilEnvironment([&]{return f.data.environmentProtocol;},"ENV_READY recognized");
    Check(!f.commands.CanApplyEnvironment(),"ready banner alone is not actual measurement");
    f.Feed("ENV,1,1,2000,25.8,40.0,NORMAL,0,1");
    f.UntilEnvironment([&]{return f.data.environmentHistory.Samples().size()==1;},"first measurement");
    Check(f.commands.CanApplyEnvironment(),"fresh ENV enables setting");
    Check(f.data.machine.lastSerialTick==statusTick&&f.data.machine.preparationTick==preparedTick&&f.data.machine.lastPongTick==pong,
        "ENV never refreshes process status preparation or PONG");
    const auto envTick=f.data.environmentLastReceivedTick;
    Check(f.data.ApplyEnvironmentLine("ENV,1,1,2000,25.8,40.0,NORMAL,0,1",envTick+100),"duplicate ENV consumed");
    Check(f.data.environmentLastReceivedTick==envTick,"duplicate cannot extend ENV freshness");
    Check(!f.data.ApplyEnvironmentLine("ENV,1,2,4000,nan,40.0,NORMAL,0,1",envTick+100),"invalid measurement rejected");
    Check(f.data.ApplyEnvironmentLine("ENV,1,2,4000,nan,nan,SENSOR_ERROR,0,0",GetTickCount64()),"real sensor error displayed independently");
    Check(!f.data.environmentHistory.Samples().back().valid,"failed measurement never fabricated valid");
    f.data.machine.mode=L"LIVE";Check(f.commands.CanApplyEnvironment(),"LIVE does not block environment-only setting");f.data.machine.mode=L"BENCH";
    f.data.machine.mcuPassage=1;Check(f.commands.CanApplyEnvironment(),"occupied passage does not block setting");f.data.machine.mcuPassage=0;
    f.data.machine.axisMoving[1]=true;Check(f.commands.CanApplyEnvironment(),"moving servo does not block setting");f.data.machine.axisMoving[1]=false;
    f.data.machine.auxPending=128;Check(f.commands.CanApplyEnvironment(),"reserved auxiliary output does not block setting");f.data.machine.auxPending=0;
    f.data.machine.manualActive=true;Check(f.commands.CanApplyEnvironment(),"manual state does not block environment setting");f.data.machine.manualActive=false;
    f.data.machine.estopSupported=f.data.machine.estopKnown=f.data.machine.estopOpen=f.data.machine.estopLatched=true;
    Check(f.commands.CanApplyEnvironment(),"NC open or latched is independent from environment thresholds");
    f.data.machine.fresh=false;Check(f.commands.CanApplyEnvironment(),"fresh ENV is sufficient without process STATUS");f.data.machine.fresh=true;
    f.data.environmentLastReceivedTick=GetTickCount64()-6501;Check(!f.commands.CanApplyEnvironment(),"stale ENV setting blocked");
}

static void Settings(){
    EnvironmentFixture f;f.ReadyEnvironment();
    Check(!f.commands.ApplyEnvironmentThresholds(std::numeric_limits<double>::quiet_NaN(),65,35,80),"NaN setting rejected");
    Check(!f.commands.ApplyEnvironmentThresholds(28,65,std::numeric_limits<double>::infinity(),80),"infinity setting rejected");
    for(const auto* bad:{L"ENV_SET,28,65.0,35.0,80.0",L"ENV_SET,28.0,65.0,35.0,80.0,EXTRA",L"ENV_SET,28.0,65.0,35.0,80.0\nSTART",L"ENV_SET,35.0,65.0,35.0,80.0",L"ENV_SET,-1.0,65.0,35.0,80.0"})
        Check(!f.serial.SendLine(bad),"transport strict canonical finite ranged setting");
    Check(!f.commands.ApplyEnvironmentThresholds(28.01,65,28.04,80),"rounding cannot collapse thresholds");
    Check(f.commands.ApplyEnvironmentThresholds(30,65,35,80),"explicit environment apply accepted");
    Check(f.commands.IsPending()&&!f.commands.CanApplyEnvironment(),"one pending environment request owns command slot");
    Check(!f.commands.Submit(L"HOME1")&&!f.commands.BeginOperatorAction(CCommandManager::OperatorAction::Prepare,true),"no interleaved control/orchestration");
    Check(!f.data.environmentAwaitingAck,"queued request is not OS sent");
    f.commands.ObserveSerialEvent({SerialEvent::Kind::Line,f.serial.Generation(),0,"ENV_ACK,SET,30.0,65.0,35.0,80.0"});
    Check(f.commands.IsPending(),"pre-write ACK cannot finish request");
    f.EnvironmentWritten();Check(f.data.machine.preparationComplete,"setting request preserves full preparation report");
    f.Feed("ENV_ACK,SET,31.0,65.0,35.0,80.0");
    f.UntilEnvironment([&]{return !f.data.environmentAudit.empty()&&f.data.environmentAudit.front().category==L"MCU ACK 미일치";},"mismatched ACK observed");
    Check(f.commands.IsPending(),"mismatched ACK not success");
    f.Feed("ENV_ACK,SET,30.0,65.0,35.0,80.0");f.UntilEnvironment([&]{return !f.commands.IsPending();},"matching ACK completes");
    Check(f.commands.Last().phase==L"REPORT_RECEIVED"&&!f.data.environmentApplyUncertain,"strict MCU ACK success");
    Check(f.data.environmentThresholdsConfirmed&&f.data.environmentConfirmed[0]==30&&f.data.environmentConfirmed[1]==65&&
        f.data.environmentConfirmed[2]==35&&f.data.environmentConfirmed[3]==80&&f.data.environmentConfirmedEpoch!=0&&
        f.data.environmentConfirmedGeneration==f.serial.Generation(),"matching ACK records four confirmed values and connection identity");
    Check(f.data.EnvironmentAppliedThresholdsText().Find(L"30.0")>=0,"confirmed values are separate from editor values");
    Check(f.data.machine.reportedMcuState==L"IDLE"&&f.data.machine.mode==L"BENCH"&&!f.Wrote("START"),"environment setting never starts or changes mode");
    Check(f.Count("ENV_SET,30.0,65.0,35.0,80.0")==1,"only one wire apply");
    Check(f.commands.ApplyEnvironmentThresholds(28,65,35,80),"new explicit apply after success");f.EnvironmentWritten();
    f.Feed("ENV_ERR,BAD_THRESHOLDS");f.UntilEnvironment([&]{return !f.commands.IsPending();},"environment rejection");
    Check(f.commands.Last().reason.Find(L"ENV_ERR,BAD_THRESHOLDS")>=0&&!f.data.machine.stopRequested,"environment rejection never process STOP");
    Check(f.data.environmentThresholdsConfirmed&&f.data.environmentConfirmed[0]==30,"explicit rejected change preserves prior confirmed threshold");
    Check(f.commands.Submit(L"STATUS"),"ordinary command after environment rejection");f.Written();
    f.Feed("ENV_ERR,BUSY");std::this_thread::sleep_for(std::chrono::milliseconds(10));f.PumpEnvironment();
    Check(f.commands.IsPending()&&f.commands.Last().phase==L"WRITTEN","stray ENV_ERR cannot reject STATUS");
    f.Report();f.Done();
}

static void CancelAndTimeout(){
    for(int scenario=0;scenario<6;++scenario){
        EnvironmentFixture f;f.ReadyEnvironment();Check(f.commands.ApplyEnvironmentThresholds(30,65,35,80),"cancellation fixture apply");f.EnvironmentWritten();
        if(scenario==0)Check(f.commands.Submit(L"AUTO_STOP"),"STOP preempts environment ACK wait");
        if(scenario==1)f.data.SetSerialLink(false,f.serial.Generation());
        if(scenario==2){f.Feed("MAIN_SORTING_TEST v1.4 | MAIN_AUX_INTEGRATION v0.5");f.UntilEnvironment([&]{return !f.commands.IsPending();},"boot cancels ENV");}
        if(scenario==3)f.commands.Tick(f.data.environmentSentTick+4500);
        if(scenario==4){f.Feed("ENV_READY,DHT11,MEGA_INTEGRATED,115200");f.UntilEnvironment([&]{return !f.commands.IsPending();},"ENV boot cancels pending apply");}
        if(scenario==5){f.Feed("ERROR UNKNOWN_COMMAND_OR_ARGUMENTS");f.UntilEnvironment([&]{return !f.commands.IsPending();},"MCU error clears environment wait");}
        f.commands.Tick(GetTickCount64());
        Check(!f.data.environmentAwaitingAck&&f.data.environmentPendingCommand.IsEmpty(),"failure cancels environment transaction");
        f.Feed("ENV_ACK,SET,30.0,65.0,35.0,80.0");f.Feed("ENV,1,2,4000,30.0,65.0,WARNING,0,1");
        std::this_thread::sleep_for(std::chrono::milliseconds(10));f.PumpEnvironment();
        Check(f.data.environmentApplyNotice.Find(L"적용 확인(일치 ACK)")<0,"late ACK or measurements cannot fake setting success");
        Check(f.Count("ENV_SET,30.0,65.0,35.0,80.0")==1,"no automatic resend after failure");
        Check(!f.commands.CanApplyEnvironment(),"uncertain request requires explicit reconnect");
    }
    EnvironmentFixture stopped;stopped.ReadyEnvironment();
    {std::lock_guard<std::mutex> l(stopped.memory->mutex);stopped.memory->atGate=false;stopped.memory->gateRead=true;}
    stopped.UntilEnvironment([&]{std::lock_guard<std::mutex> l(stopped.memory->mutex);return stopped.memory->atGate;},"park writer before ENV");
    const auto prior=stopped.memory->Writes();Check(stopped.commands.ApplyEnvironmentThresholds(30,65,35,80),"queued ENV before STOP");
    Check(stopped.commands.Submit(L"AUTO_STOP"),"STOP cancels unsent ENV");
    {std::lock_guard<std::mutex> l(stopped.memory->mutex);stopped.memory->gateRead=false;stopped.memory->gate.notify_all();}
    stopped.UntilEnvironment([&]{return stopped.Wrote("!");},"STOP is next serial write");
    Check(stopped.memory->Writes()==prior+1&&!stopped.Wrote("ENV_SET,30.0,65.0,35.0,80.0"),"STOP discards unsent environment setting");
    Check(stopped.serial.SendLine(L"ENV_SET,30.0,65.0,35.0,80.0"),"after priority STOP write transport permits environment-only settings");
    Check(!stopped.serial.SendLine(L"START"),"environment allowance does not release STOP transport latch");
    EnvironmentFixture changed;changed.ReadyEnvironment();
    {std::lock_guard<std::mutex> l(changed.memory->mutex);changed.memory->atGate=false;changed.memory->gateRead=true;}
    changed.UntilEnvironment([&]{std::lock_guard<std::mutex> l(changed.memory->mutex);return changed.memory->atGate;},"park writer before state change");
    Check(changed.commands.ApplyEnvironmentThresholds(30,65,35,80),"queued ENV state-change fixture");
    changed.data.SetSerialLink(false,changed.serial.Generation());changed.commands.Tick(GetTickCount64());
    {std::lock_guard<std::mutex> l(changed.memory->mutex);changed.memory->gateRead=false;changed.memory->gate.notify_all();}
    std::this_thread::sleep_for(std::chrono::milliseconds(10));changed.PumpEnvironment();
    Check(!changed.Wrote("ENV_SET,30.0,65.0,35.0,80.0")&&!changed.data.environmentAwaitingAck,"connection change cancels unsent ENV without retry");
}

static void DuringLiveInspection(){
    EnvironmentFixture f;f.ReadyEnvironment();f.Live();
    f.Feed("STATE=WAIT_TOP_RESULT SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=0");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN");
    f.UntilEnvironment([&]{return f.data.machine.requestContext.valid;},"live TOP inspection context");
    const auto top=f.data.machine.requestContext;f.serial.ArmInspection(top);
    Check(f.commands.ApplyEnvironmentThresholds(29,64,36,81),"environment change during actual inspection wait");f.EnvironmentWritten();
    const auto pings=f.Count("PING "+f.session);
    f.commands.Tick(f.data.environmentSentTick+1001);
    f.UntilEnvironment([&]{return f.Count("PING "+f.session)>pings;},"environment ACK wait preserves LIVE PING");
    Check(f.commands.IsPending()&&f.commands.Last().command==L"ENV_SET,29.0,64.0,36.0,81.0","heartbeat never overwrites environment transaction");
    Check(f.serial.SendInspectionResult(top,"TOP_RESULT F02_CASE 1 1 MCP3008 PASS"),"typed TOP result independent of environment single-flight slot");
    f.UntilEnvironment([&]{return f.Wrote("TOP_RESULT F02_CASE 1 1 MCP3008 PASS");},"TOP result not held for environment ACK");
    f.Feed("STATE=SEEK_SIDE SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=128");
    f.UntilEnvironment([&]{return f.data.machine.reportedMcuState==L"SEEK_SIDE";},"process state changes while environment pending");
    f.Feed("ENV_ACK,SET,29.0,64.0,36.0,81.0");
    f.UntilEnvironment([&]{return !f.commands.IsPending();},"environment ACK after process transition");
    Check(f.data.environmentThresholdsConfirmed&&f.data.machine.reportedMcuState==L"SEEK_SIDE"&&f.data.machine.mcuPassage==1&&
        !f.data.machine.stopRequested&&!f.Wrote("!"),"environment apply neither stops nor replaces live process state");
    f.Feed("STATE=WAIT_SIDE_RESULT SESSION=F02_CASE PASSAGE=1 MOTOR_PWM=0");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=2 VIEW=SIDE_LEFT_RIGHT PRODUCT=MCP3008");
    f.UntilEnvironment([&]{return f.data.machine.requestContext.valid&&f.data.machine.requestContext.request==2;},"SIDE request after TOP environment save");
    const auto side=f.data.machine.requestContext;f.serial.ArmInspection(side);
    Check(f.commands.ApplyEnvironmentThresholds(30,64,36,81),"new environment save during SIDE inspection");f.EnvironmentWritten();
    Check(f.serial.SendInspectionResult(side,"SIDE_RESULT F02_CASE 1 2 PASS PASS"),"SIDE result can be queued before environment ACK");
    f.UntilEnvironment([&]{return f.Wrote("SIDE_RESULT F02_CASE 1 2 PASS PASS");},"SIDE result transmitted before environment ACK");
    f.Feed("ENV_ACK,SET,30.0,64.0,36.0,81.0");f.UntilEnvironment([&]{return !f.commands.IsPending();},"SIDE environment save ACK");
    Check(f.data.environmentConfirmed[0]==30&&!f.Wrote("!"),"SIDE PASS transmission does not become equipment STOP");
    f.serial.ArmInspection(side);
    {std::lock_guard<std::mutex> l(f.memory->mutex);f.memory->atGate=false;f.memory->gateRead=true;}
    f.UntilEnvironment([&]{std::lock_guard<std::mutex> l(f.memory->mutex);return f.memory->atGate;},"park live writer before environment and result");
    const auto resultCount=f.Count("SIDE_RESULT F02_CASE 1 2 PASS PASS");
    Check(f.commands.ApplyEnvironmentThresholds(31,64,36,81),"queue environment before live STOP");
    Check(f.serial.SendInspectionResult(side,"SIDE_RESULT F02_CASE 1 2 PASS PASS"),"queue SIDE result before live STOP");
    Check(f.commands.Submit(L"AUTO_STOP"),"STOP preempts both setting and inspection result");
    {std::lock_guard<std::mutex> l(f.memory->mutex);f.memory->gateRead=false;f.memory->gate.notify_all();}
    f.UntilEnvironment([&]{return f.Wrote("!");},"priority STOP after combined queue");
    Check(!f.Wrote("ENV_SET,31.0,64.0,36.0,81.0")&&f.Count("SIDE_RESULT F02_CASE 1 2 PASS PASS")==resultCount&&
        !f.data.environmentThresholdsConfirmed&&f.data.machine.stopRequested,"STOP discards unsent environment and SIDE result and invalidates outcome");
}

static void StoppedAndConfirmationLifetime(){
    EnvironmentFixture f;f.ReadyEnvironment();Check(f.commands.Submit(L"AUTO_STOP"),"explicit STOP fixture");f.Written();
    f.Feed("STATE=STOPPED SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=0");
    f.Feed("HALT REASON=USER_BANG REQUEST_INVALIDATED=0 PHYSICAL_STOP=UNMEASURED");
    f.UntilEnvironment([&]{return f.commands.Last().phase==L"HALT_REPORTED";},"STOP received before environment change");
    f.data.machine.estopSupported=f.data.machine.estopKnown=f.data.machine.estopOpen=f.data.machine.estopLatched=true;
    const auto stops=f.Count("!");
    Check(f.commands.ApplyEnvironmentThresholds(30,65,35,80),"explicit environment save while already STOPPED and NC open");f.EnvironmentWritten();
    f.commands.Tick(GetTickCount64());
    Check(f.commands.IsPending()&&f.Count("!")==stops,"environment pending under NC does not cause another AUTO_STOP");
    f.Feed("ENV_ACK,SET,30.0,65.0,35.0,80.0");f.UntilEnvironment([&]{return !f.commands.IsPending();},"stopped environment save exact ACK");
    Check(f.data.environmentThresholdsConfirmed&&f.data.machine.stopRequested&&f.data.machine.reportedMcuState==L"STOPPED"&&
        f.data.machine.estopOpen&&f.data.machine.estopLatched&&!f.commands.CanSubmit(L"AUTO_START")&&!f.serial.SendLine(L"START"),
        "environment save preserves STOP and NC state and all motion locks");
    Check(!f.Wrote("RESUME")&&!f.Wrote("CLEAR")&&!f.Wrote("HOME1")&&!f.Wrote("HOME2")&&!f.Wrote("START"),"saving thresholds performs no recovery or motion");
    f.Feed("ENV_READY,DHT11,MEGA_INTEGRATED,115200");
    f.UntilEnvironment([&]{return !f.data.environmentThresholdsConfirmed;},"ENV_READY invalidates confirmed values");
    Check(f.data.EnvironmentAppliedThresholdsText().Find(L"미확인")>=0&&f.data.environmentApplyNotice.Find(L"일치 ACK")<0,"old successful ACK not shown as current after reboot");
    f.Feed("ENV_ACK,SET,30.0,65.0,35.0,80.0");std::this_thread::sleep_for(std::chrono::milliseconds(10));f.PumpEnvironment();
    Check(!f.data.environmentThresholdsConfirmed,"stray old ACK after ready cannot establish values");
    f.Feed("ENV,1,1,2000,25.8,40.0,NORMAL,0,1");
    f.UntilEnvironment([&]{return f.data.environmentLastReceivedTick!=0;},"fresh environment after ready");
    Check(f.commands.ApplyEnvironmentThresholds(31,66,37,82),"new explicit save after reboot");f.EnvironmentWritten();
    f.Feed("ENV_ACK,SET,31.0,66.0,37.0,82.0");f.UntilEnvironment([&]{return !f.commands.IsPending();},"new save ACK");
    f.data.SetSerialLink(false,f.serial.Generation());
    Check(!f.data.environmentThresholdsConfirmed&&f.data.EnvironmentAppliedThresholdsText().Find(L"미확인")>=0,"disconnect invalidates confirmed settings without overwriting editor");
    Check(f.data.environmentPreviewWarnTemp==31&&f.Count("ENV_SET,31.0,66.0,37.0,82.0")==1,"input values retained but never auto applied");
}

int wmain(){try{Measurements();Settings();CancelAndTimeout();DuringLiveInspection();StoppedAndConfirmationLifetime();
    std::cout<<"PASS "<<checks<<" environment assertions; MemoryChannel only; no COM/camera/API/device use\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<"\n";return 1;}}
