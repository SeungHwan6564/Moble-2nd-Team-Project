#pragma once
#include "../Models/QualityStatus.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

struct QualityReadEvent
{
    enum class Kind { Alerts, Summary, Acknowledgement };
    Kind kind = Kind::Alerts;
    bool success = false;
    std::uint64_t generation = 0, sequence = 0;
    ULONGLONG receivedTick = 0;
    int httpStatus = 0;
    DWORD transportError = 0;
    CString error, alertId, requestId;
    std::shared_ptr<const QualityAlertList> alerts;
    std::shared_ptr<const QualitySummary> summary;
    QualityAckResponse acknowledgement;
};

// Lazy, independent worker: OPEN alerts and summary every five seconds, with
// acknowledgement priority between requests. UI calls only queue work/events.
class CQualityReader
{
public:
    CQualityReader() = default;
    ~CQualityReader();
    CQualityReader(const CQualityReader&) = delete;
    CQualityReader& operator=(const CQualityReader&) = delete;
    std::uint64_t Start(const CString& base);
    std::uint64_t Stop();
    bool TryPop(QualityReadEvent& event);
    bool Acknowledge(const CString& alertId, CString& error);
    bool IsBusy() const { return m_busy.load(); }

private:
    friend class CHmiUiSmokeApp;
    struct RequestConfig
    {
        CString base;
        std::uint64_t generation = 0;
        std::shared_ptr<std::atomic_bool> cancelled;
    };
    struct AckAction
    {
        CString alertId, requestId, body;
        bool pending = false;
    };
    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::thread m_worker;
    std::deque<QualityReadEvent> m_inbox;
    std::deque<CString> m_ackQueue;
    std::map<CString, AckAction> m_actions;
    RequestConfig m_config;
    CString m_actionBase;
    bool m_enabled = false, m_terminate = false;
    std::uint64_t m_generation = 0, m_sequence = 0;
    std::atomic_bool m_busy{false};
    void Run();
    std::uint64_t NextSequence();
    void ReadAlerts(const RequestConfig&, std::uint64_t sequence);
    void ReadSummary(const RequestConfig&, std::uint64_t sequence);
    void SendAcknowledgement(const RequestConfig&, const AckAction&, std::uint64_t sequence);
    void CompleteAction(const RequestConfig&, const CString& alertId, bool success);
    void Emit(const RequestConfig&, QualityReadEvent event);
};
