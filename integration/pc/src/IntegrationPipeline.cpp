#define NOMINMAX
#include "IntegrationPipeline.h"
#include "automatic/yolo_top_inspector.h"
#include "automatic/camera_frames.h"
#include "automatic/submission.h"
#include "automatic/http_result_client.h"
#include "automatic/outbox.h"
#include "automatic/transfer_images.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <array>
#include <optional>
#include <chrono>

namespace integration {
ModelIdentity model_identity(const std::filesystem::path& path){
    cv::FileStorage file(path.string(),cv::FileStorage::READ);ModelIdentity value;
    file["model_version"]>>value.model;file["criteria_version"]>>value.criteria;
    if(value.model.empty()||value.criteria.empty())throw std::runtime_error("Model/criteria identity missing");return value;
}
bool Request::operator==(const Request& x) const {
    return connection==x.connection && session==x.session && passage==x.passage && request==x.request && view==x.view &&
        work_order_id==x.work_order_id&&work_revision==x.work_revision&&recipe_token==x.recipe_token&&work_product==x.work_product&&model_version==x.model_version&&criteria_version==x.criteria_version&&product_recipes==x.product_recipes;
}
static bool valid(const Request& r) {
    return r.connection && r.passage && r.request && !r.session.empty() && r.session.size()<=31 &&
        r.session.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos &&
        (r.view=="TOP" || r.view=="SIDE_LEFT_RIGHT");
}
bool RequestGate::begin(const Request& r,std::uint64_t now,std::uint64_t timeout) {
    const bool repeated=std::any_of(seen_.begin(),seen_.end(),[&](const Request& old){
        return old.connection==r.connection&&old.session==r.session&&old.passage==r.passage&&old.request==r.request&&old.view==r.view;
    });
    if(!valid(r)||pending_||!timeout||timeout>120000||seen_.size()>=100000||
        repeated)return false;
    current_=r;seen_.push_back(r);deadline_=now+timeout;pending_=true;return true;
}
bool RequestGate::accept(const Request& r,std::uint64_t now) {
    if(!pending_||!(current_==r))return false;
    pending_=false;return now<deadline_;
}
void RequestGate::cancel(){pending_=false;}
static std::string judgment(TopJudgment j){return j==TopJudgment::Pass?"PASS":j==TopJudgment::Defect?"DEFECT":"HOLD";}
static void png(const cv::Mat& image,std::vector<unsigned char>& out){
    if(!image.empty()&&!cv::imencode(".png",image,out))throw std::runtime_error("Display PNG encoding failed");
}
struct Engine::Impl {
    Options options;
    YoloTopInspector yolo;
    std::unique_ptr<CameraFrames> cameras;
    CycleResult cycle;
    Request top_context;
    std::string applied_recipe;
    std::array<std::uint64_t,3> preview_sequence{};
    std::array<std::string,3> preview_error{};
    explicit Impl(Options o):options(std::move(o)),yolo(options.model_config) {
        if(options.live_cameras){
            if(!options.camera_mapping_confirmed || options.top_device<0 || options.left_device<0 || options.right_device<0)
                throw std::runtime_error("Confirm TOP/LEFT/RIGHT device mapping before live capture");
            CameraSettings settings;settings.top_device=options.top_device;
            settings.left_device=options.left_device;settings.right_device=options.right_device;
            cameras=std::make_unique<CameraFrames>(settings);
        }
    }
    cv::Mat frame(int role) {
        if(cameras)return cameras->fresh(role);
        const auto& p=role==0?options.top_file:role==1?options.left_file:options.right_file;
        if(p.empty())throw std::runtime_error("No fixture file configured for requested camera role");
        std::ifstream in(p,std::ios::binary);
        std::vector<unsigned char> b((std::istreambuf_iterator<char>(in)),{});
        cv::Mat image=cv::imdecode(b,cv::IMREAD_COLOR);
        if(image.empty())throw std::runtime_error("Capture/file decode failed for role "+std::to_string(role));
        // 과거16:9 저장 사진 시험은 실제 카메라 설정과 구분한다.
        // 파일 입력에만 주변 여백을 더해4:3을 맞추며 제품을 찌그러뜨리거나 자르지 않는다.
        if(int64_t(image.cols)*3!=int64_t(image.rows)*4){
            const int units=std::max((image.cols+3)/4,(image.rows+2)/3);
            const int dx=units*4-image.cols,dy=units*3-image.rows;
            cv::Mat padded;cv::copyMakeBorder(image,padded,dy/2,dy-dy/2,dx/2,dx-dx/2,cv::BORDER_CONSTANT,{114,114,114});image=std::move(padded);
        }
        return image;
    }
    SideResult side(int role) {
        SideResult s;s.role=role;
        // Original v3 pin inspection. No threshold, search or numbering changes.
        const auto original=frame(role);
        s.inspection=inspect_live_frame(inspection_frame(original),role,"",DEFAULT_CONTRAST);
        s.inspection.capture_original=original;
        s.inspection.transfer_image=side_transfer_image(original,s.inspection);
        s.execution="Completed";s.inspected_at=inspection_time_iso();
        const auto& pins=s.inspection.pins;
        s.judgment=(!pins.valid||pins.numbering_ambiguous||s.inspection.location.numbering_ambiguous)?"HOLD":
            pins.missing_positions.empty()?"PASS":"DEFECT";
        s.reason=pins.message;
        if(s.judgment=="HOLD"&&s.reason.empty())s.reason="Pin evidence insufficient or numbering ambiguous";
        return s;
    }
};
Engine::Engine(Options options):impl_(std::make_unique<Impl>(std::move(options))){}
Engine::~Engine()=default;
void Engine::reset(){impl_->cycle={};impl_->top_context={};impl_->applied_recipe.clear();}
std::vector<CameraPreview> Engine::preview() {
    auto& state=*impl_;std::vector<CameraPreview> frames;
    if(!state.cameras)return frames; // File fixtures never become live evidence.
    for(int role=0;role<3;++role) {
        CameraPreview frame;frame.role=role;
        try {
            auto sample=state.cameras->latest(role); // No extra VideoCapture/fresh wait.
            if(!sample.error.empty())throw std::runtime_error(sample.error);
            if(sample.image.empty())throw std::runtime_error("Waiting for first camera frame");
            if(sample.sequence<=state.preview_sequence[role])continue;
            cv::Mat preview;cv::resize(sample.image,preview,{640,480},0,0,cv::INTER_AREA);
            if(!cv::imencode(".jpg",preview,frame.image,{cv::IMWRITE_JPEG_QUALITY,80}))
                throw std::runtime_error("Preview encoding failed");
            frame.sequence=sample.sequence;frame.received_tick_ms=sample.received_tick_ms;frame.connected=true;
            state.preview_sequence[role]=sample.sequence;state.preview_error[role].clear();
        }catch(const std::exception& e){
            frame.error=e.what();
            if(state.preview_error[role]==frame.error)continue;
            state.preview_error[role]=frame.error;
        }
        frames.push_back(std::move(frame));
    }
    return frames;
}
Reply Engine::inspect(const Request& r) {
    Reply out;out.context=r;
    if(!valid(r)){out.error="Invalid MCU inspection context";return out;}
    const auto prefix=r.session+" "+std::to_string(r.passage)+" "+std::to_string(r.request);
    try {
        auto& state=*impl_;
        if(r.view=="TOP") {
            reset();state.top_context=r;
            state.cycle.inspection_id=new_uuid();state.cycle.work_order_id=0;
            out.inspection_id=state.cycle.inspection_id;
            state.cycle.station_id="mfc-mega";state.cycle.event_id=r.session+"_"+std::to_string(r.passage);
            state.cycle.started_at=inspection_time_iso();
            TopCapture capture;capture.inspection_id=state.cycle.inspection_id;
            const auto original=state.frame(0);
            capture.image=inspection_frame(original);capture.captured_at=inspection_time_iso();
            png(original,out.top_png); // Preserve capture even if inference fails.
            // Reuse memory-frame YOLO directly; do not call the standalone
            // runner's STOP/event/DONE protocol or its immediate SIDE sequence.
            state.cycle.top=state.yolo.inspect(capture);
            state.cycle.top->capture_original=original;
            state.cycle.top->transfer_image=top_transfer_image(original,*state.cycle.top);
            const auto& t=*state.cycle.top;
            const auto recognized=t.product_type==TopProductType::MCP3008?std::string("MCP3008"):t.product_type==TopProductType::CameraModule?std::string("CAMERA_MODULE"):std::string("UNKNOWN");
            out.product=recognized;
            if((!r.model_version.empty()&&r.model_version!=t.model_version)||(!r.criteria_version.empty()&&r.criteria_version!=t.criteria_version))
                throw std::runtime_error("Applied local recipe/model/criteria mismatch");
            if(recognized!="UNKNOWN"&&!r.product_recipes.empty()) {
                const ProductRecipe* selected=nullptr;
                for(const auto& recipe:r.product_recipes)if(recipe.product==recognized){
                    if(selected)throw std::runtime_error("Ambiguous product inspection recipe");selected=&recipe;
                }
                if(!selected||selected->token.empty()||selected->model!=t.model_version||selected->criteria!=t.criteria_version)
                    throw std::runtime_error("Recognized product inspection recipe missing or version mismatch");
                state.applied_recipe=selected->token;
            }
            // A single-product work is a storage scope, never an inference veto.
            // MFC always provides the explicit scope; legacy standalone fixtures
            // without one retain their original work-id contract.
            const bool eligible=recognized=="UNKNOWN"||(r.work_product.empty()||r.work_product==recognized||
                (r.work_product=="MIXED"&&!r.product_recipes.empty()&&!state.applied_recipe.empty()));
            if(eligible)state.cycle.work_order_id=r.work_order_id>0?r.work_order_id:state.options.work_order_id;
            else out.storage_note="STORAGE_BLOCKED: unverified work/product association; original result retained";
            if(t.execution_status!=TopExecutionStatus::Completed||!t.judgment)
                throw std::runtime_error(t.reason.empty()?"TOP inference failed":t.reason);
            out.top=judgment(*t.judgment);
            out.product=t.product_type==TopProductType::MCP3008?"MCP3008":
                t.product_type==TopProductType::CameraModule?"CAMERA_MODULE":"UNKNOWN";
            out.command="TOP_RESULT "+prefix+" "+out.product+" "+out.top;
        } else {
            const auto& c=state.top_context;
            if(c.connection!=r.connection||c.session!=r.session||c.passage!=r.passage||r.request<=c.request||
                c.work_order_id!=r.work_order_id||c.work_revision!=r.work_revision||c.recipe_token!=r.recipe_token||c.work_product!=r.work_product||c.product_recipes!=r.product_recipes||
                c.model_version!=r.model_version||c.criteria_version!=r.criteria_version||
                !state.cycle.top||state.cycle.top->product_type!=TopProductType::MCP3008||!state.cycle.sides.empty())
                throw std::runtime_error("SIDE request has no matching MCP TOP context");
            state.cycle.sides.push_back(state.side(LEFT_CAMERA_ROLE));
            state.cycle.sides.push_back(state.side(RIGHT_CAMERA_ROLE));
            out.product="MCP3008";out.top=judgment(*state.cycle.top->judgment);
            out.left=state.cycle.sides[0].judgment;out.right=state.cycle.sides[1].judgment;
            out.command="SIDE_RESULT "+prefix+" "+out.left+" "+out.right;
        }
        out.inspection_id=state.cycle.inspection_id;
        out.applied_recipe_token=state.applied_recipe;
        png(state.cycle.top->transfer_image,out.top_png);
        if(!state.cycle.sides.empty()){
            png(state.cycle.sides[0].inspection.transfer_image,out.left_png);
            png(state.cycle.sides[1].inspection.transfer_image,out.right_png);
            out.left_pins=state.cycle.sides[0].inspection.pins.missing_pin_numbers;
            out.right_pins=state.cycle.sides[1].inspection.pins.missing_pin_numbers;
        }
        out.completed=true;
        bool final_ready=state.cycle.top->product_type==TopProductType::CameraModule||
            (out.product=="UNKNOWN"&&out.top=="HOLD")||state.cycle.sides.size()==2;
        if(final_ready&&state.cycle.work_order_id>0){
            state.cycle.execution="Completed";state.cycle.finished_at=inspection_time_iso();
            state.cycle.request_id=new_uuid();
            // Original uploader checks required views, IDs, PNG and work order.
            // An unset job blocks storage, not the stage result sent to the MCU.
            try {
                auto frozen=build_submission(state.cycle);
                auto upload=std::make_shared<Upload>();
                upload->inspection_id=frozen.inspection_id;upload->request_id=frozen.request_id;
                upload->work_order_id=state.cycle.work_order_id;
                upload->top_request=state.top_context;upload->final_request=r;
                upload->applied_recipe_token=state.applied_recipe;
                upload->metadata=std::move(frozen.metadata);upload->body=std::move(frozen.body);
                upload->boundary=std::move(frozen.boundary);upload->images=std::move(frozen.images);
                out.upload=std::move(upload);
            }catch(const std::exception& e){out.storage_note=e.what();}
        }else if(final_ready)out.storage_note="STORAGE_BLOCKED: work_order_id absent or product outside work scope; no API submission";
        else if(out.product=="UNKNOWN")out.storage_note="STORAGE_BLOCKED: product UNKNOWN; no assumed work/product association";
        else if(state.cycle.work_order_id==0)out.storage_note="STORAGE_BLOCKED: work/product association unverified; MCP SIDE still required";
        else out.storage_note="Required MCP SIDE information not yet received; no API submission";
    }catch(const std::exception& e){
        out.completed=false;out.error=e.what();out.upload.reset();
        out.command="INSPECT_ERROR "+prefix;
    }
    if(out.inspection_id.empty())out.inspection_id=impl_->cycle.inspection_id;
    if(out.applied_recipe_token.empty())out.applied_recipe_token=impl_->applied_recipe;
    // Evidence journal is separate from API outbox. It cannot be auto-retried or
    // reassigned to a later job. Runs on the existing vision worker, not the UI.
    if(!impl_->options.evidence_dir.empty()&&!out.inspection_id.empty())try {
        const auto path=impl_->options.evidence_dir/out.inspection_id/std::to_string(r.request);
        if(!std::filesystem::create_directories(path))throw std::runtime_error("Evidence already exists; refusing overwrite");
        cv::FileStorage f("",cv::FileStorage::WRITE|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
        f<<"inspection_id"<<out.inspection_id<<"mcu_session"<<r.session<<"mcu_connection"<<std::to_string(r.connection)
            <<"mcu_passage"<<std::to_string(r.passage)<<"mcu_request"<<std::to_string(r.request)<<"view"<<r.view
            <<"candidate_work_id"<<r.work_order_id<<"storage_work_id"<<impl_->cycle.work_order_id
            <<"work_recipe_token"<<r.recipe_token<<"applied_recipe_token"<<out.applied_recipe_token
            <<"model_version"<<r.model_version<<"criteria_version"<<r.criteria_version
            <<"product"<<out.product<<"top"<<out.top<<"left"<<out.left<<"right"<<out.right
            <<"completed"<<out.completed<<"error"<<out.error<<"storage_note"<<out.storage_note
            <<"database_saved"<<false<<"automatic_resend"<<false;
        f<<"capture_profile"<<(impl_->options.live_cameras?"TOP1600x1200_LEFT1280x960_RIGHT1600x1200_MJPEG_30FPS":"FILE_FIXTURE")
            <<"analysis_width"<<640<<"analysis_height"<<480<<"transfer_version"<<"roi-4x3-v1";
        if(impl_->cycle.top)f<<"top_capture_width"<<impl_->cycle.top->capture_original.cols
            <<"top_capture_height"<<impl_->cycle.top->capture_original.rows;
        std::ofstream file(path/"evidence.json",std::ios::binary);file<<f.releaseAndGetString();file.close();
        if(!file)throw std::runtime_error("Evidence JSON write failed");
        const std::vector<unsigned char>* images[]={&out.top_png,&out.left_png,&out.right_png};
        const char* names[]={"TOP.png","LEFT.png","RIGHT.png"};
        for(unsigned i=0;i<3;++i)if(!images[i]->empty()){
            std::ofstream image(path/names[i],std::ios::binary);image.write(reinterpret_cast<const char*>(images[i]->data()),images[i]->size());image.close();
            if(!image)throw std::runtime_error("Evidence image write failed");
        }
        // 전송용 확대 사진 외에 실제 촬영 원본도 로컬에 남긴다. API에는 기존대로 한 장만 보낸다.
        const auto original=[&](const char* name,const cv::Mat& mat){
            if(mat.empty())return;std::vector<unsigned char> bytes;png(mat,bytes);
            std::ofstream saved(path/name,std::ios::binary);saved.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
            saved.close();if(!saved)throw std::runtime_error("Original capture evidence write failed");
        };
        if(impl_->cycle.top)original("TOP-original.png",impl_->cycle.top->capture_original);
        for(const auto& side:impl_->cycle.sides)original(side.role==LEFT_CAMERA_ROLE?"LEFT-original.png":"RIGHT-original.png",side.inspection.capture_original);
        out.evidence_path=path.u8string();
    }catch(const std::exception& e){out.evidence_error=e.what();}
    return out;
}
struct AsyncWorker::Impl {
    Options options;std::thread thread;
    std::mutex mutex;std::condition_variable changed;
    std::deque<Request> jobs;std::deque<Reply> replies;
    std::array<std::optional<CameraPreview>,3> frames;
    std::atomic<std::uint64_t> epoch{1};bool quit=false,busy=false;
    explicit Impl(Options o):options(std::move(o)){
        thread=std::thread([this]{run();});
    }
    void run(){
        std::unique_ptr<Engine> engine;std::string init_error;
        try{engine=std::make_unique<Engine>(options);}catch(const std::exception& e){init_error=e.what();}
        std::uint64_t previous_epoch=0;
        for(;;){
            Request job;std::uint64_t token=0;bool preview=false;
            {std::unique_lock<std::mutex> lock(mutex);
                if(options.live_cameras)changed.wait_for(lock,std::chrono::milliseconds(150),[&]{return quit||!jobs.empty();});
                else changed.wait(lock,[&]{return quit||!jobs.empty();});
                if(quit)return;
                preview=jobs.empty();
                if(!preview){job=jobs.front();jobs.pop_front();busy=true;token=epoch.load();}}
            if(preview){
                if(engine){auto batch=engine->preview();std::lock_guard<std::mutex> lock(mutex);
                    if(!quit)for(auto& frame:batch)frames[static_cast<size_t>(frame.role)]=std::move(frame);}
                continue;
            }
            if(engine&&previous_epoch!=token)engine->reset();previous_epoch=token;
            Reply result;
            if(engine)result=engine->inspect(job);
            else{result.context=job;result.error=init_error;result.command="INSPECT_ERROR "+job.session+" "+std::to_string(job.passage)+" "+std::to_string(job.request);}
            {std::lock_guard<std::mutex> lock(mutex);busy=false;
                if(!quit&&token==epoch&&replies.size()<2)replies.push_back(std::move(result));}
        }
    }
    ~Impl(){ {std::lock_guard<std::mutex> lock(mutex);quit=true;++epoch;jobs.clear();}changed.notify_all();if(thread.joinable())thread.join(); }
};
AsyncWorker::AsyncWorker(Options o):impl_(std::make_unique<Impl>(std::move(o))){}
AsyncWorker::~AsyncWorker()=default;
bool AsyncWorker::submit(const Request& r){
    auto& p=*impl_;std::lock_guard<std::mutex> lock(p.mutex);
    if(!valid(r)||p.quit||p.busy||!p.jobs.empty())return false;p.jobs.push_back(r);p.changed.notify_one();return true;
}
void AsyncWorker::cancel(){auto& p=*impl_;std::lock_guard<std::mutex> lock(p.mutex);++p.epoch;p.jobs.clear();p.replies.clear();}
std::vector<Reply> AsyncWorker::drain(){auto& p=*impl_;std::lock_guard<std::mutex> lock(p.mutex);std::vector<Reply> out;
    while(!p.replies.empty()){out.push_back(std::move(p.replies.front()));p.replies.pop_front();}return out;}
std::vector<CameraPreview> AsyncWorker::drain_frames(){
    auto& p=*impl_;std::lock_guard<std::mutex> lock(p.mutex);std::vector<CameraPreview> out;
    for(auto& frame:p.frames)if(frame){out.push_back(std::move(*frame));frame.reset();}return out;
}
}
