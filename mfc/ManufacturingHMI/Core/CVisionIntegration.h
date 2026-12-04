#pragma once
#include "CDataManager.h"
#include "../Communication/CSerialManager.h"
#include "IntegrationPipeline.h"
#include <future>

// UI-thread adapter. Vision and HTTP execute on separate workers; no COM owner.
class CVisionIntegration {
public:
    using Clock = std::function<ULONGLONG()>;
    using UploadSender = std::function<integration::UploadReceipt(const integration::Upload&,
        const std::filesystem::path&,const std::wstring&,bool)>;
    CVisionIntegration(CDataManager&,CSerialManager&,Clock clock={},UploadSender uploader={});
    ~CVisionIntegration();
    void Pump();
    void Cancel();
    // UI-thread handoff shared with device-free checks. It changes camera
    // evidence only; it cannot start an inspection or send an equipment command.
    static void PublishCameraFrames(CDataManager&,const std::vector<integration::CameraPreview>&);
private:
    friend struct ContinuousVisionChecks; // Device-free scheduling/immutable-upload seam.
    CDataManager& m_data;
    CSerialManager& m_serial;
    Clock m_clock;
    UploadSender m_uploader;
    std::unique_ptr<integration::AsyncWorker> m_worker;
    integration::RequestGate m_gate;
    bool m_cancelled=false,m_api=false,m_validateOnly=true;
    std::uint64_t m_lastConnection=0,m_sequence=0;
    std::wstring m_url;
    std::filesystem::path m_outbox;
    std::future<integration::UploadReceipt> m_upload;
    std::future<integration::UploadRecovery> m_recovery;
    ULONGLONG m_lastRecoveryTick=0;
    std::string m_uploadInspectionId;
    struct UploadTask {std::shared_ptr<const integration::Upload> upload;std::wstring url;std::uint64_t revision=0;};
    std::deque<UploadTask> m_uploadQueue;
    std::shared_ptr<const integration::Upload> m_activeUpload;
    InspectionWorkBinding m_cycleWork;
    std::vector<integration::ProductRecipe> m_cycleRecipes;
    CString m_appliedRecipe;
    MegaRequestContext m_cycleContext;
    integration::Request BoundRequest(const MegaRequestContext&) const;
    MegaRequestContext m_activeContext;
    ULONGLONG m_deadlineTick=0;
    void RetireCycleLease();
    void StopForStorageBacklog();
    bool QueueCompletedUpload(std::shared_ptr<const integration::Upload>,const std::wstring&,std::uint64_t);
    void PumpUploads();
    void Pending(const MegaRequestContext&);
    void SetCurrent(const MegaRequestContext&,std::shared_ptr<const ApiInspectionSnapshot>,const CString&,const CString&);
    void Publish(const integration::Reply&);
};
