#pragma once
#include "../Models/CurrentInspection.h"
#include "../Models/MachineStatus.h"
#include <atomic>
#include <functional>
#include <memory>

class InspectionCancellation
{
public:
    bool IsCancelled() const;
    ULONGLONG DeadlineTick() const { return m_deadline; }
private:
    friend class CInspectionWorker;
    std::shared_ptr<std::atomic_bool> m_cancelled;
    ULONGLONG m_deadline = 0;
};

// UI calls SetHandler/Pump/Cancel/State. The injected inspection function runs
// on one worker, owns its dependencies and must honor cancellation/deadline.
// No handler is registered by default. No serial/HTTP/storage/count side effect.
class CInspectionWorker
{
public:
    using Handler = std::function<ApiInspectionSnapshot(
        const MegaRequestContext&, const InspectionCancellation&)>;
    CInspectionWorker();
    ~CInspectionWorker();
    CInspectionWorker(const CInspectionWorker&) = delete;
    CInspectionWorker& operator=(const CInspectionWorker&) = delete;
    void SetHandler(Handler handler, ULONGLONG timeoutMs = 5000);
    void Pump(const MachineStatus& machine);
    void Cancel(const CString& reason = L"검사 취소");
    const CurrentInspectionState& State() const { return m_view; }
private:
    struct Shared;
    std::shared_ptr<Shared> m_shared;
    Handler m_handler;
    ULONGLONG m_timeoutMs = 5000;
    std::uint64_t m_sequence = 0;
    MegaRequestContext m_seen;
    CurrentInspectionState m_view;
    InspectionCancellation m_token;
    bool m_active = false;
    void Begin(const MegaRequestContext& context);
    void CancelActive();
    void ApplyResult(const ApiInspectionSnapshot& result, const CString& error);
};
