#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"
#include "../../mfc/ManufacturingHMI/Models/ManualControlProtocol.h"
void ManualStatus(ControlFixture& f,unsigned token,bool active,const char* result="READY",const char* kind="IDLE",int s1=180,int s2=0,int s3=5){
    f.Feed("MANUAL_STATUS V=1 SESSION="+f.session+" TOKEN="+std::to_string(token)+" ACTIVE="+(active?"1":"0")+
        " KIND="+kind+" RESULT="+result+" S1="+std::to_string(s1)+" S2="+std::to_string(s2)+" S3="+std::to_string(s3)+" MAX_MS=5000");
}
void Capable(ControlFixture& f){f.Bind();ManualStatus(f,0,false);f.Until([&]{return f.data.machine.manualProtocol;},"manual capability");}
unsigned Begin(ControlFixture& f,const wchar_t* payload){Check(f.commands.Submit(L"MANUAL",payload),"manual submit");f.Written();
    manual_control::Request r;Check(manual_control::Wire(CStringA(f.commands.Last().command).GetString(),r),"typed wire");
    Check(r.session==f.session&&r.token>0,"wire session/token");return r.token;}
void Ack(ControlFixture& f,unsigned token,const char* kind){f.Feed("MANUAL_ACK SESSION="+f.session+" TOKEN="+std::to_string(token)+" KIND="+kind);}
void Done(ControlFixture& f,unsigned token,const char* kind){f.Feed("MANUAL_DONE SESSION="+f.session+" TOKEN="+std::to_string(token)+" KIND="+kind+" PHYSICAL=UNMEASURED");}
int wmain(){try{
    for(const auto* bad:{"MAIN 0 300","MAIN 193 300","MAIN -1 10","MAIN 1 0","MAIN 1 5001","AUX -193 1","SERVO 4 90","SERVO 1 181","SERVO 1 -1","MAIN 128 100\nSTART","MAIN 128 100 EXTRA"}){
        manual_control::Request r;Check(!manual_control::Payload(bad,r),"invalid payload rejected");}
    for(const auto* good:{"MAIN 128 300","AUX -192 5000","SERVO 1 0","SERVO 2 180","SERVO 3 60"}){
        manual_control::Request r;Check(manual_control::Payload(good,r),"valid typed payload");}
    {ControlFixture f;f.Bind();Check(!f.commands.CanSubmit(L"MANUAL",L"MAIN 128 300"),"old firmware cannot enable manual UI");
     Check(!f.serial.SendLine(L"MANUAL FOREIGN 1 MAIN 128 300"),"transport foreign session");
     Check(!f.serial.SendLine(L"MANUAL F02_CASE 1 MAIN 128 300\nSTART"),"transport manual injection");}
    {ControlFixture f;Capable(f);auto token=Begin(f,L"MAIN 96 300");Check(f.Wrote("PING "+f.session),"PING queued before manual");
     Check(f.commands.IsPending(),"OS send not completion");
     Ack(f,token+1,"MAIN");Done(f,token+1,"MAIN");f.Report();f.Prepared();Check(f.commands.IsPending(),"wrong token cannot complete");
     Ack(f,token,"AUX");Done(f,token,"AUX");f.Report();f.Prepared();Check(f.commands.IsPending(),"wrong kind cannot complete");
     Ack(f,token,"MAIN");ManualStatus(f,token,true,"ACCEPTED","MAIN");f.Until([&]{return f.data.machine.manualActive;},"manual active");
     Check(!f.commands.CanSubmit(L"MANUAL",L"AUX 128 300")&&!f.commands.CanSubmit(L"AUTO_START"),"duplicate and AUTO blocked");
     Check(f.commands.CanSubmit(L"AUTO_STOP"),"STOP remains enabled during manual");
     Done(f,token,"MAIN");ManualStatus(f,token,false,"DONE","MAIN");f.Report();f.Done();
     Check(!f.data.machine.manualActive&&f.commands.Last().statusText.Find(L"물리 위치/정지/배출 완료 미확인")>=0,"manual report not a physical measurement");}
    {ControlFixture f;Capable(f);auto token=Begin(f,L"SERVO 3 60");Ack(f,token,"SERVO");Done(f,token,"SERVO");
     ManualStatus(f,token,false,"DONE","SERVO",180,0,5);f.Report();f.Prepared();Check(f.commands.IsPending(),"wrong servo target cannot complete");
     ManualStatus(f,token,false,"DONE","SERVO",180,0,60);f.Done();Check(f.data.machine.manualTarget[2]==60,"guide target reported");}
    {ControlFixture f;Capable(f);f.data.machine.mode=L"LIVE";Check(!f.commands.CanSubmit(L"MANUAL",L"MAIN 128 300"),"LIVE manual blocked");
     f.data.machine.mode=L"BENCH";f.data.machine.mcuPassage=1;Check(!f.commands.CanSubmit(L"MANUAL",L"SERVO 1 0"),"outstanding passage blocked");
     f.data.machine.mcuPassage=0;f.data.machine.auxPending=1;Check(!f.commands.CanSubmit(L"MANUAL",L"AUX -128 300"),"pending output blocked");}
    {ControlFixture f;Capable(f);auto token=Begin(f,L"AUX -128 300");Ack(f,token,"AUX");ManualStatus(f,token,true,"ACCEPTED","AUX");
     f.Until([&]{return f.data.machine.manualActive;},"aux active");Check(f.commands.Submit(L"AUTO_STOP"),"manual priority STOP");
     f.Until([&]{return f.Wrote("!");},"priority stop transmitted");
     Done(f,token,"AUX");ManualStatus(f,token,true,"ACCEPTED","AUX");f.Report("STOPPED","BENCH",true,true,7,false,true,"ABORTED");
     f.Prepared();Check(!f.data.machine.manualActive&&f.data.machine.stopRequested,"late manual state cannot undo STOP");
     Check(!f.commands.CanSubmit(L"MANUAL",L"MAIN 128 1"),"STOP requires existing explicit recovery");}
    {ControlFixture f;Capable(f);Begin(f,L"MAIN 128 5000");f.commands.Tick(GetTickCount64());
     const auto start=GetTickCount64();f.commands.Tick(start+1001);f.commands.Tick(start+2601);
     f.Until([&]{return f.Wrote("!");},"BENCH manual PONG timeout STOP");Check(f.data.machine.stopRequested,"timeout latched");}
    {ControlFixture f;Capable(f);Begin(f,L"SERVO 1 0");f.data.machine.fresh=false;f.commands.Tick(GetTickCount64());
     f.Until([&]{return f.Wrote("!");},"manual STATUS loss STOP");}
    {ControlFixture f;Capable(f);Begin(f,L"AUX 128 5000");f.data.machine.manualProtocol=false;f.commands.Tick(GetTickCount64());
     f.Until([&]{return f.Wrote("!");},"manual capability/report loss STOP");}
    {ControlFixture f;Capable(f);f.Feed("LINK_AUX PHASE=0 READY=0 PREPARED=0 DONE=0 PWM=-128 PENDING=0 STOP_LATCH=0");
     f.Until([&]{return f.data.machine.subConveyor==L"REVERSE";},"signed reverse output displayed");
     Check(!f.data.MegaOutputsOff(),"signed nonzero output never ready");}
    {ControlFixture f;Capable(f);Begin(f,L"AUX 128 5000");f.Feed("REJECT MANUAL_REQUIRES_IDLE_BENCH_EMPTY_RECOVERY_FRESH_PING");
     f.Until([&]{return f.Wrote("!");},"manual rejection stops without retry");}
    {ControlFixture f;Capable(f);Begin(f,L"SERVO 1 0");f.Feed("MAIN_SORTING_TEST v1.4 | MAIN_AUX_INTEGRATION v0.4 MANUAL_V1");
     f.Until([&]{return !f.data.machine.manualProtocol;},"boot clears capability");Check(!f.data.machine.externalSessionConfirmed&&!f.data.machine.manualActive,"boot never restores session/manual");}
    {ControlFixture f;Capable(f);f.serial.Disconnect();f.data.SetSerialLink(false,f.serial.Generation());
     Check(!f.data.machine.manualProtocol&&!f.commands.CanSubmit(L"MANUAL",L"MAIN 128 300"),"disconnect clears manual readiness");}
    std::cout<<"PASS "<<checks<<" manual MFC assertions; MemoryChannel only\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<"\n";return 1;}}
