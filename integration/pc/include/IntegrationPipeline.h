#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <map>
#include <string>
#include <vector>

namespace integration {
struct ModelIdentity {std::string model,criteria;};
ModelIdentity model_identity(const std::filesystem::path&);
// A request lease mirrors the MCU context. This is not a second equipment FSM.
struct ProductRecipe {
    std::string product,token,model,criteria;
    bool operator==(const ProductRecipe& x) const {
        return product==x.product&&token==x.token&&model==x.model&&criteria==x.criteria;
    }
};
struct Request {
    std::uint64_t connection=0;
    std::string session,view;
    std::uint32_t passage=0,request=0;
    int work_order_id=0;
    // Work scope controls storage eligibility only. YOLO alone identifies product.
    std::string work_product,recipe_token,model_version,criteria_version;
    std::uint64_t work_revision=0;
    std::vector<ProductRecipe> product_recipes; // Frozen once at MCU TOP entry.
    bool operator==(const Request& rhs) const;
};
struct Options {
    std::filesystem::path model_config;
    int work_order_id=0;
    bool live_cameras=false, camera_mapping_confirmed=false;
    int top_device=-1,left_device=-1,right_device=-1;
    std::filesystem::path top_file,left_file,right_file;
    std::filesystem::path evidence_dir; // Local evidence only; no automatic resend.
};
struct Upload {
    int work_order_id=0;
    Request top_request, final_request; // Local immutable provenance, not new API fields.
    std::string inspection_id,request_id,metadata,boundary,body;
    std::map<std::string,std::vector<unsigned char>> images;
    std::string applied_recipe_token;
};
struct Reply {
    Request context;
    std::string inspection_id,command,error,product,top,left,right;
    bool completed=false;
    std::vector<unsigned char> top_png,left_png,right_png;
    std::vector<int> left_pins,right_pins;
    std::shared_ptr<const Upload> upload;
    std::string storage_note;
    std::string applied_recipe_token,evidence_path,evidence_error;
    // Completed DEFECT+HOLD is storable; MCU routing remains unchanged.
    bool finalization_pending() const { return false; }

};
// Raw live-camera preview only. No judgement, request lease or equipment action.
struct CameraPreview {
    int role=-1;
    std::uint64_t sequence=0, received_tick_ms=0;
    bool connected=false;
    std::vector<unsigned char> image;
    std::string error;
};
struct UploadReceipt { bool saved=false,validated=false,retryable=false; std::string reason,passage_id; };
struct RecoveredUpload { int work_order_id=0; std::string inspection_id,request_id; UploadReceipt receipt; };
struct UploadRecovery {
    bool scanned=false;
    std::size_t pending=0,completed=0,validated=0,review=0,blocked=0;
    std::vector<RecoveredUpload> results;
    std::string error;
};
UploadRecovery retry_pending_uploads(const std::filesystem::path&,const std::wstring&,bool validate_only,bool force=false);
UploadReceipt send_upload(const Upload&,const std::wstring& url,bool validate_only=true);
UploadReceipt persist_upload(const Upload&,const std::filesystem::path& outbox,const std::wstring& url,bool validate_only=true);

// Owns a single loaded ONNX model and camera objects. Use on one worker only.
// Frames are requested only for the view requested by the MCU.
class Engine {
public:
    explicit Engine(Options);
    ~Engine();
    Reply inspect(const Request&);
    std::vector<CameraPreview> preview();
    void reset();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// UI/transport lease gate: STOP, disconnect or timeout invalidates outstanding
// completion and any queued result. Never automatically starts equipment.
class RequestGate {
public:
    bool begin(const Request&,std::uint64_t now,std::uint64_t timeout_ms=25000);
    bool accept(const Request&,std::uint64_t now);
    void cancel();
    bool pending() const { return pending_; }
private:
    Request current_;
    std::uint64_t deadline_=0;
    bool pending_=false;
    std::vector<Request> seen_;
};

class AsyncWorker {
public:
    explicit AsyncWorker(Options);
    ~AsyncWorker();
    bool submit(const Request&);
    void cancel();
    std::vector<Reply> drain();
    std::vector<CameraPreview> drain_frames();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
