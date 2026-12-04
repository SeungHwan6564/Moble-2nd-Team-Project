#pragma once
#include "CDataManager.h"
#include "../Communication/CSerialManager.h"
#include <functional>

// Existing demo lifecycle plus v0.3 command request/report tracking.
// The MCU remains responsible for authoritative sequencing and interlocks.
class CCommandManager
{
public:
    using Clock=std::function<ULONGLONG()>;
    explicit CCommandManager(CDataManager& data, Clock clock = {});
    void SetSerialSender(std::function<bool(const CString&)> sender) { m_sender=std::move(sender); }
    void SetRecoveryHandler(std::function<bool(std::uint64_t)> handler) {m_recovery=std::move(handler);}
    void SetEnvironmentCancelHandler(std::function<void()> handler) {m_cancelEnvironment=std::move(handler);}
    bool CanApplyEnvironment() const;
    bool ApplyEnvironmentThresholds(double warnTemp,double warnHumidity,double criticalTemp,double criticalHumidity);
    bool CanSubmit(const CString&, const CString& argument = L"") const;
    void ObserveSerialEvent(const SerialEvent&);
    bool Submit(const CString& command, const CString& argument = L"");
    void Tick(ULONGLONG now);
    bool IsPending() const;
    // UI request orchestration only; the Mega remains the sole process FSM.
    enum class OperatorAction { Prepare, NextInspection, Recover };
    bool CanBeginOperatorAction(OperatorAction action) const;
    bool BeginOperatorAction(OperatorAction action, bool operatorConfirmed,
        const CString& freshSession=L"");
    bool OperatorActionActive() const { return m_operatorActive; }
    const CString& OperatorNotice() const { return m_operatorNotice; }
    const CommandResult& Last() const;

private:
    bool m_operatorActive=false, m_operatorIssuing=false, m_operatorAwaiting=false;
    bool m_operatorPrepareAfterRecovery=false;
    OperatorAction m_operatorAction=OperatorAction::Prepare;
    unsigned m_operatorEpoch=0, m_operatorStep=0;
    ULONGLONG m_operatorSince=0;
    CString m_operatorNotice, m_operatorSession;
    void AdvanceOperatorAction(ULONGLONG now);
    void EndOperatorAction(const CString& notice);
    std::function<bool(const CString&)> m_sender;
    std::function<bool(std::uint64_t)> m_recovery;
    std::function<void()> m_cancelEnvironment;
    unsigned m_environmentEpoch=0;
    std::uint64_t m_environmentGeneration=0;
    bool EnvironmentPending() const;
    void FinishEnvironment(const CString& notice,bool success,bool uncertain=false);
    Clock m_clock;
    std::uint64_t m_writtenSequence=0;
    bool m_reportEvidence=false;
    bool m_manualDoneEvidence=false;
    std::uint32_t m_manualToken=0;
    ULONGLONG m_lastPingQueued=0,m_pingWaitingSince=0;
    bool m_realStop=false, m_written=false;
    CDataManager& m_data;
    CommandResult m_last;
    unsigned m_sequence = 0;
    unsigned m_connectionEpoch = 0;
    ULONGLONG m_submittedAt = 0;
    ULONGLONG m_lastHeartbeat = 0;
    bool m_pending = false;
    bool m_acked = false;

    bool CheckRequest(const CString&, const CString&, CString& reason) const;
    void ApplySimulatedStatus();
    void Reject(const CString& reason);
    void Unknown(const CString& reason);
    bool SubmitReal(const CString&,const CString&);
    void ObserveReal(const SerialEvent&);
    CString RealBlockedReason(const CString&,const CString&) const;
};
