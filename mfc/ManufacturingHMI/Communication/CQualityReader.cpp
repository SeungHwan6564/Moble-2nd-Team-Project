#include "pch.h"
#include "CQualityReader.h"
#include "CApiClient.h"
#include "CQualityParser.h"
#include <algorithm>
#include <chrono>
#include <objbase.h>
#pragma comment(lib, "ole32.lib")

namespace
{
    constexpr size_t AckLimit = 100;
    constexpr ULONGLONG PollIntervalMs = 5000;
    const wchar_t* AlertsPath = L"/api/v1/quality/alerts?status=OPEN&limit=100";
    const wchar_t* SummaryPath = L"/api/v1/quality/summary";

    CString NormalizedBase(CString base)
    {
        base.Trim(); base.MakeLower();
        if (base.Right(1) == L"/") base.Delete(base.GetLength() - 1);
        return base;
    }

    bool SafeAlertId(const CString& id)
    {
        if (id.IsEmpty() || id.GetLength() > 128) return false;
        for (int i = 0; i < id.GetLength(); ++i)
        {
            const auto c = id[i];
            if (!((c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') ||
                (c >= L'a' && c <= L'z') || c == L'-' || c == L'_')) return false;
        }
        return true;
    }

    bool NewRequestId(CString& id)
    {
        GUID value{};
        if (FAILED(CoCreateGuid(&value))) return false;
        id.Format(L"%08lx%04x%04x%02x%02x%02x%02x%02x%02x%02x%02x",
            static_cast<unsigned long>(value.Data1), static_cast<unsigned>(value.Data2),
            static_cast<unsigned>(value.Data3), static_cast<unsigned>(value.Data4[0]),
            static_cast<unsigned>(value.Data4[1]), static_cast<unsigned>(value.Data4[2]),
            static_cast<unsigned>(value.Data4[3]), static_cast<unsigned>(value.Data4[4]),
            static_cast<unsigned>(value.Data4[5]), static_cast<unsigned>(value.Data4[6]),
            static_cast<unsigned>(value.Data4[7]));
        return id.GetLength() == 32;
    }

    QualityReadEvent ResponseEvent(QualityReadEvent::Kind kind,
        std::uint64_t sequence, const ApiResponse& response)
    {
        QualityReadEvent event; event.kind = kind; event.sequence = sequence;
        event.success = response.success; event.httpStatus = response.statusCode;
        event.transportError = response.transportError; event.error = response.error;
        return event;
    }
}

CQualityReader::~CQualityReader()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_terminate = true; m_enabled = false;
        if (m_config.cancelled) m_config.cancelled->store(true);
        m_inbox.clear(); m_ackQueue.clear();
    }
    m_wake.notify_all();
    if (m_worker.joinable()) m_worker.join();
}

std::uint64_t CQualityReader::Start(const CString& base)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_config.cancelled) m_config.cancelled->store(true);
    const CString normalized = NormalizedBase(base);
    // Ambiguous failed acknowledgements remain the same logical action on this
    // server, including Stop/Start. Never reuse that action on another server.
    if (m_actionBase != normalized) { m_actions.clear(); m_actionBase = normalized; }
    for (auto& pair : m_actions) pair.second.pending = false;
    m_config = {normalized, ++m_generation, std::make_shared<std::atomic_bool>(false)};
    m_enabled = true; m_inbox.clear(); m_ackQueue.clear();
    if (!m_worker.joinable()) m_worker = std::thread(&CQualityReader::Run, this);
    m_wake.notify_all();
    return m_generation;
}

std::uint64_t CQualityReader::Stop()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_config.cancelled) m_config.cancelled->store(true);
    m_enabled = false; ++m_generation; m_inbox.clear(); m_ackQueue.clear();
    for (auto& pair : m_actions) pair.second.pending = false;
    m_wake.notify_all();
    return m_generation;
}

bool CQualityReader::TryPop(QualityReadEvent& event)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_inbox.empty()) return false;
    event = std::move(m_inbox.front()); m_inbox.pop_front();
    return true;
}

bool CQualityReader::Acknowledge(const CString& alertId, CString& error)
{
    error.Empty();
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_enabled || m_terminate)
    { error = L"검사 서버 연결 후 알림을 확인해 주세요."; return false; }
    if (!SafeAlertId(alertId))
    { error = L"알림 ID 형식 오류"; return false; }
    if (!CApiClient::ValidateBaseUrl(m_config.base, error)) return false;
    auto existing = m_actions.find(alertId);
    if (existing != m_actions.end() && existing->second.pending)
    { error = L"알림 확인 요청 처리 중"; return false; }
    // Keep every accepted acknowledgement result until the UI consumes it.
    // Backpressure bounds the inbox without ever discarding an ACK event.
    const auto unread = static_cast<size_t>(std::count_if(m_inbox.begin(), m_inbox.end(),
        [](const QualityReadEvent& event) { return event.kind == QualityReadEvent::Kind::Acknowledgement; }));
    const auto pending = static_cast<size_t>(std::count_if(m_actions.begin(), m_actions.end(),
        [](const auto& pair) { return pair.second.pending; }));
    if (unread + pending >= AckLimit || (existing == m_actions.end() && m_actions.size() >= AckLimit))
    { error = L"이전 알림 확인 결과를 확인한 뒤 다시 시도해 주세요."; return false; }
    if (existing == m_actions.end())
    {
        AckAction action; action.alertId = alertId;
        if (!NewRequestId(action.requestId))
        { error = L"알림 확인 요청 ID 생성 실패"; return false; }
        action.body.Format(L"{\"request_id\":\"%s\",\"actor\":\"MFC_OPERATOR\",\"note\":\"알림 확인\"}",
            action.requestId.GetString());
        existing = m_actions.emplace(alertId, std::move(action)).first;
    }
    existing->second.pending = true;
    m_ackQueue.push_back(alertId);
    m_wake.notify_all();
    return true;
}

std::uint64_t CQualityReader::NextSequence()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return ++m_sequence;
}

void CQualityReader::Emit(const RequestConfig& config, QualityReadEvent event)
{
    if (config.cancelled->load()) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_enabled || m_terminate || m_generation != config.generation) return;
    event.generation = config.generation; event.receivedTick = GetTickCount64();
    if (event.kind != QualityReadEvent::Kind::Acknowledgement)
    {
        // Coalesce stale snapshots only. Accepted acknowledgement results are
        // never replaced by a later poll or by the other endpoint's response.
        const auto kind = event.kind;
        m_inbox.erase(std::remove_if(m_inbox.begin(), m_inbox.end(),
            [kind](const QualityReadEvent& old) { return old.kind == kind; }), m_inbox.end());
    }
    m_inbox.push_back(std::move(event));
}

void CQualityReader::CompleteAction(const RequestConfig& config, const CString& id, bool success)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_generation != config.generation) return;
    const auto action = m_actions.find(id);
    if (action == m_actions.end()) return;
    if (success) m_actions.erase(action);
    else action->second.pending = false;
}

void CQualityReader::ReadAlerts(const RequestConfig& config, std::uint64_t sequence)
{
    CApiClient client; client.SetBaseUrl(config.base);
    const auto response = client.Get(AlertsPath, config.cancelled.get());
    auto event = ResponseEvent(QualityReadEvent::Kind::Alerts, sequence, response);
    if (response.success)
    {
        QualityAlertList list; CString error;
        if (ParseQualityAlerts(response.body, list, error))
        {
            // A full authoritative OPEN list can retire failed actions whose
            // alerts are no longer open. Do not infer absence from a capped list.
            if (!list.atLimit)
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (m_generation == config.generation)
                    for (auto it = m_actions.begin(); it != m_actions.end(); )
                    {
                        const bool open = std::any_of(list.items.begin(), list.items.end(),
                            [&](const QualityNotice& notice) { return notice.id == it->first; });
                        if (!it->second.pending && !open) it = m_actions.erase(it);
                        else ++it;
                    }
            }
            event.alerts = std::make_shared<const QualityAlertList>(std::move(list));
        }
        else { event.success = false; event.error = L"품질 알림 응답 형식 오류 · " + error; }
    }
    Emit(config, std::move(event));
}

void CQualityReader::ReadSummary(const RequestConfig& config, std::uint64_t sequence)
{
    CApiClient client; client.SetBaseUrl(config.base);
    const auto response = client.Get(SummaryPath, config.cancelled.get());
    auto event = ResponseEvent(QualityReadEvent::Kind::Summary, sequence, response);
    if (response.success)
    {
        QualitySummary summary; CString error;
        if (ParseQualitySummary(response.body, summary, error))
            event.summary = std::make_shared<const QualitySummary>(std::move(summary));
        else { event.success = false; event.error = L"품질 현황 응답 형식 오류 · " + error; }
    }
    Emit(config, std::move(event));
}

void CQualityReader::SendAcknowledgement(const RequestConfig& config, const AckAction& action,
    std::uint64_t sequence)
{
    CApiClient client; client.SetBaseUrl(config.base);
    const auto response = client.Post(L"/api/v1/quality/alerts/" + action.alertId + L"/acknowledgements",
        action.body, config.cancelled.get());
    auto event = ResponseEvent(QualityReadEvent::Kind::Acknowledgement, sequence, response);
    event.alertId = action.alertId; event.requestId = action.requestId;
    if (response.success)
    {
        CString error;
        if (!ParseQualityAcknowledgement(response.body, action.alertId, event.acknowledgement, error))
        { event.success = false; event.error = L"알림 확인 응답 형식 오류 · " + error; }
        else if (!event.acknowledgement.saved || event.acknowledgement.alertId != action.alertId ||
            event.acknowledgement.status != L"ACKNOWLEDGED")
        { event.success = false; event.error = L"서버의 알림 확인 저장 완료를 확인하지 못했습니다."; }
    }
    CompleteAction(config, action.alertId, event.success);
    Emit(config, std::move(event));
}

void CQualityReader::Run()
{
    std::unique_lock<std::mutex> lock(m_mutex);
    std::uint64_t activeGeneration = 0;
    ULONGLONG nextPoll = 0;
    bool summaryPending = false;
    while (!m_terminate)
    {
        m_wake.wait(lock, [&] { return m_terminate || m_enabled; });
        if (m_terminate) break;
        const RequestConfig config = m_config;
        if (activeGeneration != config.generation)
        { activeGeneration = config.generation; nextPoll = 0; summaryPending = false; }
        QualityReadEvent::Kind kind;
        AckAction action;
        if (!m_ackQueue.empty())
        {
            const CString id = m_ackQueue.front(); m_ackQueue.pop_front();
            const auto found = m_actions.find(id);
            if (found == m_actions.end()) continue;
            action = found->second; kind = QualityReadEvent::Kind::Acknowledgement;
        }
        else if (summaryPending) kind = QualityReadEvent::Kind::Summary;
        else if (GetTickCount64() >= nextPoll) kind = QualityReadEvent::Kind::Alerts;
        else
        {
            const auto now = GetTickCount64();
            const auto remaining = nextPoll > now ? nextPoll - now : 0;
            m_wake.wait_for(lock, std::chrono::milliseconds(remaining), [&] {
                return m_terminate || !m_enabled || m_generation != config.generation || !m_ackQueue.empty();
            });
            continue;
        }
        const auto sequence = ++m_sequence;
        m_busy.store(true);
        lock.unlock();
        try
        {
            if (kind == QualityReadEvent::Kind::Acknowledgement) SendAcknowledgement(config, action, sequence);
            else if (kind == QualityReadEvent::Kind::Alerts) ReadAlerts(config, sequence);
            else ReadSummary(config, sequence);
        }
        catch (...)
        {
            QualityReadEvent event; event.kind = kind; event.sequence = sequence;
            event.error = L"품질 데이터 처리 중 내부 오류 · 갱신 실패";
            if (kind == QualityReadEvent::Kind::Acknowledgement)
            {
                event.alertId = action.alertId; event.requestId = action.requestId;
                CompleteAction(config, action.alertId, false);
            }
            Emit(config, std::move(event));
        }
        if (kind == QualityReadEvent::Kind::Acknowledgement && !config.cancelled->load())
        {
            // A lost response may still mean the server saved the action.
            // Refresh OPEN after both successful and ambiguous failed posts.
            const auto refreshSequence = NextSequence();
            try { ReadAlerts(config, refreshSequence); }
            catch (...)
            {
                QualityReadEvent event; event.kind = QualityReadEvent::Kind::Alerts;
                event.sequence = refreshSequence; event.error = L"품질 알림 재조회 중 내부 오류";
                Emit(config, std::move(event));
            }
        }
        m_busy.store(false);
        lock.lock();
        if (m_generation != config.generation) continue;
        if (kind == QualityReadEvent::Kind::Alerts) summaryPending = true;
        else if (kind == QualityReadEvent::Kind::Summary)
        { summaryPending = false; nextPoll = GetTickCount64() + PollIntervalMs; }
    }
    m_busy.store(false);
}
