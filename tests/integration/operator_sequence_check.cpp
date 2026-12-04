#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"
using Action=CCommandManager::OperatorAction;
static void ReportDone(ControlFixture& f){
    f.Until([&]{return f.commands.Last().phase==L"REPORT_RECEIVED";},"sequence command report");
}
static void Ack(ControlFixture& f,const std::string& echo,const std::string& state="IDLE",const std::string& mode="BENCH",
    bool h1=true,bool h2=true,unsigned phase=0,bool ready=true,bool latch=false,const std::string& link="NONE",unsigned passage=0){
    std::cout<<"ACK "<<CStringA(f.commands.Last().command).GetString()<<" -> "<<state<<" "<<mode<<std::endl;
    f.Written();if(!echo.empty())f.Feed(echo);
    if(echo.rfind("OPERATOR_EMPTY_ACK ",0)==0)f.Feed("STATE=IDLE SESSION="+f.session+" PASSAGE=0 MOTOR_PWM=0");
    f.Report(state,mode,h1,h2,phase,ready,latch,link,passage);ReportDone(f);
    f.commands.Tick(GetTickCount64());
}
static void StartedStatus(ControlFixture& f,const std::string& state,const std::string& mode,unsigned phase=0,bool ready=true,bool latch=false,const std::string& link="NONE",unsigned passage=0){
    Ack(f,"",state,mode,true,true,phase,ready,latch,link,passage);
}
static void Prepare(){
    ControlFixture f;f.Report("IDLE","BENCH",false,false,0,true,false,"NONE",0,0,"BENCH_LOCAL");f.Prepared();
    Check(!f.commands.BeginOperatorAction(Action::Prepare,false,L"F02_CASE"),"HOME physical confirmation required");
    Check(!f.commands.BeginOperatorAction(Action::Prepare,true,L"BAD VALUE"),"workflow session validation");
    Check(f.commands.BeginOperatorAction(Action::Prepare,true,L"F02_CASE"),"explicit prepare begins");
    Check(f.commands.IsPending()&&f.data.HasPendingCommand(),"workflow owns command slot");
    Check(!f.commands.Submit(L"HOME2"),"individual commands cannot interleave sequence");
    f.Written();f.Report("IDLE","BENCH",false,false,0,true,false,"NONE",0,0,"BENCH_LOCAL");ReportDone(f);f.commands.Tick(GetTickCount64());
    Check(f.commands.Last().command==L"SESSION F02_CASE","prepare SESSION first");
    Ack(f,"SESSION=F02_CASE: use a fresh non-reused session name after reset; same-session counters retained","IDLE","BENCH",false,false);
    Check(f.commands.Last().command==L"HOME1","missing HOME1 requested");
    Ack(f,"S1 TARGET_CMD=180 SPEED_CMD_DPS=220 FIRST_TARGET=1","IDLE","BENCH",true,false);
    Check(f.commands.Last().command==L"HOME2","HOME2 after HOME1 report");
    Ack(f,"S2 TARGET_CMD=0 SPEED_CMD_DPS=220 FIRST_TARGET=1");
    Check(f.commands.Last().command==L"MODE LIVE","LIVE after both HOME_READY");
    Ack(f,"MODE=LIVE","IDLE","LIVE");
    Check(f.commands.OperatorActionActive(),"MODE response alone is not PONG");
    f.Feed("PONG SESSION=F02_CASE");f.Until([&]{return f.data.machine.lastPongTick!=0;},"workflow PONG");
    f.commands.Tick(GetTickCount64());
    Check(!f.commands.OperatorActionActive()&&!f.commands.IsPending(),"prepare finishes after PONG");
    Check(!f.Wrote("START"),"prepare never START");
    auto h1=f.Count("HOME1"),h2=f.Count("HOME2"),sessions=f.Count("SESSION F02_CASE");
    Check(f.commands.BeginOperatorAction(Action::Prepare,true,L"UNUSED_NEW"),"reuse explicit ready state");
    Ack(f,"","IDLE","LIVE");
    Check(!f.commands.OperatorActionActive(),"already ready skips all actuation");
    Check(f.Count("HOME1")==h1&&f.Count("HOME2")==h2&&f.Count("SESSION F02_CASE")==sessions,"no repeated HOME/session");
}
static void Next(bool auxiliary){
    ControlFixture f;f.Bind();f.Report("WAIT_CLEAR","BENCH",true,true,auxiliary?6:0,!auxiliary,false,auxiliary?"AUX_COMPLETED":"NONE",1);f.Prepared();
    Check(!f.commands.BeginOperatorAction(Action::NextInspection,false),"empty physical confirmation required");
    Check(f.commands.BeginOperatorAction(Action::NextInspection,true),"next inspection request");
    StartedStatus(f,"WAIT_CLEAR","BENCH",auxiliary?6:0,!auxiliary,false,auxiliary?"AUX_COMPLETED":"NONE",1);
    if(auxiliary){Check(f.commands.Last().command==L"VERIFYEMPTY","aux empty first");Ack(f,"OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART","WAIT_CLEAR","BENCH",true,true,0,true,false,"EMPTY_CONFIRMED",1);}
    else Check(f.Count("VERIFYEMPTY")==0,"normal main omits VERIFYEMPTY");
    Check(f.commands.Last().command==L"CLEAR","completed path CLEAR");
    Ack(f,"OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE=1; not an automatic exit sensor");
    Check(!f.commands.OperatorActionActive(),"CLEAR IDLE completes next preparation");
    Check(!f.Wrote("START")&&!f.Wrote("RESUME"),"next preparation never START/RESUME");
}
static void Recovery(bool live){
    ControlFixture f;f.Bind();
    f.data.MarkSerialStopRequested();f.Report("STOPPED",live?"LIVE":"BENCH",true,true,7,false,true,"CANCELLED",1);f.Prepared();
    Check(f.commands.BeginOperatorAction(Action::Recover,true),"explicit recovery only after physical confirmation");
    StartedStatus(f,"STOPPED",live?"LIVE":"BENCH",7,false,true,"CANCELLED",1);
    if(live){Check(f.commands.Last().command==L"BENCH","cancelled LIVE switches through BENCH");Ack(f,"HALT REASON=BENCH_MANUAL_TAKEOVER REQUEST_INVALIDATED=0 PHYSICAL_STOP=UNMEASURED","STOPPED","BENCH",true,true,7,false,true,"CANCELLED",1);}
    Check(f.commands.Last().command==L"VERIFYEMPTY","cancelled auxiliary requires operator verify");
    Ack(f,"OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART","STOPPED","BENCH",true,true,0,false,true,"EMPTY_CONFIRMED",1);
    Check(f.commands.Last().command==L"RESUME","recovery RESUME follows verify acknowledgement");
    Ack(f,"BENCH_RETRY_READY: operator checked product/device; no automatic motion; old AUTO stays aborted","STOPPED","BENCH",true,true,0,true,false,"EMPTY_CONFIRMED",1);
    Check(f.commands.Last().command==L"CLEAR","recovery CLEAR follows RESUME report");
    Ack(f,"OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE=1; not an automatic exit sensor");
    Check(!f.commands.OperatorActionActive()&&!f.data.machine.stopRequested,"explicit clear unlock");
    Check(!f.Wrote("HOME1")&&!f.Wrote("HOME2")&&!f.Wrote("MODE LIVE")&&!f.Wrote("START"),"recovery never HOME/LIVE/START");
}
static void AbortCases(){
    for(int scenario=0;scenario<5;++scenario){
        ControlFixture f;f.Bind(false,false);Check(f.commands.BeginOperatorAction(Action::Prepare,true,L"F02_CASE"),"abort fixture begin");
        StartedStatus(f,"IDLE","BENCH"); // refreshed ready homes; requests MODE LIVE
        f.Written();
        if(scenario==0)f.Feed("REJECT RESUME: NC ESTOP input still OPEN");
        if(scenario==1)f.commands.Tick(GetTickCount64()+4000);
        if(scenario==2)f.data.SetSerialLink(false,f.serial.Generation());
        if(scenario==3)f.Feed("MAIN_SORTING_TEST v1.4 | MAIN_AUX_INTEGRATION v0.3");
        if(scenario==4)Check(f.commands.Submit(L"AUTO_STOP"),"STOP preempts sequence");
        if(scenario==0||scenario==3)f.Until([&]{return !f.data.machine.externalSessionConfirmed||f.commands.Last().phase==L"REJECTED";},"abort report");
        f.commands.Tick(GetTickCount64());f.commands.Tick(GetTickCount64());
        Check(!f.commands.OperatorActionActive(),"failure cancels orchestration");
        Check(!f.Wrote("START")&&!f.Wrote("RESUME")&&!f.Wrote("CLEAR"),"failure never chains movement/recovery");
    }
    ControlFixture partial;partial.Bind();Check(partial.commands.BeginOperatorAction(Action::Prepare,true),"partial STATUS begin");partial.Written();
    partial.Feed("STATUS STATE=IDLE MODE=BENCH SESSION=F02_CASE PASSAGE=0 REQUEST=0");
    std::this_thread::sleep_for(std::chrono::milliseconds(20));partial.Pump();partial.commands.Tick(GetTickCount64());
    Check(partial.commands.Last().command==L"STATUS"&&partial.commands.OperatorActionActive(),"partial STATUS cannot advance");
    Check(!partial.Wrote("MODE LIVE"),"no next command on header only");
}
static void EnvironmentChecks(){
    CDataManager d;const auto now=GetTickCount64();
    Check(d.environmentHistory.Samples().empty(),"no synthetic environment samples");
    Check(!d.ApplyEnvironmentLine("ENV,1,1,2000,nan,40.0,NORMAL,0,1",now),"invalid ENV rejected");
    Check(d.ApplyEnvironmentLine("ENV,1,1,2000,25.8,40.0,NORMAL,0,1",now),"validated ENV received");
    Check(d.environmentHistory.Samples().size()==1&&d.environmentLastReceivedTick==now,"actual ENV history timestamp");
    d.ApplyEnvironmentLine("ENV,1,1,2000,25.8,40.0,NORMAL,0,1",now+1);
    Check(d.environmentHistory.Samples().size()==1&&d.environmentLastReceivedTick==now,"replayed ENV cannot refresh freshness");
    d.SetSerialLink(false,2);Check(d.environmentLastReceivedTick==0,"disconnect invalidates environment freshness");
}
static void EstopAndHeartbeat(){
    ControlFixture f;f.Bind();f.data.MarkSerialStopRequested();f.Report("FAULT","BENCH",true,true,7,false,true,"CANCELLED",1);f.Prepared();
    Check(f.commands.BeginOperatorAction(Action::Recover,true),"ESTOP recovery fixture");
    StartedStatus(f,"FAULT","BENCH",7,false,true,"CANCELLED",1);
    Ack(f,"OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART","FAULT","BENCH",true,true,0,false,true,"EMPTY_CONFIRMED",1);
    Check(f.commands.Last().command==L"RESUME","actual RESUME before NC rejection");f.Written();
    f.Feed("REJECT RESUME: NC ESTOP input still OPEN");f.Until([&]{return f.commands.Last().phase==L"REJECTED";},"NC reject received");
    f.commands.Tick(GetTickCount64());Check(!f.commands.OperatorActionActive()&&!f.Wrote("CLEAR")&&f.data.machine.stopRequested,"ESTOP rejection never CLEAR or unlock");
    ControlFixture ping;ping.Bind();Check(ping.commands.BeginOperatorAction(Action::Prepare,true),"prepare heartbeat fixture");
    StartedStatus(ping,"IDLE","BENCH");Ack(ping,"MODE=LIVE","IDLE","LIVE");
    ping.commands.Tick(GetTickCount64()+2600);ping.Until([&]{return ping.Wrote("!");},"missing PONG -> priority STOP");
    Check(!ping.commands.OperatorActionActive()&&!ping.Wrote("START"),"missing heartbeat aborts preparation");
    ControlFixture home;home.Bind(false,false);Check(home.commands.BeginOperatorAction(Action::Prepare,true),"HOME STOP fixture");
    Ack(home,"","IDLE","BENCH",false,false);Check(home.commands.Last().command==L"HOME1","HOME1 pending fixture");home.Written();
    Check(home.commands.Submit(L"AUTO_STOP"),"STOP during HOME pending");home.Feed("S1 TARGET_CMD=180 SPEED_CMD_DPS=220 FIRST_TARGET=0");home.Report();
    home.Prepared();home.commands.Tick(GetTickCount64());
    Check(!home.commands.OperatorActionActive()&&!home.Wrote("HOME2")&&!home.Wrote("MODE LIVE"),"late HOME report never restarts sequence");
}
static void QualityChecks(){
    CQualityMonitor q;QualitySummary summary;
    QualityCard label;label.componentType=L"MCP3008";label.code=L"MCP_LABEL_MISSING";label.label=L"라벨 누락";
    label.validCount=100;label.defectCount=3;label.rate=3.0;label.hasCounts=label.hasRate=true;
    label.level=QualityLevel::Normal;
    QualityCard pins; pins.componentType=L"MCP3008";pins.code=L"MCP_PIN_MISSING";pins.label=L"핀 누락";
    pins.validCount=99;pins.defectCount=5;pins.rate=5.05;pins.hasCounts=pins.hasRate=true;
    pins.level=QualityLevel::Collecting;
    summary.cards={label,pins};summary.generatedAt=L"2026-10-24T00:00:00Z";
    Check(!q.ApplySummary(summary,1,1,100),"API health alone cannot publish server quality summary");
    q.Begin(1);
    Check(q.ApplySummary(summary,1,1,100),"server-owned summary snapshot received");
    Check(q.Cards()[0].level==QualityLevel::Normal&&q.Cards()[1].level==QualityLevel::Collecting,
        "server levels retained without local threshold or minimum-sample recalculation");
    Check(q.Cards()[0].defectCount==3&&q.Cards()[2].level==QualityLevel::Unavailable,
        "server counts retained and absent metric stays unavailable");
    QualityNotice notice;
    Check(!q.TryPop(notice)&&q.UnreadCount()==0,"summary alone cannot fabricate a quality alert");
    Check(!q.ApplySummary(summary,1,1,101)&&!q.ApplySummary(summary,0,2,101),
        "duplicate summary and foreign generation rejected");
    QualitySummary duplicate=summary;duplicate.cards.push_back(label);
    Check(!q.ApplySummary(duplicate,1,2,101),"duplicate server metric rejected atomically");

    QualityNotice serverAlert;serverAlert.id=L"QA-SERVER-1";serverAlert.code=label.code;
    serverAlert.componentType=label.componentType;serverAlert.label=label.label;
    serverAlert.status=L"OPEN";serverAlert.severity=L"WARNING";serverAlert.level=QualityLevel::Caution;
    serverAlert.validCount=100;serverAlert.defectCount=3;serverAlert.rate=3.0;
    serverAlert.hasCounts=serverAlert.hasRate=true;
    QualityAlertList alerts;alerts.items.push_back(serverAlert);
    Check(q.ApplyAlerts(alerts,1,1,102)&&q.AlertsFresh(),"authoritative OPEN alert list received");
    Check(q.TryPop(notice)&&notice.id==serverAlert.id&&q.UnreadCount()==1,"server alert queues one notification");
    Check(q.ApplyAlerts(alerts,1,2,103)&&!q.TryPop(notice),"repeated OPEN list does not repeat notification");
    Check(!q.ApplyAlerts(alerts,1,2,103)&&!q.ApplyAlerts(alerts,2,3,103),
        "replayed alerts and foreign connection rejected");
    Check(q.BeginAcknowledge(serverAlert.id)&&q.AckPending(serverAlert.id),"explicit acknowledgement waits for server");
    Check(!q.BeginAcknowledge(serverAlert.id)&&q.UnreadCount()==1,
        "duplicate acknowledgement blocked and OS request does not remove alert");
    q.CompleteAcknowledge(serverAlert.id,false,L"HTTP acknowledgement failed");
    Check(q.UnreadCount()==1&&!q.AckPending(serverAlert.id)&&!q.AckError(serverAlert.id).IsEmpty(),
        "failed server acknowledgement retains alert and error");
    Check(q.BeginAcknowledge(serverAlert.id),"failed acknowledgement permits explicit retry");
    q.CompleteAcknowledge(serverAlert.id,true,L"");
    Check(q.UnreadCount()==0&&q.Cards()[0].defectCount==3,
        "validated server acknowledgement removes alert without changing quality counts");

    alerts.items[0].severity=L"INSPECTION_REQUEST";alerts.items[0].level=QualityLevel::InspectionRequested;
    Check(q.ApplyAlerts(alerts,1,3,104)&&q.TryPop(notice)&&notice.severity==L"INSPECTION_REQUEST",
        "server severity escalation creates one new notification");
    q.FailAlerts(L"HTTP timeout",105);q.FailSummary(L"HTTP timeout",105);
    Check(!q.AlertsFresh()&&!q.SummaryFresh()&&q.HasSummary()&&q.Cards()[0].defectCount==3,
        "failed queries mark last values stale without erasing server evidence");
    Check(!q.TryPop(notice)&&!q.BeginAcknowledge(serverAlert.id),"stale alerts cannot notify or acknowledge");
    Check(q.StatusText().Find(L"마지막 수신값")>=0&&q.SummaryStatusText().Find(L"마지막 수신값")>=0,
        "failed-query UI identifies retained values as historical");
    q.Begin(2);
    Check(q.ApplyAlerts(alerts,2,1,106)&&!q.TryPop(notice),
        "same-source reconnect retains alert notification watermark");
    Check(q.BeginAcknowledge(serverAlert.id),"reconnected fresh alert allows explicit acknowledgement");
    q.Stop(3);q.CompleteAcknowledge(serverAlert.id,true,L"");
    Check(!q.AlertsFresh()&&!q.SummaryFresh()&&q.UnreadCount()==1&&!q.AckPending(serverAlert.id),
        "stop cancels pending acknowledgement and retains historical alert");
    Check(!q.ApplyAlerts(alerts,2,2,107)&&!q.ApplySummary(summary,2,2,107),
        "late results after stopped reader cannot restore current quality");
    q.ResetSource();
    Check(!q.HasSummary()&&q.UnreadCount()==0&&q.Cards()[0].level==QualityLevel::Unavailable,
        "changing source clears previous server quality snapshot");
}
static void LostEmptyAck(){
    ControlFixture f;f.Bind();f.data.MarkSerialStopRequested();
    f.Report("STOPPED","BENCH",true,true,0,false,true,"EMPTY_CONFIRMED",1);f.Prepared();
    Check(!f.data.machine.operatorEmptyConfirmed,"lost ACK is not fabricated from AUX_IDLE");
    Check(f.commands.BeginOperatorAction(Action::Recover,true),"operator explicit recovery after lost empty ACK");
    StartedStatus(f,"STOPPED","BENCH",0,false,true,"EMPTY_CONFIRMED",1);
    Check(f.commands.Last().command==L"BENCH","existing BENCH creates a new cancelled context");
    Ack(f,"HALT REASON=BENCH_MANUAL_TAKEOVER REQUEST_INVALIDATED=0 PHYSICAL_STOP=UNMEASURED","STOPPED","BENCH",true,true,7,false,true,"CANCELLED",1);
    Check(f.commands.Last().command==L"VERIFYEMPTY"&&!f.Wrote("RESUME"),"fresh empty ACK required after BENCH");
    Ack(f,"OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART","STOPPED","BENCH",true,true,0,false,true,"EMPTY_CONFIRMED",1);
    Check(f.commands.Last().command==L"RESUME","RESUME only after new empty acknowledgement");
    f.commands.Submit(L"AUTO_STOP");
}
static void PrepareAfterStop(){
    ControlFixture f;f.Bind(false,false);f.data.MarkSerialStopRequested();
    f.Report("STOPPED","LIVE",false,false,7,false,true,"CANCELLED",1);f.Prepared();
    Check(f.commands.CanBeginOperatorAction(Action::Prepare),"one Prepare action is available for stopped recovery");
    Check(!f.commands.BeginOperatorAction(Action::Prepare,false,L"UNUSED"),"Prepare recovery requires explicit empty-path and HOME confirmation");
    Check(f.commands.BeginOperatorAction(Action::Prepare,true,L"UNUSED"),"explicit Prepare may recover and prepare");
    Ack(f,"","STOPPED","LIVE",false,false,7,false,true,"CANCELLED",1);
    Check(f.commands.Last().command==L"BENCH","Prepare recovery retains original BENCH first");
    Ack(f,"HALT REASON=BENCH_MANUAL_TAKEOVER REQUEST_INVALIDATED=0 PHYSICAL_STOP=UNMEASURED","STOPPED","BENCH",false,false,7,false,true,"CANCELLED",1);
    Check(f.commands.Last().command==L"VERIFYEMPTY","Prepare does not skip confirmed empty-path recovery");
    Ack(f,"OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART","STOPPED","BENCH",false,false,0,false,true,"EMPTY_CONFIRMED",1);
    Check(f.commands.Last().command==L"RESUME","Prepare RESUME follows explicit VERIFYEMPTY ACK");
    Ack(f,"BENCH_RETRY_READY: operator checked product/device; no automatic motion; old AUTO stays aborted","STOPPED","BENCH",false,false,0,true,false,"EMPTY_CONFIRMED",1);
    Check(f.commands.Last().command==L"CLEAR","Prepare CLEAR follows actual RESUME report");
    Ack(f,"OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE=1; not an automatic exit sensor","IDLE","BENCH",false,false);
    Check(f.commands.OperatorActionActive()&&!f.data.machine.stopRequested,"Prepare waits for IDLE recovery before continuing");
    f.commands.Tick(GetTickCount64());
    Check(f.commands.Last().command==L"HOME1","only missing HOME1 begins after recovery");
    Ack(f,"S1 TARGET_CMD=180 SPEED_CMD_DPS=220 FIRST_TARGET=0","IDLE","BENCH",true,false);
    Check(f.commands.Last().command==L"HOME2","missing HOME2 follows its own actual report");
    Ack(f,"S2 TARGET_CMD=0 SPEED_CMD_DPS=220 FIRST_TARGET=0");
    Check(f.commands.Last().command==L"MODE LIVE","Prepare returns to LIVE after recovery and both homes");
    Ack(f,"MODE=LIVE","IDLE","LIVE");
    f.Feed("PONG SESSION=F02_CASE");f.Until([&]{return f.data.machine.lastPongTick!=0;},"Prepare recovery LIVE PONG");
    f.commands.Tick(GetTickCount64());
    Check(!f.commands.OperatorActionActive()&&f.data.machine.homeReady[0]&&f.data.machine.homeReady[1],"one Prepare completes ordered recovery and readiness");
    Check(f.Count("HOME1")==1&&f.Count("HOME2")==1&&!f.Wrote("START"),"Prepare never duplicates HOME or starts continuous run");

    ControlFixture rejected;rejected.Bind();rejected.data.MarkSerialStopRequested();
    rejected.Report("FAULT","BENCH",true,true,7,false,true,"CANCELLED",1);rejected.Prepared();
    Check(rejected.commands.BeginOperatorAction(Action::Prepare,true,L"UNUSED"),"Prepare recovery rejection fixture");
    StartedStatus(rejected,"FAULT","BENCH",7,false,true,"CANCELLED",1);
    rejected.Written();rejected.Feed("REJECT VERIFYEMPTY: actual path not clear");
    rejected.Until([&]{return !rejected.commands.IsPending()||rejected.commands.Last().phase==L"REJECTED";},"recovery rejected before HOME");
    rejected.commands.Tick(GetTickCount64());
    Check(!rejected.commands.OperatorActionActive()&&!rejected.Wrote("RESUME")&&!rejected.Wrote("CLEAR")&&
        !rejected.Wrote("HOME1")&&!rejected.Wrote("MODE LIVE")&&!rejected.Wrote("START"),"rejected Prepare recovery issues no later recovery or motion commands");
    auto& s=rejected.data.machine;s.estopSupported=s.estopKnown=s.estopOpen=s.estopLatched=true;s.estopTick=GetTickCount64();
    Check(!rejected.commands.CanBeginOperatorAction(Action::Prepare),"open NC cannot be bypassed by merged Prepare button");

    ControlFixture retained;retained.Bind();
    Check(retained.commands.Submit(L"AUTO_STOP"),"retained STOP latch fixture");retained.Written();
    retained.Feed("HALT REASON=USER_STOP REQUEST_INVALIDATED=0 PHYSICAL_STOP=UNMEASURED");
    retained.Until([&]{return !retained.commands.IsPending();},"retained STOP actual HALT report");
    Check(retained.commands.Last().phase==L"HALT_REPORTED","priority STOP completion remains distinct from ordinary command completion");
    retained.Report();retained.Prepared();
    Check(retained.data.machine.stopRequested&&!retained.serial.SendLine(L"START"),"fresh MCU IDLE cannot release retained PC or transport STOP latch");
    Check(retained.commands.BeginOperatorAction(Action::Prepare,true,L"UNUSED"),"Prepare remains available with retained STOP latch and fresh IDLE");
    StartedStatus(retained,"IDLE","BENCH");
    Check(retained.commands.Last().command==L"BENCH","retained latch Prepare reestablishes MCU cancellation before recovery");
    Ack(retained,"HALT REASON=BENCH_MANUAL_TAKEOVER REQUEST_INVALIDATED=0 PHYSICAL_STOP=UNMEASURED","STOPPED","BENCH",true,true,7,false,true,"CANCELLED",1);
    Ack(retained,"OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 NO_AUTOMATIC_RESTART","STOPPED","BENCH",true,true,0,false,true,"EMPTY_CONFIRMED",1);
    Ack(retained,"BENCH_RETRY_READY: operator checked product/device; no automatic motion; old AUTO stays aborted","STOPPED","BENCH",true,true,0,true,false,"EMPTY_CONFIRMED",1);
    Ack(retained,"OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE=1; not an automatic exit sensor");
    retained.commands.Tick(GetTickCount64());
    Check(!retained.data.machine.stopRequested&&retained.commands.Last().command==L"MODE LIVE", "retained latch clears only after successful explicit ordered recovery");
    Check(!retained.Wrote("START")&&!retained.Wrote("HOME1")&&!retained.Wrote("HOME2"),"retained latch readiness never starts or repeats already prepared HOME");
    retained.commands.Submit(L"AUTO_STOP");
}
int wmain(){try{Prepare();Next(false);Next(true);Recovery(false);Recovery(true);AbortCases();EstopAndHeartbeat();EnvironmentChecks();QualityChecks();LostEmptyAck();PrepareAfterStop();
    std::cout<<"PASS "<<checks<<" operator sequence assertions; MemoryChannel only; no actual devices\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<"\n";return 1;}}
