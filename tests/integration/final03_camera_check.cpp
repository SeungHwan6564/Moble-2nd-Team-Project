// Device-free handoff checks. No CameraFrames, VideoCapture or Win32 COM opens.
#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"
#include "Core/CVisionIntegration.h"
#include <fstream>

static integration::CameraPreview Frame(int role,std::uint64_t sequence,ULONGLONG tick,
    const std::vector<unsigned char>& image){
    integration::CameraPreview f;f.role=role;f.sequence=sequence;f.received_tick_ms=tick;
    f.connected=true;f.image=image;return f;
}
static void CameraHandoff(const std::filesystem::path& root){
    std::ifstream input(root/"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg",std::ios::binary);
    std::vector<unsigned char> image((std::istreambuf_iterator<char>(input)),{});
    Check(!image.empty(),"recorded image fixture missing");
    ControlFixture f;f.Bind();f.Live();BindMockWork(f.data,root,L"MIXED");
    f.data.apiConnected=true;f.data.pcInspectionOwner=true;
    Check(f.data.StartBlockedReason().Find(L"TOP 카메라")>=0,"missing TOP evidence did not block START");
    const auto writes=f.memory->Writes();const auto inspection=f.data.currentInspection.phase;
    auto top=Frame(0,1,GetTickCount64(),image);
    CVisionIntegration::PublishCameraFrames(f.data,{top});
    Check(f.data.CameraFresh(L"TOP",GetTickCount64()),"capture handoff not fresh");
    Check(!f.commands.CanSubmit(L"AUTO_START"),"mixed AUTO must await LEFT/RIGHT even when TOP is fresh");
    Check(f.memory->Writes()==writes,"camera handoff emitted equipment command");
    Check(f.data.currentInspection.phase==inspection&&!f.data.currentInspection.hasContext,"preview fabricated inspection");
    Check(!f.data.CameraFresh(L"LEFT",GetTickCount64()),"TOP frame fabricated LEFT evidence");
    Check(!f.data.Camera(L"TOP")->demo,"capture handoff labelled as demo");

    auto stale=Frame(0,2,GetTickCount64()-3000,image);
    // A new consumer starts with an old camera sample: queue drain must not redate it.
    CDataManager delayed;CVisionIntegration::PublishCameraFrames(delayed,{stale});
    Check(delayed.Camera(L"TOP")->receivedTick==stale.received_tick_ms,"queued old frame was retimestamped");
    Check(!delayed.CameraFresh(L"TOP",GetTickCount64()),"old queued frame became fresh");
    Check(!f.data.CameraFresh(L"TOP",top.received_tick_ms+2001),"silent capture never expired");
    auto next=Frame(0,3,GetTickCount64(),image);CVisionIntegration::PublishCameraFrames(f.data,{next});
    CVisionIntegration::PublishCameraFrames(f.data,{top});
    Check(f.data.Camera(L"TOP")->sequence==3,"out-of-order frame replaced latest");
    auto repeat=next;repeat.received_tick_ms=GetTickCount64();CVisionIntegration::PublishCameraFrames(f.data,{repeat});
    Check(f.data.Camera(L"TOP")->receivedTick==next.received_tick_ms,"same capture sequence refreshed freshness");

    integration::CameraPreview failed;failed.role=0;failed.error="MOCK camera disconnected";
    CVisionIntegration::PublishCameraFrames(f.data,{failed});
    Check(!f.data.CameraFresh(L"TOP",GetTickCount64()),"camera error retained readiness");
    Check(!f.commands.CanSubmit(L"AUTO_START"),"camera error still allowed START");
    CVisionIntegration::PublishCameraFrames(f.data,{next});
    Check(!f.data.CameraFresh(L"TOP",GetTickCount64()),"old sample restored disconnected stream");
    next.sequence=4;next.received_tick_ms=GetTickCount64();CVisionIntegration::PublishCameraFrames(f.data,{next});
    Check(f.data.CameraFresh(L"TOP",GetTickCount64()),"new real sample did not restore evidence");
    auto malformed=next;malformed.sequence=5;malformed.image.clear();CVisionIntegration::PublishCameraFrames(f.data,{malformed});
    Check(!f.data.CameraFresh(L"TOP",GetTickCount64()),"empty frame accepted");
    malformed=next;malformed.sequence=5;malformed.received_tick_ms=GetTickCount64()+10000;
    CVisionIntegration::PublishCameraFrames(f.data,{malformed});
    Check(!f.data.CameraFresh(L"TOP",GetTickCount64()),"future timestamp accepted");
    auto foreign=next;foreign.role=3;CVisionIntegration::PublishCameraFrames(f.data,{foreign});
    Check(!f.data.CameraFresh(L"TOP",GetTickCount64()),"invalid role changed TOP state");
    next.sequence=6;next.received_tick_ms=GetTickCount64();CVisionIntegration::PublishCameraFrames(f.data,{next});
    BindMockWork(f.data,root,L"MIXED"); // Mixed AUTO requires all three independent capture roles.
    Check(f.data.StartBlockedReason().Find(L"측면 카메라")>=0,"MCP missing side cameras allowed");
    auto left=Frame(1,1,GetTickCount64(),image),right=Frame(2,1,GetTickCount64(),image);
    CVisionIntegration::PublishCameraFrames(f.data,{left});
    Check(!f.commands.CanSubmit(L"AUTO_START"),"LEFT alone fabricated RIGHT readiness");
    CVisionIntegration::PublishCameraFrames(f.data,{right});
    Check(f.commands.CanSubmit(L"AUTO_START"),"MCP three-role readiness blocked");
    Check(f.memory->Writes()==writes,"preview caused START/HOME/inspection result transmission");
    Check(f.commands.Submit(L"AUTO_STOP"),"explicit mock STOP rejected");
    f.Until([&]{return f.Wrote("!");},"mock priority STOP");
    top.sequence=7;top.received_tick_ms=GetTickCount64();CVisionIntegration::PublishCameraFrames(f.data,{top});
    Check(f.data.machine.stopRequested&&!f.commands.CanSubmit(L"AUTO_START"),"fresh preview cleared STOP latch");
    Check(!f.Wrote("START")&&!f.Wrote("HOME1")&&!f.Wrote("HOME2"),"preview automatically moved hardware");
}
static void FileModeHasNoLiveEvidence(const std::filesystem::path& root){
    integration::Options options;options.model_config=root/"integration/pc/config/yolo.yml";
    options.top_file=root/"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg";
    integration::Engine engine(options);Check(engine.preview().empty(),"file fixture published live evidence");
    integration::AsyncWorker worker(options);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    Check(worker.drain_frames().empty(),"file-mode worker fabricated live camera");
    Check(worker.drain().empty(),"idle worker inspected without MCU request");
    worker.cancel();Check(worker.drain_frames().empty(),"cancel fabricated camera evidence");
    Check(worker.submit({1,"F03_FILE","TOP",1,1}),"explicit recorded-image request rejected");
    std::vector<integration::Reply> replies;
    Wait([&]{replies=worker.drain();return !replies.empty();},"recorded-image worker reply");
    Check(replies.size()==1&&replies[0].completed&&replies[0].product=="CAMERA_MODULE","recorded inspection regression");
    Check(worker.drain_frames().empty(),"inspection result became live readiness");
}
int wmain(int argc,wchar_t** argv){
    try{Check(argc==2,"root required");CameraHandoff(argv[1]);FileModeHasNoLiveEvidence(argv[1]);
        std::cout<<"PASS "<<checks<<" FINAL-03 camera handoff assertions; recorded image/mock camera metadata/MemoryChannel only; no physical camera, COM or API\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL FINAL03 after "<<checks<<": "<<e.what()<<"\n";return 1;}
}
