#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"
#include "Communication/CWorkOrderClient.h"
#include "Communication/CInspectionReader.h"
#include "Core/CVisionIntegration.h"
#include <fstream>

static WorkOrderEvent Next(CWorkOrderClient& client,const CString& op){
    WorkOrderEvent found;
    Wait([&]{WorkOrderEvent e;while(client.TryPop(e))if(e.operation==op){found=e;return true;}return false;},"WorkOrders actual HTTP response");
    return found;
}
static void ContractAndGates(const std::filesystem::path& root){
    std::cout<<"UNIT parser"<<std::endl;
    ServerWorkOrder parsed;CString error;
    Check(!ParseWorkOrderJson(L"{}",false,parsed,error),"missing work fields accepted");
    Check(!ParseWorkOrderJson(L"{\"work_order_id\":0}",false,parsed,error),"zero work ID accepted");
    std::cout<<"UNIT binding"<<std::endl;
    CDataManager d;BindMockWork(d,root);Check(d.WorkBlockedReason().IsEmpty(),"approved local correspondence not bound");
    const auto capture=d.CaptureInspectionWork();Check(capture.id>0&&capture.product==L"MCP3008","cycle capture missing actual ID/product");
    auto event=WorkOrderEvent{};event.generation=d.work.generation;event.sequence=2;event.success=event.found=true;event.work=d.work.server;
    event.work.recipeToken=L"CAM_TOP@qualified-v2";d.ApplyWorkOrderEvent(event,GetTickCount64());
    Check(d.job.productType==L"CAMERA_MODULE"&&capture.product==L"MCP3008","cycle product changed with live work");
    Check(capture.recipeToken==L"MCP_TOP_SIDE@qualified-v2"&&capture.revision!=d.work.revision,"cycle binding mutated");
    event.sequence++;event.work.recipeToken=L"unknown";d.ApplyWorkOrderEvent(event,GetTickCount64());Check(!d.WorkBlockedReason().IsEmpty(),"unmapped recipe START eligible");
    event.sequence++;event.work.recipeToken=L"MCP_TOP_SIDE@qualified-v2";event.work.status=L"CANCELLED";
    d.ApplyWorkOrderEvent(event,GetTickCount64());Check(!d.WorkBlockedReason().IsEmpty(),"cancelled work eligible");
    event.sequence++;event.work.status=L"COMPLETED";d.ApplyWorkOrderEvent(event,GetTickCount64());Check(!d.WorkBlockedReason().IsEmpty(),"completed work eligible");
    event.sequence++;event.work.status=L"RUNNING";d.ApplyWorkOrderEvent(event,GetTickCount64());
    d.visionCriteriaVersion=L"different";Check(!d.WorkBlockedReason().IsEmpty(),"criteria mismatch accepted");
    d.visionCriteriaVersion=L"whole-product-4classes-conf060-qualified-v2";
    d.ExpireWorkOrder(GetTickCount64()+4001);Check(!d.WorkBlockedReason().IsEmpty()&&!d.job.active,"expired server work remained active");
    event.sequence++;event.success=false;event.error=L"fixture timeout";d.ApplyWorkOrderEvent(event,GetTickCount64());Check(!d.work.fresh&&!d.job.active,"API error retained valid work");
    event.generation++;event.sequence++;event.success=true;d.ApplyWorkOrderEvent(event,GetTickCount64());Check(!d.work.fresh,"old/other generation revived work");
    event.generation=d.work.generation;event.sequence++;event.receivedTick=100;
    d.ApplyWorkOrderEvent(event,5000);Check(!d.work.fresh&&!d.job.active,"late queued API response became fresh work");
    std::cout<<"UNIT post guards"<<std::endl;
    CApiClient api;api.SetBaseUrl(L"http://127.0.0.1:1");Check(!api.Post(L"/api/v1/other",L"{}").success,"arbitrary POST enabled");
    Check(!api.Post(L"/api/v1/work-orders/0/finish",L"{}").success,"invalid finish ID enabled");
    integration::RequestGate gate;integration::Request request{1,"WORK_UNIT","TOP",1,1};request.work_order_id=701;
    Check(gate.begin(request,100),"bound request gate rejected");gate.cancel();request.work_order_id=702;
    Check(!gate.begin(request,101),"same MCU request reinterpreted as new work");
    integration::Options options;options.model_config=root/"integration/pc/config/yolo.yml";
    options.top_file=root/"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg";
    integration::Engine engine(options);request.request=2;request.work_order_id=701;request.work_product="MCP3008";
    auto mismatch=engine.inspect(request);Check(mismatch.completed&&mismatch.product=="CAMERA_MODULE"&&!mismatch.upload&&mismatch.storage_note.find("STORAGE_BLOCKED:")==0,"work product must block wrong storage, not automatic recognition");
    request.request=3;request.work_product="CAMERA_MODULE";request.model_version="wrong-model";
    mismatch=engine.inspect(request);Check(!mismatch.completed&&!mismatch.upload,"actual model mismatch produced stored result");
}
static void WorkChangeDuringControlAndInspection(const std::filesystem::path& root){
    {
        ControlFixture f;f.Bind();f.Live();f.WorkAndFrames();
        Check(f.commands.Submit(L"AUTO_START"),"START before work expiry");f.Written();
        f.data.ExpireWorkOrder(GetTickCount64()+4001);f.commands.Tick(GetTickCount64());
        f.Until([&]{return f.Wrote("!");},"work loss while awaiting START -> STOP");
        Check(f.data.machine.stopRequested&&!f.data.machine.requestContext.valid,"work expiry did not invalidate START");
    }
    const auto ini=root/"build/pc-fixtures/final025-change.ini";
    {std::ofstream file(ini);file<<"[Integration]\nEnabled=1\nRoot="<<root.generic_string()<<"\nMode=files\nApiEnabled=0\nModelConfig=integration/pc/config/yolo.yml\nTopFile=vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg\n";}
    SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",ini.c_str());
    {
        ControlFixture f;f.Bind();f.WorkAndFrames();f.data.pcInspectionOwner=false;
        f.data.workRequest=[](const CString&,const CString&,const CString&,int){return true;};
        CVisionIntegration pipeline(f.data,f.serial);
        f.Feed("STATUS STATE=WAIT_TOP_RESULT MODE=BENCH SESSION=F02_CASE PASSAGE=1 REQUEST=1");
        f.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN");
        f.Until([&]{return f.data.machine.requestContext.valid;},"work-change TOP request");pipeline.Pump();
        Check(f.data.WorkMutationBlockedReason().Find(L"검사 진행")>=0,"in-progress job mutation not specifically blocked");
        auto e=WorkOrderEvent{};e.generation=f.data.work.generation;e.sequence=f.data.work.sequence+1;e.success=e.found=true;e.work=f.data.work.server;e.work.id++;
        f.data.ApplyWorkOrderEvent(e,GetTickCount64());pipeline.Pump();
        f.Until([&]{return f.Wrote("!");},"work changed during async inspection -> STOP");
        for(int i=0;i<20;++i){pipeline.Pump();std::this_thread::sleep_for(std::chrono::milliseconds(2));}
        Check(f.data.machine.stopRequested&&!f.Wrote("TOP_RESULT F02_CASE 1 1 MCP3008 PASS")&&f.data.workStorage.empty(),"old async result was sent/stored after work change");
    }
    SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
}
static void ActualWorkFlow(const std::filesystem::path& root,const CString& base){
    Check(base.Left(17)==L"http://127.0.0.1:","work test requires isolated loopback");
    CWorkOrderClient client;const auto generation=client.Connect(base);Check(generation>0,"work client connect");
    auto initial=Next(client,L"CURRENT");Check(initial.success,"initial current query failed");
    if(initial.found){Check(client.Submit(L"FINISH",L"",L"",initial.work.id),"finish prior fixture");Check(Next(client,L"FINISH").success,"prior fixture finish response");}
    Check(client.Submit(L"START",L"FINAL025 actual mixed work",L"MIXED_AUTO@qualified-v2"),"actual API work creation request");
    auto started=Next(client,L"START");Check(started.success&&started.work.id>0&&started.work.status==L"RUNNING","actual API work ID/status");
    Check(!client.Submit(L"FINISH",L"",L"",0),"client accepted invalid ID");
    const auto ini=root/"build/pc-fixtures/final025.ini";
    {std::ofstream file(ini);file<<"[Integration]\nEnabled=1\nRoot="<<root.generic_string()<<"\nMode=files\nModelConfig=integration/pc/config/yolo.yml\nWorkOrderId=999999\nApiEnabled=1\nApiMode=store\nApiUrl=http://127.0.0.1:1/SHOULD_NOT_BE_USED\nOutbox=build/final025-outbox\nTopFile=vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg\nLeftFile=build/pc-fixtures/left.png\nRightFile=build/pc-fixtures/right.png\n";}
    SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",ini.c_str());
    ControlFixture f;f.Bind();f.Live();f.WorkAndFrames();
    f.data.pcInspectionOwner=false; // Replace the fixture owner with the actual adapter below.
    CVisionIntegration pipeline(f.data,f.serial);
    f.data.ConnectWorkOrders(base,generation);f.data.ApplyWorkOrderEvent(started,GetTickCount64());
    Check(f.data.work.server.id==started.work.id&&f.data.job.active,"server ID not applied to MFC");
    Check(f.commands.CanSubmit(L"AUTO_START"),"real API binding with mock MCU prep did not enable START");
    Check(f.commands.Submit(L"AUTO_START"),"actual bound START request");f.Written();
    f.Feed("STATE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=128");f.Done();
    f.Feed("STATUS STATE=WAIT_TOP_RESULT MODE=LIVE SESSION=F02_CASE PASSAGE=1 REQUEST=1");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN");
    const auto pump=[&]{WorkOrderEvent e;while(client.TryPop(e))f.data.ApplyWorkOrderEvent(e,GetTickCount64());f.Pump();pipeline.Pump();};
    f.Until([&]{return f.data.machine.requestContext.valid;},"TOP request");
    try{Wait([&]{pump();return f.Wrote("TOP_RESULT F02_CASE 1 1 MCP3008 PASS");},"bound actual TOP");}
    catch(...){for(const auto& line:f.data.events){CW2A text(line,CP_UTF8);std::cerr<<static_cast<const char*>(text)<<"\n";}throw;}
    Check(!f.data.WorkMutationBlockedReason().IsEmpty(),"job mutation allowed during TOP/SIDE cycle");
    const auto pinned=f.data.CaptureInspectionWork();Check(pinned.id==started.work.id,"TOP binding ID changed");
    Check(f.data.currentInspection.serverWorkOrderId==started.work.id&&f.data.currentInspection.workRecipeToken==started.work.recipeToken&&f.data.currentInspection.localRecipeToken==L"MCP_TOP_SIDE@qualified-v2","current MFC inspection missing separate work/product recipe");
    f.Feed("STATUS STATE=WAIT_SIDE_RESULT MODE=LIVE SESSION=F02_CASE PASSAGE=1 REQUEST=2");
    f.Feed("INSPECT SESSION=F02_CASE PASSAGE=1 REQUEST=2 VIEW=SIDE_LEFT_RIGHT PRODUCT=MCP3008");
    f.Until([&]{return f.data.machine.requestContext.request==2;},"SIDE request");
    Wait([&]{pump();return !f.data.workStorage.empty();},"bound actual API storage");
    const auto record=f.data.workStorage.back();
    Check(record.workId==started.work.id&&!record.dbPassageId.IsEmpty()&&record.outcome.Find(L"DB 저장 응답")>=0,"receipt lost pinned work/DB passage");
    Check(record.workId!=999999,"historical INI work ID used");
    Check(f.Wrote("SIDE_RESULT F02_CASE 1 2 HOLD HOLD"),"SIDE results not sent");
    CInspectionReader reader;reader.Start(base,_wtoi64(record.dbPassageId));std::shared_ptr<const ApiInspectionSnapshot> snapshot;
    Wait([&]{ApiReadEvent e;while(reader.TryPop(e))if(e.kind==ApiReadEvent::Kind::Images&&e.success)snapshot=e.inspection;return !!snapshot;},"bound MFC read receipt passage");
    Check(snapshot->passageId&&*snapshot->passageId==_wtoi64(record.dbPassageId)&&snapshot->cameras[0].imageBytes&&snapshot->cameras[2].imageBytes,"bound MFC images/passages mismatch");reader.Stop();
    Check(client.Submit(L"FINISH",L"",L"",started.work.id),"external finish request");auto finished=Next(client,L"FINISH");
    Check(finished.success&&finished.work.status==L"COMPLETED","finish did not complete work");f.data.ApplyWorkOrderEvent(finished,GetTickCount64());pipeline.Pump();
    Check(f.data.machine.stopRequested&&!f.data.job.active,"ended work did not cancel inspection lease/STOP");
    Check(f.data.workStorage.back().workId==started.work.id,"old storage reassigned after finish");
    Check(client.Submit(L"START",L"FINAL025 next work",L"CAM_TOP@qualified-v2"),"next work request");auto next=Next(client,L"START");
    Check(next.success&&next.work.id!=started.work.id,"server reused work ID");f.data.ApplyWorkOrderEvent(next,GetTickCount64());
    Check(f.data.workStorage.back().workId==started.work.id&&!f.commands.CanSubmit(L"AUTO_START"),"new work revived stopped cycle");
    const auto stale=f.data.machine.requestContext;Check(!f.serial.SendInspectionResult(stale,"SIDE_RESULT F02_CASE 1 2 PASS PASS"),"late result after STOP accepted");
    Check(client.Submit(L"FINISH",L"",L"",next.work.id),"finish next work");Check(Next(client,L"FINISH").success,"finish next response");
    std::ofstream receipt(root/"build/pc-fixtures/final025-work-receipt.json");
    receipt<<"{\"work_order_id\":"<<started.work.id<<",\"next_work_order_id\":"<<next.work.id<<",\"passage_id\":"<<CStringA(record.dbPassageId).GetString()<<",\"inspection_id\":\""<<CStringA(record.inspectionId).GetString()<<"\",\"request_id\":\""<<CStringA(record.requestId).GetString()<<"\"}";
    client.Disconnect();SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
}
static void MockHttpCase(const std::filesystem::path& root,const CString& base,const CString& which){
    Check(base.Left(17)==L"http://127.0.0.1:","mock must use loopback");
    if(which==L"wrong-storage-receipt"||which==L"storage-failure"){
        integration::Upload upload;upload.work_order_id=701;upload.inspection_id=std::string(32,'a');upload.request_id=std::string(32,'b');upload.boundary="mock-boundary";upload.body="mock multipart fixture";
        const auto before=upload.request_id;const auto result=integration::send_upload(upload,std::wstring(base)+L"/api/v1/inspection-submissions",false);
        Check(!result.saved&&result.passage_id.empty(),"bad storage response accepted");Check(upload.request_id==before&&upload.work_order_id==701,"storage failure changed source IDs");return;
    }
    CWorkOrderClient client;const auto generation=client.Connect(base);auto event=Next(client,L"CURRENT");
    if(which==L"none"||which==L"retry")Check(event.success&&!event.found,"NO_RUNNING_WORK_ORDER not empty");
    else if(which==L"invalid-id"||which==L"bad-json"||which==L"failure"||which==L"slow")Check(!event.success,"invalid/delayed server response accepted");
    else if(which==L"completed"||which==L"cancelled"){
        Check(event.success&&event.found,"known inactive status not parsed");CDataManager d;BindMockWork(d,root);d.ConnectWorkOrders(base,generation);d.ApplyWorkOrderEvent(event,GetTickCount64());Check(!d.job.active&&!d.WorkBlockedReason().IsEmpty(),"inactive HTTP work enabled START");
    }else if(which==L"wrong-finish"){
        Check(event.success&&event.found,"running fixture missing");Check(client.Submit(L"FINISH",L"",L"",event.work.id),"mock finish queue");Check(!Next(client,L"FINISH").success,"wrong work finish receipt accepted");
    }
    if(which==L"retry"){
        Check(client.Submit(L"START",L"retry fixture",L"MCP_TOP_SIDE@qualified-v2"),"first start request");Check(!Next(client,L"START").success,"first failed start acknowledged");
        Check(client.Submit(L"START",L"retry fixture",L"MCP_TOP_SIDE@qualified-v2"),"explicit retry request");Check(Next(client,L"START").success,"explicit retry response");
    }
    client.Disconnect();
}
int wmain(int argc,wchar_t** argv){
    try{Check(argc>=2,"root required");if(argc>=4)MockHttpCase(argv[1],argv[2],argv[3]);else{ContractAndGates(argv[1]);WorkChangeDuringControlAndInspection(argv[1]);if(argc>=3&&argv[2][0])ActualWorkFlow(argv[1],argv[2]);}
        std::cout<<"PASS "<<checks<<" FINAL-02.5 work binding assertions; "<<(argc>=4?"mock HTTP contract only":argc>=3&&argv[2][0]?"isolated actual API/MySQL and memory MCU":"mock API state only")<<"; no physical hardware\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL FINAL025 after "<<checks<<": "<<e.what()<<"\n";return 1;}
}
