#pragma once
#include "../Models/QualityStatus.h"
#include <array>
#include <deque>
#include <map>

// UI-thread-owned snapshots. Alert creation, quality policy and acknowledgement
// persistence belong to the server; this class never issues machine commands.
class CQualityMonitor
{
public:
    CQualityMonitor();
    void ResetSource();
    void Begin(std::uint64_t generation);
    void Stop(std::uint64_t generation);
    bool ApplyAlerts(const QualityAlertList&, std::uint64_t generation,
        std::uint64_t sequence, ULONGLONG tick);
    bool ApplySummary(const QualitySummary&, std::uint64_t generation,
        std::uint64_t sequence, ULONGLONG tick);
    void FailAlerts(const CString& error, ULONGLONG tick);
    void FailSummary(const CString& error, ULONGLONG tick);
    bool TryPop(QualityNotice&);
    const std::array<QualityCard, 3>& Cards() const { return m_cards; }
    const std::deque<QualityNotice>& Records() const { return m_records; }
    unsigned UnreadCount() const { return static_cast<unsigned>(m_records.size()); }
    bool CountAtLimit() const { return m_atLimit; }
    bool AlertsFresh() const { return m_alertsFresh; }
    bool HasSummary() const { return m_hasSummary; }
    bool SummaryFresh() const { return m_summaryFresh; }
    CString StatusText() const;
    CString SummaryStatusText() const;
    bool BeginAcknowledge(const CString& id);
    void CompleteAcknowledge(const CString& id, bool success, const CString& error);
    bool AckPending(const CString& id) const;
    CString AckError(const CString& id) const;
    const QualityNotice* Find(const CString& id) const;

private:
    struct AckState { bool pending = false; CString error; };
    std::array<QualityCard, 3> m_cards;
    std::deque<QualityNotice> m_records, m_pending;
    std::map<CString, unsigned> m_seen;
    std::deque<CString> m_seenOrder;
    std::map<CString, AckState> m_ack;
    std::uint64_t m_generation = 0, m_alertSequence = 0, m_summarySequence = 0;
    ULONGLONG m_alertTick = 0, m_summaryTick = 0;
    bool m_active = false, m_hasAlerts = false, m_alertsFresh = false;
    bool m_hasSummary = false, m_summaryFresh = false, m_atLimit = false;
    CString m_alertError, m_summaryError;
};

