#include "pch.h"
#include "CCommandManager.h"

bool CCommandManager::CanBeginOperatorAction(OperatorAction action) const
{
    const auto& s=m_data.machine;
    if(m_data.simulation||m_pending||m_operatorActive||!m_sender||!s.connected||!s.fresh||
        !s.preparationComplete||!m_data.MegaOutputsOff())return false;
    if(s.continuousEnabled)return false;
    if(action==OperatorAction::Prepare){
        const bool recovery=s.reportedMcuState==L"STOPPED"||s.reportedMcuState==L"FAULT"||
            (s.reportedMcuState==L"IDLE"&&(s.stopRequested||s.auxStopLatch||s.estopLatched));
        return recovery?m_data.EstopBlockedReason(true).IsEmpty():
            s.reportedMcuState==L"IDLE"&&!s.stopRequested&&s.auxReady&&m_data.EstopBlockedReason().IsEmpty();
    }
    if(action==OperatorAction::NextInspection)return s.reportedMcuState==L"WAIT_CLEAR"&&!s.stopRequested;
    return s.reportedMcuState==L"STOPPED"||s.reportedMcuState==L"FAULT";
}
bool CCommandManager::BeginOperatorAction(OperatorAction action,bool confirmed,const CString& session)
{
    if(!confirmed||!CanBeginOperatorAction(action))return false;
    if(action==OperatorAction::Prepare&&!m_data.machine.externalSessionConfirmed&&
        !ValidMegaSession(CStringA(session).GetString()))return false;
    m_data.m_operatorSequencePending=true;
    m_operatorActive=true;m_operatorAwaiting=false;m_operatorStep=0;
    m_operatorPrepareAfterRecovery=action==OperatorAction::Prepare&&
        (m_data.machine.reportedMcuState==L"STOPPED"||m_data.machine.reportedMcuState==L"FAULT"||
         m_data.machine.stopRequested||m_data.machine.auxStopLatch||m_data.machine.estopLatched);
    m_operatorAction=m_operatorPrepareAfterRecovery?OperatorAction::Recover:action;m_operatorEpoch=m_data.m_connectionEpoch;
    m_operatorSession=session;m_operatorSince=m_clock?m_clock():GetTickCount64();
    m_operatorNotice=L"MCU 상태 재조회 · 준비 완료와 START는 별도";
    AdvanceOperatorAction(m_operatorSince);return m_operatorActive;
}
void CCommandManager::EndOperatorAction(const CString& notice)
{
    if(m_operatorActive)m_data.Log(L"[운전자 절차] "+notice);
    m_data.m_operatorSequencePending=false;
    m_operatorActive=false;m_operatorAwaiting=false;m_operatorPrepareAfterRecovery=false;m_operatorNotice=notice;
}
void CCommandManager::AdvanceOperatorAction(ULONGLONG now)
{
    if(!m_operatorActive)return;
    auto& s=m_data.machine;
    if(!s.connected||!s.fresh||m_operatorEpoch!=m_data.m_connectionEpoch){
        EndOperatorAction(L"통신·상태 신뢰 소실 · 절차 중단, 재연결 후 자동 실행 없음");return;
    }
    if(m_operatorAction!=OperatorAction::Recover&&(s.stopRequested||s.reportedMcuState==L"FAULT"||s.reportedMcuState==L"STOPPED")){
        EndOperatorAction(L"STOP/FAULT 보고 · 준비 절차 중단");return;
    }
    if(m_pending)return;
    if(m_operatorAwaiting){
        if(m_last.phase!=L"REPORT_RECEIVED"){
            EndOperatorAction(L"명령 실패·결과 미확인 · 후속 명령 중단: "+m_last.reason);return;
        }
        m_operatorAwaiting=false;++m_operatorStep;
    }
    // A partial STATUS or OS write is never enough to advance the sequence.
    if(m_operatorStep==1&&(!s.preparationComplete||s.preparationTick<m_operatorSince)){
        if(now>=m_operatorSince&&now-m_operatorSince>=3500)EndOperatorAction(L"전체 STATUS 수신 시간초과 · 후속 명령 없음");
        return;
    }
    auto issue=[&](const CString& cmd,const CString& arg=L""){
        m_operatorIssuing=true;const bool accepted=SubmitReal(cmd,arg);m_operatorIssuing=false;
        if(!accepted){EndOperatorAction(L"MCU 허용 조건 불충족 · 후속 명령 중단: "+m_data.MegaPreparationBlockedReason(cmd,arg));return;}
        m_operatorAwaiting=true;m_operatorNotice=L"처리 중: "+cmd+(arg.IsEmpty()?CString():L" "+arg)+L" · 실제 MCU 응답 대기";
    };
    if(m_operatorStep==0){issue(L"STATUS");return;}
    if(!s.preparationComplete||!m_data.MegaOutputsOff()){
        EndOperatorAction(L"출력 정지·준비 정보 변경 · 후속 명령 중단");return;
    }
    if(m_operatorAction==OperatorAction::Prepare){
        if(s.reportedMcuState!=L"IDLE"){EndOperatorAction(L"IDLE 이외 상태 · 운전 준비 중단");return;}
        // Each branch runs at most once; existing reported preparation is reused.
        if(m_operatorStep<=1){
            if(s.mode!=L"BENCH"&&(!s.externalSessionConfirmed||!s.homeReady[0]||!s.homeReady[1])){issue(L"SET_MODE",L"BENCH");return;}
            m_operatorStep=2;
        }
        if(m_operatorStep<=2){if(!s.externalSessionConfirmed){issue(L"SESSION",m_operatorSession);return;}m_operatorStep=3;}
        if(!s.externalSessionConfirmed||s.requestedSession!=s.mcuSession){EndOperatorAction(L"외부 SESSION 확인 실패");return;}
        if(m_operatorStep<=3){if(!s.homeReady[0]){issue(L"HOME1");return;}m_operatorStep=4;}
        if(m_operatorStep<=4){if(!s.homeReady[1]){issue(L"HOME2");return;}m_operatorStep=5;}
        if(!s.homeReady[0]||!s.homeReady[1]){EndOperatorAction(L"HOME_READY 미확인 · LIVE 전환 안 함");return;}
        if(m_operatorStep<=5){if(s.mode!=L"LIVE"){issue(L"SET_MODE",L"LIVE");return;}m_operatorStep=6;}
        if(s.mode!=L"LIVE"){EndOperatorAction(L"LIVE 응답 불일치");return;}
        if(!s.lastPongTick||now<s.lastPongTick||now-s.lastPongTick>=2500){
            m_operatorNotice=L"LIVE PONG 확인 대기 · 운전 시작 안 함";return;
        }
        EndOperatorAction(L"운전 준비 완료(MCU 명령 보고) · 물리 위치 미계측 · START는 별도 요청");return;
    }
    if(m_operatorAction==OperatorAction::NextInspection){
        if(m_operatorStep<=1){
            if(s.reportedMcuState!=L"WAIT_CLEAR"){EndOperatorAction(L"회차 완료 상태가 아님");return;}
            if(s.auxPhase==6){issue(L"VERIFYEMPTY");return;}
            if(s.auxPhase!=0||!s.auxReady){EndOperatorAction(L"보조 출력·완료/비움 상태 확인 필요");return;}
            m_operatorStep=2;
        }
        if(m_operatorStep==2){issue(L"CLEAR");return;}
    }else{
        if(m_operatorStep<=1){
            // A reboot can report IDLE while the PC correctly retains its STOP
            // latch. Re-establish MCU cancellation before explicit empty recovery.
            if(m_operatorPrepareAfterRecovery&&s.reportedMcuState==L"IDLE"){
                issue(L"BENCH");return;
            }
            if(s.reportedMcuState!=L"STOPPED"&&s.reportedMcuState!=L"FAULT"){EndOperatorAction(L"오류 복구 대상 상태 변경");return;}
            // A reconnect may lose the earlier VERIFYEMPTY ACK while the MCU
            // is already AUX_IDLE. v0.3 cannot VERIFYEMPTY again in AUX_IDLE.
            // Explicit recovery re-enters cancellation through its existing
            // BENCH command, then requires a fresh empty ACK; never infer it.
            if(s.mode!=L"BENCH"||(s.auxPhase==0&&!s.operatorEmptyConfirmed)){issue(L"BENCH");return;}m_operatorStep=2;
        }
        if(m_operatorStep<=2){
            if(!s.operatorEmptyConfirmed||s.auxPhase!=0){issue(L"VERIFYEMPTY");return;}m_operatorStep=3;
        }
        if(m_operatorStep==3){issue(L"RESUME");return;}
        if(m_operatorStep==4){issue(L"CLEAR");return;}
    }
    if(s.reportedMcuState==L"IDLE"&&s.auxReady&&m_data.MegaOutputsOff()){
        if(m_operatorPrepareAfterRecovery){
            // The explicit Prepare confirmation includes empty-path recovery
            // and any required HOME movement. START still needs its own click.
            m_operatorPrepareAfterRecovery=false;m_operatorAction=OperatorAction::Prepare;m_operatorStep=1;
            m_operatorNotice=L"오류 복구·IDLE 확인 · 필요한 SESSION/HOME/LIVE 운전 준비 계속 · START 없음";
            return;
        }
        EndOperatorAction(m_operatorAction==OperatorAction::Recover?
            L"오류 복구·IDLE 확인 · 자동 HOME/LIVE/START 없음":L"다음 검사 준비·IDLE 확인 · 새 START는 별도 요청");
    }
    else EndOperatorAction(L"CLEAR 후 IDLE 미확인 · 후속 명령 없음");
}
