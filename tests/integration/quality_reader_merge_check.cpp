#include "pch.h"
#include "Communication/CQualityReader.h"
#include "Communication/CQualityParser.h"
#include "Core/CQualityMonitor.h"
#include <iostream>
#include <stdexcept>

CWinApp fixtureApplication;
int wmain(int argc,wchar_t** argv){
    unsigned count=0;
    const auto check=[&](bool ok,const char* what){++count;if(!ok)throw std::runtime_error(what);};
    try{
        check(argc==2&&CString(argv[1]).Left(17)==L"http://127.0.0.1:","loopback fixture required");
        check(AfxWinInit(GetModuleHandle(nullptr),nullptr,GetCommandLine(),0),"MFC initialization");
        CQualityReader reader;const auto generation=reader.Start(argv[1]);check(generation>0,"reader generation");
        CQualityMonitor monitor;monitor.Begin(generation);
        bool alerts=false,summary=false;
        auto wait=[&](auto predicate,const char* what){const auto end=GetTickCount64()+12000;while(!predicate()&&GetTickCount64()<end)Sleep(10);check(predicate(),what);};
        auto drain=[&]{QualityReadEvent event;while(reader.TryPop(event)){
            check(event.generation==generation,"reader rejects another generation");
            if(event.kind==QualityReadEvent::Kind::Alerts&&event.success&&event.alerts){alerts=monitor.ApplyAlerts(*event.alerts,event.generation,event.sequence,event.receivedTick)||alerts;}
            if(event.kind==QualityReadEvent::Kind::Summary&&event.success&&event.summary){summary=monitor.ApplySummary(*event.summary,event.generation,event.sequence,event.receivedTick)||summary;}
        }};
        wait([&]{drain();return alerts&&summary;},"real worker GET and strict parsing");
        check(monitor.UnreadCount()==1&&monitor.Cards()[0].level==QualityLevel::InspectionRequested,"server alert and server level retained without PC recalculation");
        check(monitor.Cards()[0].rate==1.0,"server supplied rate retained despite local threshold mismatch");
        CString error;check(monitor.BeginAcknowledge(L"17"),"monitor ACK pending");
        check(reader.Acknowledge(L"17",error),"worker ACK queued");
        auto ack=[&](bool expected){bool got=false;wait([&]{QualityReadEvent e;while(reader.TryPop(e))if(e.kind==QualityReadEvent::Kind::Acknowledgement){
            check(e.alertId==L"17"&&e.generation==generation,"ACK tied to alert and generation");check(e.success==expected,"ACK response result");
            monitor.CompleteAcknowledge(e.alertId,e.success,e.error);got=true;
        }return got;},"bounded ACK result");};
        ack(false);check(monitor.UnreadCount()==1&&!monitor.AckError(L"17").IsEmpty(),"HTTP failure preserves unread alert");
        check(monitor.BeginAcknowledge(L"17")&&reader.Acknowledge(L"17",error),"explicit ACK retry accepted");
        ack(true);check(monitor.UnreadCount()==0,"only validated saved ACK removes alert");
        QualityAckResponse response;check(!ParseQualityAcknowledgement(L"{\"saved\":true,\"alert\":{\"alert_id\":18,\"status\":\"ACKNOWLEDGED\"}}",L"17",response,error),"wrong alert response rejected");
        QualityAlertList list;check(!ParseQualityAlerts(L"{malformed",list,error),"malformed quality JSON rejected");
        check(!reader.Acknowledge(L"17/../../control",error),"invalid action path rejected");
        const auto stopped=reader.Stop();monitor.Stop(stopped);Sleep(100);
        QualityReadEvent late;check(!reader.TryPop(late)&&!reader.Acknowledge(L"17",error),"stop invalidates inbox and rejects new ACK");
        check(!monitor.ApplyAlerts({{}},generation,999,GetTickCount64()),"late snapshot cannot reactivate stopped quality");
        std::cout<<"PASS "<<count<<" quality worker/parser/ACK checks; loopback HTTP only\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<" after "<<count<<" checks\n";return 1;}
}
