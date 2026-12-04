// Saved images, real ONNX/OpenCV and MemoryChannel only. Upload scheduling uses
// an injected recorder, never HTTP, COM, physical cameras, or the operating outbox.
#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"
#include "Core/CVisionIntegration.h"
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <fstream>
#include <set>
namespace fs=std::filesystem;

struct ContinuousVisionChecks {
    static bool Queue(CVisionIntegration& p,std::shared_ptr<const integration::Upload> u,const std::wstring& url){
        return p.QueueCompletedUpload(std::move(u),url,19);
    }
    static size_t Waiting(const CVisionIntegration& p){return p.m_uploadQueue.size();}
    static bool HasCycle(const CVisionIntegration& p){return p.m_cycleContext.valid||p.m_cycleWork.id>0||p.m_gate.pending();}
    static void HoldRecovery(CVisionIntegration& p,std::future<integration::UploadRecovery> f){p.m_recovery=std::move(f);}
};
static void Wire(ControlFixture& f,const std::string& state,unsigned passage,unsigned request=0,bool input=false){
    f.Feed("STATUS STATE="+state+" MODE=LIVE SESSION="+f.session+" PASSAGE="+std::to_string(passage)+" REQUEST="+std::to_string(request));
    f.Feed("RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED="+std::string(input?"1":"0")+
        " PHASE="+(input?"WAIT_PRODUCT":"PROCESSING")+" SESSION="+f.session+" PASSAGE="+std::to_string(passage));
    f.Until([&]{return f.data.machine.mcuPassage==passage&&f.data.machine.reportedMcuState==CString(CStringA(state.c_str()))&&
        f.data.ContinuousRunFresh(GetTickCount64());},"continuous mock state/RUN_STATUS");
}
static void Pump(ControlFixture& f,CVisionIntegration& p){
    f.data.work.receivedTick=GetTickCount64();f.Pump();p.Pump();
}
static void Request(ControlFixture& f,CVisionIntegration& p,unsigned passage,unsigned request,bool side=false){
    Wire(f,side?"WAIT_SIDE_RESULT":"WAIT_TOP_RESULT",passage,request);
    f.Feed("INSPECT SESSION="+f.session+" PASSAGE="+std::to_string(passage)+" REQUEST="+std::to_string(request)+
        " VIEW="+(side?"SIDE_LEFT_RIGHT PRODUCT=MCP3008":"TOP PRODUCT=UNKNOWN"));
    f.Until([&]{return f.data.machine.requestContext.valid&&f.data.machine.requestContext.request==request;},"new inspection context");
    p.Pump();
}
static std::shared_ptr<const ApiInspectionSnapshot> ContinuousPictures(const fs::path& root,const fs::path& fixture){
    const auto top=fixture/"top.png";
    const auto camera=root/"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg";
    const auto mcp=root/"vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg";
    const auto ini=fixture/"vision.ini";
    {std::ofstream out(ini);out<<"[Integration]\nEnabled=1\nRoot="<<root.generic_string()<<
        "\nMode=files\nModelConfig=integration/pc/config/yolo.yml\nTopFile="<<top.generic_string()<<
        "\nLeftFile=tests/fixtures/mixed_saved_frames/left.png\nRightFile=tests/fixtures/mixed_saved_frames/right.png\n"
        "ApiEnabled=0\nOutbox="<<(fixture/"outbox").generic_string()<<"\n";}
    SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",ini.c_str());
    ControlFixture f;f.Bind();f.Live();f.WorkAndFrames();f.data.pcInspectionOwner=false;
    CVisionIntegration p(f.data,f.serial);p.Pump();
    f.Feed("RUN_STATUS V=1 ENABLED=0 INPUT_ALLOWED=0 PHASE=IDLE SESSION="+f.session+" PASSAGE=0");
    f.Until([&]{return f.data.machine.continuousKnown;},"initial continuous support report");
    Check(f.commands.Submit(L"AUTO_START"),"single continuous START");f.Written();
    f.Feed("STATE=WAIT_PRODUCT SESSION="+f.session+" PASSAGE=0 MOTOR_PWM=128");
    Wire(f,"WAIT_PRODUCT",0,0,true);f.Done();p.Pump();
    std::set<std::wstring> ids;unsigned request=0;
    for(unsigned passage=1;passage<=3;++passage){
        const bool isCamera=passage!=2;fs::copy_file(isCamera?camera:mcp,top,fs::copy_options::overwrite_existing);
        Request(f,p,passage,++request);
        const auto prefix="TOP_RESULT "+f.session+" "+std::to_string(passage)+" "+std::to_string(request)+
            (isCamera?" CAMERA_MODULE PASS":" MCP3008 PASS");
        Wait([&]{Pump(f,p);return f.Wrote(prefix);},"continuous saved-photo TOP result");
        if(!isCamera){
            Request(f,p,passage,++request,true);
            const auto side="SIDE_RESULT "+f.session+" "+std::to_string(passage)+" "+std::to_string(request)+" PASS PASS";
            Wait([&]{Pump(f,p);return f.Wrote(side);},"continuous saved-photo SIDE result");
        }
        const auto snapshot=f.data.currentInspection.inspection;
        Check(snapshot&&snapshot->executionStatus==L"COMPLETED"&&snapshot->finalJudgment==L"PASS","completed immutable result");
        Check(ids.insert(snapshot->inspectionId.GetString()).second,"next product reused inspection UUID");
        Check(snapshot->cameras[0].imageBytes&&!snapshot->cameras[0].imageBytes->empty(),"completed TOP picture");
        if(!isCamera)Check(snapshot->cameras[1].imageBytes&&snapshot->cameras[2].imageBytes,"completed MCP side pictures");
        if(passage!=3){Wire(f,"WAIT_CLEAR",passage,request);p.Pump();}
        f.Feed("STATE=WAIT_PRODUCT SESSION="+f.session+" PASSAGE=0 MOTOR_PWM=128");
        f.Until([&]{return f.data.machine.mcuPassage==0&&!f.data.machine.continuousKnown;},"split state before matching RUN_STATUS");p.Pump();
        Check(f.data.currentInspection.inspection==snapshot&&!f.data.currentInspection.stale&&!f.data.machine.inputAllowed,
            "split state/RUN_STATUS erased completed display or invented input permission");
        // The third path skips an observable WAIT_CLEAR, as a busy UI can do.
        Wire(f,"WAIT_PRODUCT",0,request,true);p.Pump();p.Pump();
        Check(f.data.currentInspection.inspection==snapshot&&!f.data.currentInspection.stale&&
            f.data.currentInspection.phase==L"COMPLETED"&&!f.data.liveVisionStale,"input wait erased latest completed images/judgment");
        Check(!ContinuousVisionChecks::HasCycle(p),"completed wait retained active cycle/work lease");
        Check(!f.data.machine.stopRequested,"normal automatic boundary requested STOP");
    }
    Check(f.Count("START")==1&&f.Count("CLEAR")==0,"vision introduced per-product START/CLEAR");
    const auto completed=f.data.currentInspection.inspection;
    f.data.MarkSerialStopRequested();p.Pump();
    Check(f.data.currentInspection.stale&&f.data.currentInspection.phase==L"CANCELLED","real STOP preserved an active-looking snapshot");
    SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
    return completed;
}
static void CancellationBoundaries(const fs::path& fixture,std::shared_ptr<const ApiInspectionSnapshot> completed){
    const auto ini=fixture/"vision.ini";
    for(int condition=0;condition<5;++condition){
        SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",ini.c_str());
        ControlFixture f;f.Bind();f.Live();f.WorkAndFrames();f.data.pcInspectionOwner=false;
        CVisionIntegration p(f.data,f.serial);p.Pump();Wire(f,"WAIT_PRODUCT",0,0,true);
        auto& current=f.data.currentInspection;current={};current.hasContext=true;current.phase=L"COMPLETED";
        current.context={f.serial.Generation(),f.session,"TOP",1,1,true};current.inspection=completed;
        f.data.liveVision=completed;f.data.liveVisionStale=false;
        if(condition==0)f.data.machine.continuousTick=GetTickCount64()-3001;
        if(condition==1)f.data.machine.mcuSession=L"OTHER_SESSION";
        if(condition==2){auto unfinished=std::make_shared<ApiInspectionSnapshot>(*completed);unfinished->executionStatus=L"PENDING";
            current.inspection=unfinished;current.phase=L"RUNNING";}
        if(condition==3)f.data.SetSerialLink(false,f.serial.Generation());
        if(condition==4){
            f.Feed("STATE=WAIT_TOP_RESULT SESSION="+f.session+" PASSAGE=2 MOTOR_PWM=0");
            f.Until([&]{return f.data.machine.mcuPassage==2;},"real next passage");
        }
        p.Pump();
        Check(current.stale&&current.phase==L"CANCELLED"&&f.data.liveVisionStale,
            "stale run/foreign session/unfinished cycle/disconnect/next passage kept previous snapshot current");
    }
    SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
}
static std::vector<std::shared_ptr<const integration::Upload>> FrozenUploads(const fs::path& root){
    integration::Options o;o.model_config=root/"integration/pc/config/yolo.yml";o.work_order_id=701;
    o.top_file=root/"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg";
    integration::Engine e(o);std::vector<std::shared_ptr<const integration::Upload>> uploads;
    std::set<std::string> inspections,requests;
    for(unsigned i=1;i<=4;++i){
        integration::Request r{1,"UPLOAD_CASE","TOP",i,i};const auto result=e.inspect(r);
        Check(result.completed&&result.upload,"frozen saved-photo upload missing");
        Check(inspections.insert(result.upload->inspection_id).second&&requests.insert(result.upload->request_id).second,"frozen IDs reused");
        uploads.push_back(result.upload);
    }
    return uploads;
}
static void BacklogAndLateReceipts(const std::vector<std::shared_ptr<const integration::Upload>>& originals){
    SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
    ControlFixture f;
    std::mutex mutex;std::condition_variable gate;bool release=false;std::vector<integration::Upload> sent;
    std::vector<std::wstring> urls;std::vector<bool> modes;
    CVisionIntegration p(f.data,f.serial,{},[&](const integration::Upload& u,const fs::path&,const std::wstring& url,bool validate){
        std::unique_lock<std::mutex> lock(mutex);sent.push_back(u);urls.push_back(url);modes.push_back(validate);gate.notify_all();
        gate.wait_for(lock,std::chrono::seconds(3),[&]{return release;});
        return integration::UploadReceipt{true,false,false,"recorded","900"};
    });
    // Default uploader mode is validate; use the same production queue with an
    // explicit immutable destination and assert every byte in the recorder below.
    const std::wstring base=L"http://127.0.0.1:1/api/v1/inspection-submissions/validate";
    auto queue=[&](size_t i){return ContinuousVisionChecks::Queue(p,originals[i],base);};
    // Match this isolated recorder to the constructor default without changing
    // API/global config. The production path still freezes each task's URL.
    Check(queue(0),"first upload queue");p.Pump();
    Wait([&]{std::lock_guard<std::mutex> lock(mutex);return sent.size()==1;},"blocked background sender started");
    Check(queue(1)&&queue(2),"two waiting uploads");
    Check(!queue(3)&&ContinuousVisionChecks::Waiting(p)==3,"completed third waiting upload was dropped");
    Check(f.data.machine.stopRequested&&f.data.storagePending,"storage backpressure did not latch STOP");
    f.Until([&]{return f.Wrote("!");},"storage backlog priority STOP");
    p.Cancel();Check(ContinuousVisionChecks::Waiting(p)==3,"Cancel cleared completed uploads");
    auto latest=std::make_shared<ApiInspectionSnapshot>();latest->inspectionId=L"newer-product";
    f.data.liveVision=latest;f.data.liveStorageText=L"newer state";
    {std::lock_guard<std::mutex> lock(mutex);release=true;}gate.notify_all();
    Wait([&]{p.Pump();return f.data.workStorage.size()==4;},"all original uploads drained after STOP");
    Check(f.data.liveStorageText==L"newer state","old receipt overwrote newer product storage UI");
    Check(!f.data.storagePending&&f.data.machine.stopRequested,"upload drain cleared STOP latch");
    {std::lock_guard<std::mutex> lock(mutex);
        Check(sent.size()==originals.size(),"upload lost or automatically duplicated");
        for(size_t i=0;i<sent.size();++i){
            Check(sent[i].inspection_id==originals[i]->inspection_id&&sent[i].request_id==originals[i]->request_id&&
                sent[i].body==originals[i]->body&&sent[i].boundary==originals[i]->boundary&&
                sent[i].metadata==originals[i]->metadata&&sent[i].images==originals[i]->images&&
                sent[i].top_request==originals[i]->top_request&&sent[i].final_request==originals[i]->final_request&&
                urls[i]==base&&modes[i],
                "queued immutable UUID/body/pictures/destination changed");
            Check(f.data.workStorage[i].workId==701&&f.data.workStorage[i].requestId==CString(CStringA(originals[i]->request_id.c_str())),"receipt rebound work/request");
        }
    }
}
static void BeforeNextTop(const fs::path& fixture,const std::vector<std::shared_ptr<const integration::Upload>>& uploads){
    const auto ini=fixture/"vision.ini";SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",ini.c_str());
    ControlFixture f;f.Bind();f.Live();f.WorkAndFrames();f.data.pcInspectionOwner=false;
    CVisionIntegration p(f.data,f.serial);p.Pump();
    std::promise<integration::UploadRecovery> hold;ContinuousVisionChecks::HoldRecovery(p,hold.get_future());
    Check(ContinuousVisionChecks::Queue(p,uploads[0],L"http://127.0.0.1:1/frozen")&&
        ContinuousVisionChecks::Queue(p,uploads[1],L"http://127.0.0.1:1/frozen"),"pre-TOP backlog fixture");
    Request(f,p,1,1);
    Check(f.data.machine.stopRequested&&!ContinuousVisionChecks::HasCycle(p),"next TOP started despite full upload waiting queue");
    Check(ContinuousVisionChecks::Waiting(p)==2,"pre-TOP STOP discarded pending upload");
    Check(!f.Wrote("TOP_RESULT "+f.session+" 1 1 CAMERA_MODULE PASS"),"backpressure performed new inference/result");
    // Prevent any default HTTP sender at destruction; no extra Pump follows.
    hold.set_value({});SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
}
int wmain(int argc,wchar_t** argv){
    try{
        Check(argc>=2,"repository root required");const fs::path root=argv[1];
        const auto fixture=root/"build/continuous-vision-fixtures"/std::to_string(GetTickCount64());fs::create_directories(fixture);
        const auto completed=ContinuousPictures(root,fixture);CancellationBoundaries(fixture,completed);
        const auto uploads=FrozenUploads(root);
        BacklogAndLateReceipts(uploads);BeforeNextTop(fixture,uploads);
        std::cout<<"PASS "<<checks<<" continuous vision/backpressure assertions; saved photos/MemoryChannel/injected uploader only\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL continuous vision after "<<checks<<": "<<e.what()<<"\n";return 1;}
}
