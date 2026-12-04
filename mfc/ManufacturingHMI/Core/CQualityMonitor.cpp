#include "pch.h"
#include "CQualityMonitor.h"
#include <algorithm>
#include <set>

namespace
{
    constexpr std::size_t SeenLimit = 4096;
    unsigned Stage(const CString& severity)
    {
        if (severity == L"WARNING") return 1;
        if (severity == L"INSPECTION_REQUEST") return 2;
        return 0;
    }
    std::array<QualityCard, 3> EmptyCards()
    {
        std::array<QualityCard, 3> cards;
        cards[0].code = L"MCP_LABEL_MISSING"; cards[0].label = L"라벨 누락";
        cards[0].componentType = L"MCP3008";
        cards[1].code = L"MCP_PIN_MISSING"; cards[1].label = L"핀 누락";
        cards[1].componentType = L"MCP3008";
        cards[2].code = L"CAM_LENS_MISSING"; cards[2].label = L"렌즈 누락";
        cards[2].componentType = L"CAMERA_MODULE";
        return cards;
    }
}

CQualityMonitor::CQualityMonitor() : m_cards(EmptyCards()) {}

void CQualityMonitor::ResetSource()
{
    m_cards = EmptyCards(); m_records.clear(); m_pending.clear();
    m_seen.clear(); m_seenOrder.clear(); m_ack.clear();
    m_generation = m_alertSequence = m_summarySequence = 0;
    m_alertTick = m_summaryTick = 0;
    m_active = m_hasAlerts = m_alertsFresh = m_hasSummary = m_summaryFresh = m_atLimit = false;
    m_alertError.Empty(); m_summaryError.Empty();
}

void CQualityMonitor::Begin(std::uint64_t generation)
{
    m_generation = generation; m_alertSequence = m_summarySequence = 0;
    m_active = true; m_alertsFresh = m_summaryFresh = false;
    m_alertError.Empty(); m_summaryError.Empty(); m_pending.clear(); m_ack.clear();
    // Same-source reconnects keep both last values and id/stage popup memory.
}

void CQualityMonitor::Stop(std::uint64_t generation)
{
    m_generation = generation; m_active = m_alertsFresh = m_summaryFresh = false;
    m_pending.clear(); m_ack.clear(); m_alertError.Empty(); m_summaryError.Empty();
}

bool CQualityMonitor::ApplyAlerts(const QualityAlertList& list, std::uint64_t generation,
    std::uint64_t sequence, ULONGLONG tick)
{
    if (!m_active || generation != m_generation || sequence <= m_alertSequence || list.items.size() > 100)
        return false;
    std::set<CString> ids;
    for (const auto& item : list.items)
        if (item.id.IsEmpty() || item.status != L"OPEN" || !Stage(item.severity) ||
            !ids.insert(item.id).second) return false;

    m_alertSequence = sequence; m_alertTick = tick; m_hasAlerts = m_alertsFresh = true;
    m_alertError.Empty(); m_atLimit = list.atLimit || list.items.size() == 100;
    m_records.assign(list.items.begin(), list.items.end());
    // A queued notice removed by a later authoritative response must not open.
    m_pending.erase(std::remove_if(m_pending.begin(), m_pending.end(), [&](const QualityNotice& notice) {
        const auto* current = Find(notice.id);
        return !current || current->severity != notice.severity;
    }), m_pending.end());
    for (const auto& item : list.items)
    {
        const unsigned stage = Stage(item.severity);
        auto found = m_seen.find(item.id);
        if (found == m_seen.end())
        {
            while (m_seen.size() >= SeenLimit)
            { m_seen.erase(m_seenOrder.front()); m_seenOrder.pop_front(); }
            m_seen.emplace(item.id, stage); m_seenOrder.push_back(item.id);
            m_pending.push_back(item);
        }
        else if (stage > found->second)
        {
            found->second = stage;
            m_pending.erase(std::remove_if(m_pending.begin(), m_pending.end(), [&](const QualityNotice& notice) {
                return notice.id == item.id;
            }), m_pending.end());
            m_pending.push_back(item);
        }
    }
    for (auto it = m_ack.begin(); it != m_ack.end(); )
        if (!it->second.pending && !Find(it->first)) it = m_ack.erase(it);
        else ++it;
    return true;
}

bool CQualityMonitor::ApplySummary(const QualitySummary& summary, std::uint64_t generation,
    std::uint64_t sequence, ULONGLONG tick)
{
    if (!m_active || generation != m_generation || sequence <= m_summarySequence) return false;
    auto cards = EmptyCards();
    std::set<CString> keys;
    for (const auto& card : summary.cards)
    {
        if (!keys.insert(card.componentType + L"/" + card.code).second) return false;
        for (auto& target : cards)
            if (target.componentType == card.componentType && target.code == card.code)
                target = card;
    }
    m_cards = std::move(cards); m_summarySequence = sequence; m_summaryTick = tick;
    m_hasSummary = m_summaryFresh = true; m_summaryError.Empty();
    // Summary never creates notices, clears server alerts, or recalculates levels.
    return true;
}

void CQualityMonitor::FailAlerts(const CString& error, ULONGLONG)
{
    m_alertsFresh = false; m_alertError = error; m_pending.clear();
}

void CQualityMonitor::FailSummary(const CString& error, ULONGLONG)
{
    m_summaryFresh = false; m_summaryError = error;
}

bool CQualityMonitor::TryPop(QualityNotice& notice)
{
    if (!m_alertsFresh) return false;
    while (!m_pending.empty())
    {
        auto next = std::move(m_pending.front()); m_pending.pop_front();
        const auto* current = Find(next.id);
        if (current && current->severity == next.severity)
        { notice = *current; return true; }
    }
    return false;
}

CString CQualityMonitor::StatusText() const
{
    if (!m_alertError.IsEmpty())
        return L"품질 알림 갱신 실패" + CString(m_hasAlerts ? L" · 마지막 수신값" : L"") + L" · " + m_alertError;
    if (!m_active) return m_hasAlerts ? L"조회 중지 · 마지막 수신값" : L"품질 알림 미연결";
    if (!m_alertsFresh) return m_hasAlerts ? L"품질 알림 확인 중 · 마지막 수신값" : L"품질 알림 수신 대기";
    CString result;
    if (m_atLimit) return L"미확인 알림 100건 이상";
    result.Format(L"미확인 알림 %u건", UnreadCount());
    return result;
}

CString CQualityMonitor::SummaryStatusText() const
{
    if (!m_summaryError.IsEmpty())
        return L"품질 현황 갱신 실패" + CString(m_hasSummary ? L" · 마지막 수신값" : L"") + L" · " + m_summaryError;
    if (!m_active) return m_hasSummary ? L"조회 중지 · 마지막 수신값" : L"품질 현황 미연결";
    if (!m_summaryFresh) return m_hasSummary ? L"품질 현황 확인 중 · 마지막 수신값" : L"품질 현황 수신 대기";
    return L"품질 현황 수신";
}

const QualityNotice* CQualityMonitor::Find(const CString& id) const
{
    for (const auto& item : m_records) if (item.id == id) return &item;
    return nullptr;
}

bool CQualityMonitor::BeginAcknowledge(const CString& id)
{
    if (!m_active || !m_alertsFresh || !Find(id) || AckPending(id)) return false;
    auto& ack = m_ack[id]; ack.pending = true; ack.error.Empty(); return true;
}

void CQualityMonitor::CompleteAcknowledge(const CString& id, bool success, const CString& error)
{
    const auto found = m_ack.find(id);
    if (found == m_ack.end() || !found->second.pending) return;
    found->second.pending = false; found->second.error = success ? CString() : error;
    if (!success) return;
    // Called only after validated HTTP200/saved/ACKNOWLEDGED for this ID.
    m_records.erase(std::remove_if(m_records.begin(), m_records.end(), [&](const QualityNotice& item) {
        return item.id == id;
    }), m_records.end());
    m_pending.erase(std::remove_if(m_pending.begin(), m_pending.end(), [&](const QualityNotice& item) {
        return item.id == id;
    }), m_pending.end());
    if (m_atLimit) m_alertsFresh = false; // Truncated list needs a new OPEN query.
}

bool CQualityMonitor::AckPending(const CString& id) const
{
    const auto found = m_ack.find(id); return found != m_ack.end() && found->second.pending;
}

CString CQualityMonitor::AckError(const CString& id) const
{
    const auto found = m_ack.find(id); return found == m_ack.end() ? CString() : found->second.error;
}
