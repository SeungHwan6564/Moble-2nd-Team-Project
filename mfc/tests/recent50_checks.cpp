#include "pch.h"
#include "ManufacturingHMIDlg.h"
#include "Dialogs/CMonitoringDlg.h"
#include "Communication/CInspectionParser.h"
#include <fstream>
#include <stdexcept>
class CHmiUiSmokeApp:public CWinApp {
    int count=0;std::ofstream log;
    void Check(bool v,const char* name){++count;log<<(v?"PASS ":"FAIL ")<<name<<'\n';log.flush();if(!v)throw std::runtime_error(name);}
    template<class F>void Wait(F f,const char* name){const auto end=GetTickCount64()+10000;while(!f()&&GetTickCount64()<end)Sleep(10);Check(f(),name);}
    void Capture(CWnd& owner,const wchar_t* path){
        CRect size;owner.GetClientRect(size);CImage image;image.Create(size.Width(),size.Height(),32);
        const HDC dc=image.GetDC();owner.ShowWindow(SW_SHOWNOACTIVATE);owner.UpdateWindow();
        ::PrintWindow(owner.GetSafeHwnd(),dc,PW_CLIENTONLY);owner.ShowWindow(SW_HIDE);image.ReleaseDC();
        Check(SUCCEEDED(image.Save(path)),"native UI image capture saved");
    }
    CString Row(int id,const CString& judgment=L"\"PASS\"",const CString& execution=L"COMPLETED",const CString& time=L"2026-10-23T05:20:00.1234567+00:00"){
        CString s;s.Format(L"{\"passage_id\":%d,\"inspection_id\":\"passage:%d\",\"component_type\":\"MCP3008\",\"execution_status\":\"%s\",\"final_judgment\":%s,\"created_at\":\"%s\"}",id,id,execution.GetString(),judgment.GetString(),time.GetString());return s;
    }
    CString Document(int n){CString items;for(int i=0;i<n;++i){if(i)items+=L",";items+=Row(1000-i);}CString s;s.Format(L"{\"data_source\":\"DATABASE\",\"source_filter\":\"VISION_PC\",\"limit\":50,\"count\":%d,\"sort\":\"PASSAGE_ID_DESC\",\"time_basis\":\"PASSAGE_CREATED_AT_UTC\",\"generated_at\":\"2026-10-23T05:21:00Z\",\"items\":[%s]}",n,items.GetString());return s;}
    RecentInspectionEvent Event(const CString& json){RecentInspectionEvent e;e.success=true;e.status=200;RecentInspectionList list;CString error;Check(ParseRecentInspections(json,list,error),"fixture contract parses");e.list=std::make_shared<const RecentInspectionList>(list);return e;}
public:int Run(const CString& base){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* p)->LONG{std::ofstream crash("recent50_crash.log");crash<<std::hex<<p->ExceptionRecord->ExceptionCode<<" address="<<p->ExceptionRecord->ExceptionAddress<<" base="<<GetModuleHandle(nullptr)<<std::endl;crash.close();TerminateProcess(GetCurrentProcess(),86);return EXCEPTION_EXECUTE_HANDLER;});
    log.open("recent50_checks.log");try{
        Check(base.Left(17)==L"http://127.0.0.1:","loopback only");
        Check(AfxWinInit(GetModuleHandle(nullptr),nullptr,GetCommandLine(),0),"MFC initialized");
        INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_WIN95_CLASSES|ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&cc);AfxEnableControlContainer();
        CString error;RecentInspectionList list;
        for(int n:{0,1,49,50}){log<<"TRACE document "<<n<<std::endl;const auto doc=Document(n);log<<"TRACE parse "<<n<<std::endl;Check(ParseRecentInspections(doc,list,error)&&list.items.size()==static_cast<size_t>(n),"0/1/49/50 records accepted");if(n)Check(list.items.front().createdKst==L"2026-10-23 14:20:00","UTC fractional timestamp converts to KST");}
        const auto frozen=list;Check(!ParseRecentInspections(Document(51),list,error)&&list.items.size()==frozen.items.size(),"51 records rejected without changing output");
        for(const auto& item:{Row(1000,L"null",L"PENDING"),Row(1000,L"\"DEFECT\""),Row(1000,L"\"HOLD\"")}){CString d=Document(1);d.Replace(Row(1000),item);Check(ParseRecentInspections(d,list,error),"pending null/defect/hold retained");}
        for(const auto& bad:{Row(1000,L"\"null\"",L"PENDING"),Row(1000,L"\"\"",L"PENDING"),Row(1000,L"null"),Row(1000,L"\"PASS\"",L"PENDING"),Row(0),Row(1000,L"\"PASS\"",L"COMPLETED",L"2026-02-30T00:00:00Z"),Row(1000,L"\"PASS\"",L"COMPLETED",L"2026-10-23T05:00:00+09:00")}){CString d=Document(1);d.Replace(Row(1000),bad);Check(!ParseRecentInspections(d,list,error),"invalid ID/judgment/time rejected");}
        for(auto replacement:{std::make_pair(CString(L"VISION_PC"),CString(L"SIMULATOR")),std::make_pair(CString(L"PASSAGE_ID_DESC"),CString(L"TIME_DESC")),std::make_pair(CString(L"\"count\":1"),CString(L"\"count\":0"))}){CString d=Document(1);d.Replace(replacement.first,replacement.second);Check(!ParseRecentInspections(d,list,error),"scope/sort/count validation");}
        CString duplicate=Document(2);duplicate.Replace(Row(999),Row(1000));Check(!ParseRecentInspections(duplicate,list,error),"duplicate passage rejected");
        CString reverse=Document(2);reverse.Replace(Row(999),Row(1001));Check(!ParseRecentInspections(reverse,list,error),"server order not silently recomputed");
        CString midnight=Document(1);midnight.Replace(Row(1000),Row(1000,L"\"PASS\"",L"COMPLETED",L"2026-10-23T23:59:59.123456789123Z"));Check(ParseRecentInspections(midnight,list,error)&&list.items[0].createdKst==L"2026-10-24 08:59:59","variable fractions and KST date rollover");
        CRecentInspectionReader worker;RecentInspectionEvent e;
        for(int scenario=0;scenario<5;++scenario){
            Check(worker.Request(base,10+scenario,500),"worker request accepted");Check(!worker.Request(base,99),"overlapping list request rejected");
            bool got=false;Wait([&]{if(!got)got=worker.TryPop(e);return got;},"worker completes without UI work");
            Check(e.generation==static_cast<unsigned>(10+scenario),"worker generation preserved");
            if(scenario==0)Check(e.success&&e.list->items.size()==1,"real loopback GET list parsed");
            if(scenario==1)Check(e.success&&e.list->items.empty()&&e.status==200,"HTTP200 empty is successful empty list");
            if(scenario==2)Check(!e.success&&e.status==503&&e.error.Find(L"DB")>=0,"503 distinguished from empty");
            if(scenario==3)Check(!e.success&&e.status==404&&e.error.Find(L"미지원")>=0,"unimplemented recent route is explicit");
            if(scenario==4)Check(!e.success&&!e.error.IsEmpty(),"invalid JSON fails");
        }
        Check(worker.Request(base,20,500),"slow fixture request accepted");worker.Cancel();bool got=false;Wait([&]{if(!got)got=worker.TryPop(e);return got;},"cancellation bounded");Check(!e.success,"cancel not treated as success");
        Check(worker.Request(base,21,100),"configured timeout request accepted");got=false;Wait([&]{if(!got)got=worker.TryPop(e);return got;},"configured timeout bounded");Check(!e.success&&e.transportError!=0,"timeout distinguished from empty");
        CInspectionReader health;health.Start(base,CInspectionReader::LatestPath,true,true);ApiReadEvent he;bool healthSeen=false;
        Wait([&]{while(health.TryPop(he)){Check(he.kind==ApiReadEvent::Kind::Health,"health-only request never fetches legacy latest");healthSeen=he.success;}return healthSeen;},"connection health response received");
        CManufacturingHMIDlg dialog(nullptr,true);m_pMainWnd=&dialog;Check(dialog.Create(IDD_MANUFACTURINGHMI_DIALOG),"native main created");
        auto& data=dialog.m_data;auto& page=*static_cast<CMonitoringDlg*>(dialog.m_pages[0].get());data.apiPolling=true;data.recentMode=true;data.serverBaseUrl=base;
        auto one=Event(Document(1));dialog.ApplyRecentEvent(one);
        Check(data.recentSelectedPassage==1000&&data.apiResultPath==L"/api/v1/mfc/inspections/1000","latest targets first recent passage rather than legacy latest");
        Wait([&]{dialog.DrainApiEvents();return data.apiInspection!=nullptr;},"existing detail API receives selected passage");
        Wait([&]{dialog.DrainApiEvents();return data.apiInspection&&data.apiInspection->cameras[2].imageState==L"READY";},"all selected still images downloaded and decoded");
        page.Refresh();const auto generation=data.apiGeneration;auto photograph=data.apiInspection;
        Check(page.Control(2180)&&page.Control(2181)&&page.Control(2182),"normal prepare/next/recovery controls preserved in latest layout");
        for(UINT id:{2180u,2181u,2182u})Check((page.Control(id)->GetStyle()&WS_VISIBLE)!=0,"normal operator action is not hidden");
        CRect prepareRect,nextRect,recoverRect,overlap;page.Control(2180)->GetWindowRect(prepareRect);page.Control(2181)->GetWindowRect(nextRect);page.Control(2182)->GetWindowRect(recoverRect);
        Check(!overlap.IntersectRect(prepareRect,nextRect)&&!overlap.IntersectRect(nextRect,recoverRect),"normal operator buttons do not overlap");
        auto current=std::make_shared<ApiInspectionSnapshot>(*photograph);current->dataSource=L"LOCAL_INSPECTION";current->inspectionId=L"current-local-owner";current->finalJudgment=L"DEFECT";
        for(auto& camera:current->cameras)camera.imageUrl.Empty();
        data.currentInspection.hasContext=true;data.currentInspection.inspection=current;data.currentInspection.stateText=L"검사 완료 · 저장 대기";data.currentInspection.serverWorkOrderId=73;
        data.pcInspectionOwner=true;data.liveStorageText=L"원래 검사 저장 대기";page.Refresh();CString shown;page.Control(2007)->GetWindowText(shown);
        Check(shown==L"current-local-owner"&&data.apiInspection==photograph,"recent DB connection never hides current local inspection or overwrites DB snapshot");
        auto* localPhoto=static_cast<CHmiApiImage*>(page.Control(2011));
        Check(localPhoto->HasLoadedImage()&&localPhoto->BoundInspectionId()==L"current-local-owner","URL-free local inspection bytes decode in the new UI");
        data.currentInspection.stale=true;page.Refresh();Check(!localPhoto->HasLoadedImage(),"STOP-invalidated current image is hidden rather than reused as history");
        data.currentInspection.stale=false;page.Refresh();Check(localPhoto->HasLoadedImage(),"valid current context can display its own bytes again");
        Capture(dialog,L"merged-current-inspection.png");
        page.Control(2106)->GetWindowText(shown);Check(shown.Find(L"73")>=0,"current view preserves work/storage trace");
        dialog.ApplyRecentEvent(one);Check(data.apiGeneration==generation&&data.apiInspection==photograph,"same list does not restart detail/images");
        page.Refresh();page.Control(2007)->GetWindowText(shown);Check(shown==L"current-local-owner","background recent refresh cannot take current display ownership");
        Sleep(1200);dialog.DrainApiEvents();Check(data.apiGeneration==generation&&data.apiInspection==photograph&&!dialog.m_apiReader->IsBusy(),"single-shot detail does not poll or replace photos after one second");
        page.Control(2690)->SetWindowText(L"17");page.OnBrowsePassage();
        Check(!data.recentLatest&&data.recentSelectedPassage==17,"manual number outside recent50 supported");
        Wait([&]{dialog.DrainApiEvents();return data.apiInspection&&data.apiInspection->passageId==17;},"manual detail received");
        page.Refresh();page.Control(2007)->GetWindowText(shown);Check(shown==L"passage:17","explicit history choice displays that DB passage despite active local context");
        page.Control(2124)->GetWindowText(shown);Check(shown==L"검사 서버","history view restores DB captions instead of current upload captions");
        const auto beforeCurrent=data.apiGeneration;const auto beforeCommands=dialog.m_commands.Last().id;page.OnShowCurrentInspection();page.Control(2007)->GetWindowText(shown);
        Check(shown==L"current-local-owner"&&data.apiGeneration==beforeCurrent&&dialog.m_commands.Last().id==beforeCommands,"return to current inspection issues no HTTP restart or MCU command");
        page.Control(2690)->SetWindowText(L"17");page.OnBrowsePassage();
        page.Control(2690)->SetWindowText(L"18");page.OnBrowsePassage();page.Control(2690)->SetWindowText(L"17");page.OnBrowsePassage();
        Wait([&]{dialog.DrainApiEvents();return data.apiInspection&&data.apiInspection->passageId==17;},"rapid selections finish on the requested passage");
        auto selected=data.apiInspection;auto evicted=Event(Document(50));dialog.ApplyRecentEvent(evicted);
        Check(data.recentSelectedPassage==17&&data.apiInspection==selected&&!data.recentLatest,"selection and photos survive eviction from recent50");
        page.Refresh();auto* nativeList=static_cast<CListCtrl*>(page.GetDlgItem(2695));
        Check(nativeList->GetItemCount()==50&&nativeList->GetItemText(0,0)==L"1000"&&nativeList->GetItemText(49,0)==L"951","native list renders exactly50 server-ordered passages");
        Check(nativeList->GetItemText(0,3)==L"10-23 14:20","native list displays passage creation in Korea time");
        RecentInspectionEvent failed;failed.status=503;failed.error=L"DB 연결 확인 필요";const auto oldList=data.recentInspections;const auto last=data.recentLastSuccess;
        dialog.ApplyRecentEvent(failed);Check(data.recentFailed&&data.recentInspections==oldList&&data.apiInspection==selected&&data.recentLastSuccess==last,"failure preserves list/selection/last success");
        page.OnBrowseLatest();Check(dialog.m_recentWantLatest&&data.apiInspection==selected,"latest return waits for fresh list");
        dialog.ApplyRecentEvent(one);Check(data.recentLatest&&data.recentSelectedPassage==1000,"fresh list commits latest selection");
        Wait([&]{dialog.DrainApiEvents();return data.apiInspection&&data.apiInspection->passageId==1000;},"latest detail received");
        page.Refresh();page.Control(2007)->GetWindowText(shown);Check(shown==L"passage:1000","explicit latest DB return remains separate from current inspection");
        data.apiReadError=L"목록 연결 오류";data.apiInspectionStale=true;page.OnShowCurrentInspection();page.Control(2007)->GetWindowText(shown);
        Check(shown==L"current-local-owner"&&!data.currentInspection.stale,"DB failure/staleness never contaminates current local inspection");
        page.OnBrowseLatest();dialog.ApplyRecentEvent(one);
        dialog.ApplyRecentEvent(Event(Document(0)));Check(!data.apiInspection&&data.apiResultState==L"EMPTY"&&data.recentSelectedPassage==0,"successful empty clears latest detail");
        data.apiPolling=true;dialog.m_page=1;dialog.m_recentForce=true;dialog.PumpRecentInspections();Check(!dialog.m_recentReader.Busy(),"inactive operation page issues no list poll");
        dialog.m_preview=false;dialog.m_page=0;dialog.m_recentForce=false;dialog.m_recentLastPoll=GetTickCount64();dialog.PumpRecentInspections();
        Check(!dialog.m_recentReader.Busy(),"active page skips poll before five seconds");
        dialog.m_recentLastPoll-=5001;dialog.PumpRecentInspections();Check(dialog.m_recentReader.Busy(),"active page polls when five seconds elapse");
        const auto scheduled=dialog.m_recentLastPoll;dialog.PumpRecentInspections();Check(dialog.m_recentLastPoll==scheduled,"pending list request cannot enqueue another poll");
        Check(!dialog.m_commands.IsPending()&&!data.machine.connected,"all browsing remains device-command free");
        // 과거 조회 중 새 회차가 시작되면 현재 검사로 자동 전환한다.
        page.m_showCurrentInspection=false;
        data.currentInspection.context={7,"NEW_SESSION","TOP",123,1,true};
        data.currentInspection.hasContext=true;data.currentInspection.stale=false;
        auto pending=std::make_shared<ApiInspectionSnapshot>();pending->inspectionId=L"new-current-pending";
        pending->executionStatus=L"PENDING";pending->dataSource=L"LOCAL_INSPECTION";
        data.currentInspection.inspection=pending;page.Refresh();page.Control(2007)->GetWindowText(shown);
        Check(page.m_showCurrentInspection&&shown==L"new-current-pending","new passage automatically leaves historical selection before completion");
        Check(!localPhoto->HasLoadedImage(),"new pending passage never displays previous passage photo");
        page.m_showCurrentInspection=false;page.Refresh();
        Check(!page.m_showCurrentInspection,"same passage refresh preserves deliberate historical browsing");
        ++data.currentInspection.context.passage;pending->componentType=L"UNKNOWN";pending->executionStatus=L"COMPLETED";pending->finalJudgment=L"HOLD";
        page.Refresh();page.Control(2096)->GetWindowText(shown);Check(shown==L"보류","unknown product displays as hold");
        page.Control(2009)->GetWindowText(shown);Check(shown.Find(L"보류")>=0,"unknown judgment displays as hold");
        CString unknownList=Document(1);unknownList.Replace(L"MCP3008",L"UNKNOWN");unknownList.Replace(L"\"PASS\"",L"\"HOLD\"");
        Check(ParseRecentInspections(unknownList,list,error),"recent list accepts UNKNOWN HOLD");
        CApiClient unknownClient;unknownClient.SetBaseUrl(base);
        const auto unknownResponse=unknownClient.Get(L"/api/v1/mfc/inspections/123");ApiInspectionSnapshot unknownSnapshot;
        Check(unknownResponse.success&&ParseInspectionJson(unknownResponse.body,unknownSnapshot,error),"MFC parses HTTP UNKNOWN detail with uncaptured sides");
        Check(unknownSnapshot.componentType==L"UNKNOWN"&&ApiJudgmentLabel(unknownSnapshot)==L"보류"&&unknownSnapshot.cameras[1].status==L"NOT_REQUIRED","MFC keeps UNKNOWN code and shows HOLD");
        Check(unknownClient.GetBinary(unknownSnapshot.cameras[0].imageUrl).success,"MFC can retrieve UNKNOWN TOP image");
        Check(!dialog.m_commands.IsPending()&&!data.machine.connected,"auto display transition does not issue device commands");
        dialog.DestroyWindow();m_pMainWnd=nullptr;
        log<<"PASS "<<count<<" recent50 checks; loopback HTTP and native UI only\n";return 0;
    }catch(const std::exception& e){log<<"FAILED "<<e.what()<<'\n';return 1;}
}};
CHmiUiSmokeApp app;int wmain(int argc,wchar_t** argv){return argc==2?app.Run(argv[1]):2;}
