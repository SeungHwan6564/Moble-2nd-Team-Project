#include "pch.h"
#include "CCommandManager.h"
#include "../Models/ManualControlProtocol.h"
#include <cmath>

namespace
{
    bool IsStop(const CString& command)
    {
        return command == L"AUTO_STOP" || command == L"MAIN_STOP" || command == L"AUX_STOP";
    }
    bool IsServo(const CString& command)
    {
        return command == L"SERVO_DEFECT" || command == L"SERVO_HOLD"
            || command == L"SERVO_B" || command == L"SERVO_C" || command == L"SERVO_TEST";
    }
}

CCommandManager::CCommandManager(CDataManager& data,Clock clock) : m_data(data),m_clock(std::move(clock)) {}
bool CCommandManager::IsPending() const { return m_pending || m_operatorActive; }
const CommandResult& CCommandManager::Last() const { return m_last; }

bool CCommandManager::EnvironmentPending() const {return m_pending&&m_last.command.Left(8)==L"ENV_SET,";}
bool CCommandManager::CanApplyEnvironment() const {
    return !m_pending&&!m_operatorActive&&m_sender&&m_data.EnvironmentSettingsBlockedReason().IsEmpty();
}
bool CCommandManager::ApplyEnvironmentThresholds(double wt,double wh,double ct,double ch){
    if(!std::isfinite(wt)||!std::isfinite(wh)||!std::isfinite(ct)||!std::isfinite(ch)||
        wt<0||wt>=ct||ct>60||wh<0||wh>=ch||ch>100||!CanApplyEnvironment())return false;
    CString wire;wire.Format(L"ENV_SET,%.1f,%.1f,%.1f,%.1f",wt,wh,ct,ch);
    // Rounding must not turn a valid input pair into equal MCU thresholds.
    double roundedWt=0,roundedWh=0,roundedCt=0,roundedCh=0;
    if(swscanf_s(wire.GetString(),L"ENV_SET,%lf,%lf,%lf,%lf",&roundedWt,&roundedWh,&roundedCt,&roundedCh)!=4||
        roundedWt>=roundedCt||roundedWh>=roundedCh)return false;
    if(!SubmitReal(wire,L""))return false;
    m_data.environmentRequested[0]=roundedWt;m_data.environmentRequested[1]=roundedWh;
    m_data.environmentRequested[2]=roundedCt;m_data.environmentRequested[3]=roundedCh;
    m_data.environmentPreviewWarnTemp=roundedWt;m_data.environmentPreviewWarnHumidity=roundedWh;
    m_data.environmentPreviewCriticalTemp=roundedCt;m_data.environmentPreviewCriticalHumidity=roundedCh;
    m_data.environmentPendingCommand=wire;m_data.environmentAwaitingAck=false;m_data.environmentSentTick=0;
    m_environmentEpoch=m_data.m_connectionEpoch;m_environmentGeneration=m_data.machine.serialGeneration;
    m_data.environmentApplyNotice=L"MCU 환경 기준 송신 대기 · 적용 확인 전";
    m_data.AddEnvironmentAudit(L"MCU 설정 요청",wire);return true;
}
void CCommandManager::FinishEnvironment(const CString& notice,bool success,bool uncertain){
    if(m_cancelEnvironment)m_cancelEnvironment();
    m_data.environmentPendingCommand.Empty();m_data.environmentAwaitingAck=false;
    m_data.environmentApplyUncertain=uncertain;
    if(success){
        for(unsigned i=0;i<4;++i)m_data.environmentConfirmed[i]=m_data.environmentRequested[i];
        m_data.environmentThresholdsConfirmed=true;m_data.environmentConfirmedEpoch=m_environmentEpoch;
        m_data.environmentConfirmedGeneration=m_environmentGeneration;
    }else if(uncertain)m_data.InvalidateEnvironmentThresholds(notice);
    m_data.environmentApplyNotice=notice;m_data.AddEnvironmentAudit(success?L"MCU 설정 적용 성공":L"MCU 설정 미확인/거부",notice);
    m_pending=false;m_data.m_commandPending=false;m_last.phase=success?L"REPORT_RECEIVED":L"OUTCOME_UNKNOWN";
    m_last.reason=success?CString():notice;m_last.statusText=notice;
    m_last.ackText=success?L"일치하는 MCU ENV_ACK 확인 · 재부팅 시 기본값 복귀":L"MCU 환경 설정 완료 미확인 · 자동 재시도 없음";
}

bool CCommandManager::CheckRequest(const CString& command, const CString& argument, CString& reason) const
{
    const auto& machine = m_data.machine;
    auto deny = [&reason](const wchar_t* text) { reason = text; return false; };
    if (!m_data.simulation) {reason=RealBlockedReason(command,argument);return reason.IsEmpty();}
    if (!machine.connected || (!machine.fresh && !IsStop(command))) return deny(L"MCU 최신 상태 확인 불가");

    const bool known = command == L"AUTO_START" || command == L"SET_MODE"
        || command == L"MAIN_RUN" || command == L"AUX_FORWARD" || command == L"AUX_REVERSE"
        || IsStop(command) || IsServo(command);
    if (!known) return deny(L"지원하지 않는 명령 · 검사 결과 전달 규격은 미확정");
    if (command == L"SERVO_TEST" && argument != L"1" && argument != L"2"
        && argument != L"3")
        return deny(L"서보모터1·서보모터2·서보모터3만 시험할 수 있습니다.");

    // Demonstration policy: stop requests remain possible while FAULT is reported.
    // Sending/receiving a stop never clears that FAULT. Actual MCU policy is unconfirmed.
    if (IsStop(command))
    {
        if (command != L"AUTO_STOP" && machine.mode != L"MANUAL")
            return deny(L"개별 출력 정지는 MANUAL에서 요청 · 공통 운전 정지 사용 가능");
        return true;
    }
    if (machine.state == L"FAULT" || machine.faultCode != 0)
        return deny(L"설비 FAULT · 복구 절차와 인터록 확인 필요");
    if (command == L"AUTO_START")
    {
        if (machine.mode != L"AUTO") return deny(L"AUTO 모드 상태 보고 필요");
        if (machine.state != L"STOPPED" || machine.inspectionBusy)
            return deny(L"정지 상태와 검사 종료 확인 필요");
        if (machine.mainConveyor != L"STOP" || machine.subConveyor != L"STOP")
            return deny(L"두 컨베이어 정지 상태 확인 필요");
        if (!m_data.apiConnected || !m_data.job.active)
            return deny(L"가상 Flask 연결과 활성 작업 확인 필요");
        return true;
    }
    if (command == L"SET_MODE")
    {
        if (argument != L"AUTO" && argument != L"MANUAL") return deny(L"유효 모드는 AUTO / MANUAL");
        if (machine.state != L"STOPPED" || machine.inspectionBusy
            || machine.mainConveyor != L"STOP" || machine.subConveyor != L"STOP")
            return deny(L"모드 전환 전 운전 정지와 두 컨베이어 정지 보고 필요");
        return true;
    }
    if (machine.mode != L"MANUAL") return deny(L"개별 시험은 MANUAL 모드에서만 허용");
    if (machine.state != L"STOPPED" || machine.inspectionBusy)
        return deny(L"자동 공정 또는 검사 진행 중 · 수동 시험 제한");
    if (IsServo(command)
        && (machine.mainConveyor != L"STOP" || machine.subConveyor != L"STOP"))
        return deny(L"서보 시험 전 두 컨베이어 정지 보고 필요");
    if (command == L"AUX_FORWARD" && machine.subConveyor == L"REVERSE")
        return deny(L"역회전 → 정회전 전 보조 컨베이어 정지 확인 필요");
    if (command == L"AUX_REVERSE" && machine.subConveyor == L"FORWARD")
        return deny(L"정회전 → 역회전 전 보조 컨베이어 정지 확인 필요");
    return true;
}

bool CCommandManager::Submit(const CString& command, const CString& argument)
{
    if (!m_data.simulation)
    {
        return SubmitReal(command,argument);
    }
    if(m_pending && IsStop(command)) {
        m_data.Log(L"[시연] STOP 우선 접수 · 이전 명령 무효화");
        m_pending=false;m_data.m_commandPending=false;
    }
    if (m_pending)
    {
        m_data.Log(L"명령 요청 거부: 이전 명령의 ACK/후속 상태 대기 중");
        return false;
    }
    m_last = CommandResult{};
    m_last.id.Format(L"CMD-DEMO-%05u", ++m_sequence);
    m_last.command = command;
    m_last.argument = argument;
    m_acked = false;
    CString reason;
    if (!CheckRequest(command, argument, reason))
    {
        Reject(reason);
        return false;
    }
    m_submittedAt = GetTickCount64();
    m_connectionEpoch = m_data.m_connectionEpoch;
    m_pending = true;
    m_acked = false;
    m_data.m_commandPending = true;
    m_last.phase = L"SENT";
    m_last.ackText = L"가상 전송 · ACK 대기";
    m_last.statusText = L"후속 상태 미수신 · 출력 상태 변경 없음";
    m_data.Log(L"[가상 명령 요청] " + m_last.id + L" " + command
        + (argument.IsEmpty() ? L"" : L" " + argument));
    if (IsStop(command) && (m_data.machine.state == L"FAULT" || m_data.machine.faultCode != 0))
        m_data.Log(L"[시연 정책] FAULT 중 정지 요청 허용 · 실제 MCU 허용 규칙은 협의 필요");
    return true;
}

void CCommandManager::Reject(const CString& reason)
{
    m_pending = false;
    m_data.m_commandPending = false;
    m_last.phase = L"REJECTED";
    m_last.reason = reason;
    m_last.ackText = m_acked ? L"가상 ACK 수락 후 상태 적용 제한" : L"요청 거부 / 전송 전 또는 가상 MCU 거부";
    if(!m_data.simulation)m_last.ackText=L"MCU 오류/요청 제한 · 개별 명령 ID ACK 없음";
    m_last.statusText = L"새 상태 수신 없음";
    m_data.Log(L"[명령 거부] " + m_last.id + L" " + reason);
}

void CCommandManager::Unknown(const CString& reason)
{
    m_pending = false;
    m_data.m_commandPending = false;
    m_last.phase = L"OUTCOME_UNKNOWN";
    m_last.reason = reason;
    if (!m_acked) m_last.ackText = L"ACK 미확인";
    m_last.statusText = L"명령 결과 확인 불가 · 마지막 보고값 보존";
    m_data.Log(L"[명령 결과 미확인] " + m_last.id + L" " + reason);
}

void CCommandManager::Tick(ULONGLONG now)
{
    if (!m_data.simulation) {
        const bool guardedPending=m_pending&&(m_last.command==L"HOME1"||m_last.command==L"HOME2"||m_last.command==L"START"||m_last.command.Left(7)==L"MANUAL ");
        if(!m_data.machine.stopRequested&&!m_data.EstopBlockedReason().IsEmpty()&&
            (guardedPending||(m_operatorActive&&m_operatorAction==OperatorAction::Prepare))){
            m_data.Log(L"[ESTOP 입력 제한] 준비·동작 중단 · STOP 우선");Submit(L"AUTO_STOP");return;
        }
        if(EnvironmentPending()){
            if(!m_data.machine.connected||m_environmentEpoch!=m_data.m_connectionEpoch||m_environmentGeneration!=m_data.machine.serialGeneration||
                !m_data.EnvironmentSettingsBlockedReason().IsEmpty()){
                FinishEnvironment(L"통신/환경 수신 변경으로 환경 설정 취소 · 적용 여부 미확인",false,true);
            }else{
                const auto since=m_written?m_data.environmentSentTick:m_submittedAt;
                if(now>=since&&now-since>=4500)FinishEnvironment(m_written?
                    L"MCU ENV_ACK 4.5초 시간초과 · 적용 여부 미확인 · 자동 재시도 없음":
                    L"MCU 환경 설정 OS 송신 시간초과 · 자동 재시도 없음",false,m_written);
                // Environment ACK waiting must not pause LIVE PING or the manual watchdog.
            }
        }
        AdvanceOperatorAction(now);
        if(m_pending&&m_last.command==L"START"&&!m_data.WorkBlockedReason().IsEmpty()&&!m_data.machine.stopRequested){
            m_data.Log(L"[START 취소] 서버 작업 유효성 변경 · STOP 우선");Submit(L"AUTO_STOP");
        }
        if(m_pending && (!m_data.machine.connected || m_connectionEpoch!=m_data.m_connectionEpoch))
            Unknown(L"Serial 연결 세대 변경 · 자동 재전송 없음");
        if(m_pending&&!m_data.machine.fresh&&!m_realStop&&!EnvironmentPending()) {
            if(m_last.command==L"HOME1"||m_last.command==L"HOME2"||m_last.command==L"START"||m_last.command.Left(7)==L"MANUAL ")Submit(L"AUTO_STOP");
            else Unknown(L"최신 MCU 상태 소실 · 준비 요청 결과 확인 불가");
        }
        const bool home=m_last.command==L"HOME1"||m_last.command==L"HOME2";
        const bool manualPending=m_pending&&m_last.command.Left(7)==L"MANUAL ";
        if(m_pending && !EnvironmentPending() && now>=m_submittedAt && now-m_submittedAt>=(home?185000:manualPending?18000:3500)) {
            if(manualPending){Submit(L"AUTO_STOP");return;}else Unknown(L"Serial 송신/MCU 보고 기한 초과 · 물리 결과 미확인");
        }
        auto& s=m_data.machine;
        if((manualPending||s.manualActive)&&(!s.manualProtocol||!s.manualTick||now<s.manualTick||now-s.manualTick>3000)){
            m_data.Log(L"[수동 통신 제한] 수동 상태 보고 소실 · STOP 우선, 자동 재시도 없음");Submit(L"AUTO_STOP");return;
        }
        if(!s.connected||(s.mode!=L"LIVE"&&!manualPending&&!s.manualActive)||s.stopRequested){m_pingWaitingSince=0;return;}
        if(m_pingWaitingSince&&s.lastPongTick>=m_pingWaitingSince)m_pingWaitingSince=0;
        if(!s.fresh||!s.externalSessionConfirmed||(m_pingWaitingSince&&now>=m_pingWaitingSince&&now-m_pingWaitingSince>=2500)){
            m_data.Log(L"[LIVE 통신 제한] 상태/PONG 만료 · 우선 STOP 요청; 물리 정지 미확인");
            Submit(L"AUTO_STOP");return;
        }
        if(m_sender&&(!m_lastPingQueued||(now>=m_lastPingQueued&&now-m_lastPingQueued>=1000))){
            if(!m_sender(L"PING "+s.requestedSession)){Submit(L"AUTO_STOP");return;}
            m_lastPingQueued=now;if(!m_pingWaitingSince)m_pingWaitingSince=now;
        }
        return; // Never generate demo ACK/outputs on the real path.
    }
    if (m_data.simulation && m_data.machine.connected && m_data.machine.fresh
        && now >= m_lastHeartbeat && now - m_lastHeartbeat >= 1000)
    {
        m_data.machine.lastReceived = NowText();
        m_lastHeartbeat = now;
    }
    if (!m_pending) return;
    if (!m_data.machine.connected || !m_data.machine.fresh
        || m_connectionEpoch != m_data.m_connectionEpoch)
    {
        Unknown(L"MCU 연결 또는 상태 유효성 소실 · 재연결만으로 완료 판정하지 않음");
        return;
    }
    if (now < m_submittedAt) return;
    const ULONGLONG elapsed = now - m_submittedAt;
    if (!m_acked && elapsed >= 400)
    {
        CString reason;
        if (!CheckRequest(m_last.command, m_last.argument, reason))
        {
            Reject(reason);
            return;
        }
        m_acked = true;
        m_last.phase = L"ACK_ACCEPTED";
        m_last.ackText = L"가상 MCU ACK: 수락 (ACCEPTED)";
        m_last.statusText = L"후속 상태 보고 대기 · ACK만으로 출력 표시 변경 안 함";
        m_data.Log(L"[가상 ACK 수락] " + m_last.id + L" · 실제 상태 보고와 별개");
        // Return even when timer delivery is late, so ACK and STATUS remain
        // observable in distinct UI message-loop iterations.
        return;
    }
    if (m_acked && elapsed >= 900)
    {
        CString reason;
        if (!CheckRequest(m_last.command, m_last.argument, reason))
        {
            Unknown(L"ACK 이후 상태 적용 전 조건 변경: " + reason);
            return;
        }
        ApplySimulatedStatus();
        m_pending = false;
        m_data.m_commandPending = false;
        m_last.phase = L"STATUS_RECEIVED";
        m_last.statusText = L"가상 MCU 후속 상태 수신 · 물리 동작 완료의 증거 아님";
        m_data.Log(L"[가상 STATUS 수신] " + m_last.id + L" · 출력 보고값 갱신");
    }
}

void CCommandManager::ApplySimulatedStatus()
{
    auto& machine = m_data.machine;
    const auto& command = m_last.command;
    if (command == L"AUTO_START")
    {
        machine.state = L"RUNNING";
        machine.mainConveyor = L"RUN";
        machine.processStep = L"WAIT_TOP_IR";
        // No automatic synthetic sensor event or AI classification is invented.
    }
    else if (command == L"AUTO_STOP")
    {
        if (machine.state != L"FAULT" && machine.faultCode == 0) machine.state = L"STOPPED";
        machine.mainConveyor = L"STOP";
        machine.subConveyor = L"STOP";
        machine.processStep = L"STOPPED";
        machine.inspectionBusy = false;
    }
    else if (command == L"SET_MODE") machine.mode = m_last.argument;
    else if (command == L"MAIN_RUN") machine.mainConveyor = L"RUN";
    else if (command == L"MAIN_STOP") machine.mainConveyor = L"STOP";
    else if (command == L"AUX_FORWARD") machine.subConveyor = L"FORWARD";
    else if (command == L"AUX_REVERSE") machine.subConveyor = L"REVERSE";
    else if (command == L"AUX_STOP") machine.subConveyor = L"STOP";
    else if (IsServo(command))
    {
        // Local fixture slots do not infer hardware pins, angles or routes.
        if (command == L"SERVO_TEST")
            machine.servoState = L"서보모터" + m_last.argument + L" · 가상 출력 시험 보고";
        else // Retained only for compatibility with the earlier demonstration.
            machine.servoState = command.Mid(6) + L" · 가상 출력 시험 보고";
    }
    machine.lastReceived = NowText();
}

void CCommandManager::ObserveSerialEvent(const SerialEvent& event)
{
    if(!m_data.simulation)ObserveReal(event);
}

CString CCommandManager::RealBlockedReason(const CString& command,const CString& argument) const
{
    if(!m_sender||!m_data.machine.connected)return L"Serial 미연결";
    if(IsStop(command))return {};
    if(m_operatorActive&&!m_operatorIssuing)return L"준비·복구 절차 처리 중 · STOP은 우선 허용";
    if(m_pending)return L"이전 요청 보고 대기 중 · STOP은 우선 허용";
    if(command.Left(8)==L"ENV_SET,")return m_data.EnvironmentSettingsBlockedReason();
    if(command==L"STATUS"||command==L"LINK_STATUS"||command==L"HELP")return {};
    if(command==L"MANUAL"){
        manual_control::Request request;
        if(!manual_control::Payload(CStringA(argument).GetString(),request))return L"수동 PWM 1..192 / 시간1..5000ms / 서보1..3·각도0..180 필요";
        if(m_sequence==UINT32_MAX)return L"명령 순번 한계 · 새 PC 실행/세션 필요";
        return m_data.ManualBlockedReason();
    }
    if(command==L"AUTO_START"||command==L"START")return m_data.StartBlockedReason();
    if(command==L"SET_MODE") {
        if(argument==L"BENCH"&&m_data.machine.reportedMcuState!=L"IDLE")return m_data.MegaPreparationBlockedReason(L"BENCH");
        return m_data.MegaPreparationBlockedReason(L"MODE",argument);
    }
    return m_data.MegaPreparationBlockedReason(command,argument);
}
bool CCommandManager::CanSubmit(const CString& command,const CString& argument) const
{
    if(!m_data.simulation)return RealBlockedReason(command,argument).IsEmpty();
    CString reason;return !m_pending&&CheckRequest(command,argument,reason);
}
bool CCommandManager::SubmitReal(const CString& command,const CString& argument)
{
    const auto reason=RealBlockedReason(command,argument);
    if(!reason.IsEmpty()){m_data.Log(L"[요청 차단] "+reason);return false;}
    const bool stop=IsStop(command);
    if(stop){if(EnvironmentPending())FinishEnvironment(L"STOP 요청으로 환경 설정 취소 · 적용 여부 미확인",false,true);
        EndOperatorAction(L"STOP 요청으로 절차 중단 · 다음 명령 없음");m_pending=false;m_data.m_commandPending=false;m_data.MarkSerialStopRequested();}
    CString wire=stop?CString(L"!"):command;
    if(command==L"MANUAL"){
        m_manualToken=m_sequence+1;m_manualDoneEvidence=false;
        wire.Format(L"MANUAL %s %u %s",m_data.machine.requestedSession.GetString(),m_manualToken,argument.GetString());
        if(!m_sender(L"PING "+m_data.machine.requestedSession)){Unknown(L"수동 명령 전 PING 송신 실패");return false;}
        m_lastPingQueued=m_clock?m_clock():GetTickCount64();m_pingWaitingSince=m_lastPingQueued;
    }
    if(command==L"AUTO_START")wire=L"START";
    if(command==L"SESSION") {
        m_data.ExpectMegaSession(argument);wire+=L" "+argument;
    }
    if(command==L"SET_MODE")wire=argument==L"BENCH"&&m_data.machine.reportedMcuState!=L"IDLE"?
        CString(L"BENCH"):L"MODE "+argument;
    if(wire==L"BENCH")m_data.MarkSerialStopRequested();
    m_last={};m_last.id.Format(L"LOCAL-SERIAL-%05u",++m_sequence);
    m_last.command=wire;m_last.argument=argument;m_realStop=stop;m_written=m_acked=m_reportEvidence=false;m_writtenSequence=0;
    if(!stop&&wire!=L"STATUS"&&wire!=L"HELP"&&wire!=L"LINK_STATUS"&&wire.Left(8)!=L"ENV_SET,")m_data.machine.preparationComplete=false;
    if(!m_sender(wire)){Unknown(L"송신 대기열 등록 실패 · MCU 접수 미확인");return false;}
    m_connectionEpoch=m_data.m_connectionEpoch;m_submittedAt=m_clock?m_clock():GetTickCount64();
    m_pending=true;m_data.m_commandPending=true;m_last.phase=L"QUEUED";
    m_last.ackText=L"송신 대기 · MCU 명령 ID ACK 없음";
    m_last.statusText=L"실제 MCU 보고 대기 · 물리 완료 미확인";
    m_data.Log(L"[Serial 요청] "+m_last.id+L" "+wire);return true;
}
void CCommandManager::ObserveReal(const SerialEvent& event)
{
    auto& s=m_data.machine;
    if(event.generation!=s.serialGeneration)return;
    const auto incoming=event.kind==SerialEvent::Kind::Line?ParseMegaBenchLine(event.text):MegaMessage{};
    const bool guardedPending=m_pending&&(m_last.command==L"HOME1"||m_last.command==L"HOME2"||m_last.command==L"START"||m_last.command.Left(7)==L"MANUAL ");
    if(event.kind==SerialEvent::Kind::Line&&(event.text.rfind("ESTOP_PIN=",0)==0||incoming.fields.count("NC_OPEN")||incoming.fields.count("LATCH"))&&!s.stopRequested&&
        !m_data.EstopBlockedReason().IsEmpty()&&
        (guardedPending||(m_operatorActive&&m_operatorAction==OperatorAction::Prepare))){
        m_data.Log(L"[ESTOP 보고] 준비·동작 요청 취소 · STOP 우선, 자동 재개 없음");Submit(L"AUTO_STOP");return;
    }
    const bool envReply=event.kind==SerialEvent::Kind::Line&&
        (event.text.rfind("ENV_ACK,",0)==0||event.text.rfind("ENV_ERR,",0)==0||event.text.rfind("ENV_READY,",0)==0);
    if(EnvironmentPending()&&(event.kind==SerialEvent::Kind::Error||m_environmentEpoch!=m_data.m_connectionEpoch||
        m_environmentGeneration!=s.serialGeneration||event.text.rfind("ENV_READY,",0)==0||
        (event.kind==SerialEvent::Kind::Line&&(ParseMegaBenchLine(event.text).kind==MegaMessageKind::Boot||ParseMegaBenchLine(event.text).kind==MegaMessageKind::Halt)))){
        FinishEnvironment(L"통신 단절·MCU 재부팅·정지 보고로 환경 설정 취소 · 자동 재시도 없음",false,true);return;
    }
    if(envReply){
        if(!EnvironmentPending()||!m_written||event.sequence<=m_writtenSequence)return;
        if(event.text.rfind("ENV_ERR,",0)==0){FinishEnvironment(L"MCU 환경 설정 거부: "+CString(event.text.c_str()),false);return;}
        const auto now=m_clock?m_clock():GetTickCount64();
        if(now<m_data.environmentSentTick||now-m_data.environmentSentTick>=4500){FinishEnvironment(L"기한 이후 ENV_ACK · 적용 여부 미확인",false,true);return;}
        CString expected=L"ENV_ACK,SET,"+m_last.command.Mid(8);
        if(event.text!=CStringA(expected).GetString()){
            m_data.AddEnvironmentAudit(L"MCU ACK 미일치",L"요청한 환경 기준과 일치하지 않아 적용 성공으로 처리하지 않음");return;
        }
        if(!m_data.EnvironmentSettingsBlockedReason().IsEmpty()){
            FinishEnvironment(L"ENV_ACK 수신 시 MCU 상태 변경 · 설정 성공 판정 보류",false,true);return;
        }
        FinishEnvironment(L"MCU 환경 기준 적용 확인(일치 ACK) · 재부팅 시 기본값 복귀",true);return;
    }
    if(EnvironmentPending()&&event.kind==SerialEvent::Kind::Line&&ParseMegaBenchLine(event.text).kind==MegaMessageKind::Error){
        FinishEnvironment(L"환경 설정 대기 중 MCU 오류 보고 · 적용 여부 미확인: "+CString(event.text.c_str()),false,true);return;
    }
    if(event.kind==SerialEvent::Kind::Error){if(m_pending)Unknown(L"Serial I/O 오류 · 자동 재전송 없음");return;}
    if(m_pending&&m_connectionEpoch!=m_data.m_connectionEpoch){Unknown(L"MCU 재부팅/연결 세대 변경 · 준비 무효");return;}
    if(!m_pending)return;
    const CString text(CStringA(event.text.c_str()));
    if(event.kind==SerialEvent::Kind::Written&&text==m_last.command) {
        m_written=true;m_writtenSequence=event.sequence;m_last.phase=L"WRITTEN";
        m_last.ackText=L"OS 송신 완료 · MCU 접수와 별개";
        if(m_realStop)m_data.MarkSerialStopWritten();
        if(EnvironmentPending()){
            m_data.environmentPendingCommand.Empty();m_data.environmentAwaitingAck=true;
            m_data.environmentSentTick=m_clock?m_clock():GetTickCount64();
            m_data.environmentApplyNotice=L"환경 기준 OS 송신 완료 · MCU 일치 ACK 대기 · 아직 적용 확인 전";return;
        }
        if(m_last.command.Left(8)==L"SESSION ")s.sessionWritten=true;
        if(!m_realStop&&m_last.command!=L"STATUS"&&m_last.command!=L"HELP"&&m_last.command!=L"LINK_STATUS")m_sender(L"STATUS");
    }
    if(event.kind!=SerialEvent::Kind::Line||!m_written||event.sequence<=m_writtenSequence)return;
    const auto message=ParseMegaBenchLine(event.text);if(!message.valid)return;
    if(message.kind==MegaMessageKind::Error) {
        if(m_last.command.Left(8)==L"SESSION ")s.sessionWritten=s.sessionEcho=s.externalSessionConfirmed=false;
        if(m_last.command.Left(7)==L"MANUAL "){
            m_data.Log(L"[수동 명령 거부/오류] "+text+L" · STOP 요청, 자동 재시도 없음");Submit(L"AUTO_STOP");return;
        }
        Reject(L"MCU 보고: "+text+L" · 명령 ID가 없어 보수적으로 요청 실패 처리");return;
    }
    const auto cmd=m_last.command;
    bool complete=false;
    if(m_realStop)complete=message.kind==MegaMessageKind::Halt&&s.stopWritten&&
        (message.Get("REASON")=="USER_STOP"||message.Get("REASON")=="USER_BANG");
    else if(cmd==L"STATUS")complete=m_operatorActive?
        (message.raw.rfind("CLEAR_MS=",0)==0&&s.preparationComplete&&s.preparationTick>=m_submittedAt):message.kind==MegaMessageKind::Status;
    else if(cmd==L"LINK_STATUS")complete=message.raw.rfind("LINK_STATUS ",0)==0;
    else if(cmd.Left(8)==L"SESSION ")complete=s.externalSessionConfirmed&&s.preparationComplete;
    else if(cmd.Left(7)==L"MANUAL "){
        manual_control::Request requested;manual_control::Payload(CStringA(m_last.argument).GetString(),requested);
        std::uint32_t token=0;
        const bool match=message.Get("SESSION")==CStringA(s.requestedSession).GetString()&&
            message.UInt("TOKEN",token)&&token==m_manualToken&&message.Get("KIND")==requested.kind;
        if(match&&message.raw.rfind("MANUAL_ACK ",0)==0)m_reportEvidence=true;
        if(match&&message.raw.rfind("MANUAL_DONE ",0)==0)m_manualDoneEvidence=true;
        complete=m_reportEvidence&&m_manualDoneEvidence&&s.manualProtocol&&s.manualToken==m_manualToken&&
            s.manualResult==L"DONE"&&!s.manualActive&&s.preparationComplete&&s.reportedMcuState==L"IDLE"&&
            m_data.MegaOutputsOff()&&s.auxReady&&s.manualKind==CString(CStringA(requested.kind.c_str()))&&
            (requested.kind!="SERVO"||s.manualTarget[requested.value-1]==static_cast<int>(requested.amount));
    }
    else if(cmd.Left(5)==L"MODE "){
        if(message.raw==CStringA(cmd).GetString() || (message.raw.rfind("MODE=",0)==0&&CString(CStringA(message.Get("MODE").c_str()))==m_last.argument))m_reportEvidence=true;
        complete=m_reportEvidence&&s.preparationComplete&&s.mode==m_last.argument;
    }else if(cmd==L"HOME1"||cmd==L"HOME2"){
        const unsigned i=cmd==L"HOME1"?0:1;std::uint32_t target=0;
        if(message.raw.rfind(i?"S2 TARGET_CMD=":"S1 TARGET_CMD=",0)==0&&message.UInt("TARGET_CMD",target)&&static_cast<int>(target)==s.homeAngle[i])m_reportEvidence=true;
        complete=m_reportEvidence&&s.preparationComplete&&s.homeReady[i];
    }else if(cmd==L"START"){
        if(message.kind==MegaMessageKind::State&&CString(CStringA(message.Get("SESSION").c_str()))==s.requestedSession&&
            (message.Get("STATE")=="RESTART_WAIT"||message.Get("STATE")=="WAIT_PRODUCT"))m_reportEvidence=true;
        complete=m_reportEvidence&&(!s.continuousSupported||
            (m_data.ContinuousRunFresh(m_clock?m_clock():GetTickCount64())&&s.continuousEnabled));
    }
    else if(cmd==L"BENCH"){
        if(message.kind==MegaMessageKind::Halt&&message.Get("REASON")=="BENCH_MANUAL_TAKEOVER")m_reportEvidence=true;
        complete=m_reportEvidence&&s.preparationComplete&&s.mode==L"BENCH"&&m_data.MegaOutputsOff();
    }else if(cmd==L"VERIFYEMPTY"){
        if(message.raw.rfind("OPERATOR_AUX_EMPTY_ACK ",0)==0)s.operatorEmptyConfirmed=m_reportEvidence=true;
        complete=m_reportEvidence&&s.preparationComplete&&s.auxPhase==0&&m_data.MegaOutputsOff();
    }else if(cmd==L"RESUME"){
        if(message.raw.rfind("BENCH_RETRY_READY:",0)==0)s.resumeConfirmed=m_reportEvidence=true;
        complete=m_reportEvidence&&s.preparationComplete&&!s.auxStopLatch&&s.auxReady;
    }else if(cmd==L"CLEAR"){
        if(message.raw.rfind("OPERATOR_EMPTY_ACK ",0)==0)s.clearEcho=m_reportEvidence=true;
        complete=m_reportEvidence&&s.preparationComplete&&s.reportedMcuState==L"IDLE"&&s.auxReady&&m_data.MegaOutputsOff();
        if(complete){
            if(!m_recovery||!m_recovery(s.serialGeneration)){Unknown(L"CLEAR 응답/전송 세대 증거 불충분 · 정지 잠금 유지");return;}
            m_data.ReleaseAfterMegaClear();
        }
    }
    if(complete){
        m_pending=false;m_data.m_commandPending=false;m_last.phase=m_realStop?L"HALT_REPORTED":L"REPORT_RECEIVED";
        m_last.statusText=L"송신 후 MCU 보고 관측 · 물리 위치/정지/배출 완료 미확인";
        m_data.Log(L"[MCU 보고] "+cmd+L" · "+m_last.statusText);
    }
}
