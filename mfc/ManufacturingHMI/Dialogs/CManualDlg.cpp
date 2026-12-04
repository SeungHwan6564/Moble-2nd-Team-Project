#include "pch.h"
#include "../resource.h"
#include "CManualDlg.h"
#include "../Core/CDataManager.h"
#include "../Core/CCommandManager.h"
#include "../Models/ManualControlProtocol.h"

namespace
{
CString CommandLabel(const CommandResult& command)
{
    if (command.command == L"SET_MODE")
        return command.argument == L"MANUAL" ? L"MANUAL 전환" : L"LIVE 복귀";
    if (command.command == L"MAIN_RUN") return L"메인 정방향 운전";
    if (command.command == L"MAIN_STOP") return L"메인 정지";
    if (command.command == L"AUX_FORWARD") return L"보조 정회전";
    if (command.command == L"AUX_REVERSE") return L"보조 역회전";
    if (command.command == L"AUX_STOP") return L"보조 정지";
    if (command.command == L"SERVO_TEST")
    {
        if (command.argument == L"1") return L"서보모터1 시험";
        if (command.argument == L"2") return L"서보모터2 시험";
        if (command.argument == L"3") return L"서보모터3 시험";
        return L"서보 시험";
    }
    if (command.command == L"AUTO_START") return L"자동 시작";
    if (command.command == L"AUTO_STOP" || command.command == L"!") return L"운전 정지";
    return command.command;
}

CString PhaseLabel(const CString& phase)
{
    if (phase == L"QUEUED") return L"요청 접수 · 송신 대기";
    if (phase == L"WRITTEN") return L"OS 송신 완료 · 보고 대기";
    if (phase == L"REPORT_RECEIVED") return L"MCU 보고 수신";
    if (phase == L"HALT_REPORTED") return L"HALT 보고 수신";
    if (phase == L"SENT") return L"요청 전송";
    if (phase == L"ACK_ACCEPTED") return L"ACK 수락 · 상태 보고 대기";
    if (phase == L"STATUS_RECEIVED") return L"상태 보고 수신";
    if (phase == L"REJECTED") return L"요청 거부";
    if (phase == L"OUTCOME_UNKNOWN") return L"결과 확인 불가";
    return L"대기";
}
}

BEGIN_MESSAGE_MAP(CManualDlg, CHmiPage)
    ON_CONTROL_RANGE(BN_CLICKED, IdRequestManual, 2191, &CManualDlg::OnManualAction)
END_MESSAGE_MAP()

CManualDlg::CManualDlg(CDataManager& data, CCommandManager& commands, CWnd* parent)
    : CHmiPage(IDD_MANUAL_DLG, data, commands, parent)
{
}

void CManualDlg::Build()
{
    if(m_compact){BuildCompact();return;}
    Panel({0, 0, 398, 348}, L"운전 모드", L"");
    Text(IdMode, L"모드 확인 불가", {20, 52, 378, 76}, 10, Hmi::Red, true);
    Button(IdRequestManual, L"BENCH 점검", {20, 88, 160, 122}, Hmi::Tone::Blue);
    Button(IdRequestAuto, L"LIVE 복귀", {172, 88, 290, 122});
    Text(IdModeHint, L"수동 제어 차단 · 최신 상태 확인 필요", {20, 138, 378, 182}, 9, Hmi::Red, true);
    Text(IdPhase, L"요청 없음", {20, 198, 378, 238}, 9, Hmi::Ink);
    Text(IdAck, L"ACK: 대기", {20, 248, 378, 272}, 9, Hmi::Muted);
    Text(IdReportedStatus, L"상태 보고: 대기", {20, 280, 378, 304}, 9, Hmi::Muted);
    Text(IdReason, L"", {20, 314, 378, 340}, 9, Hmi::Red);

    Panel({410, 0, 808, 348}, L"메인 컨베이어", L"단방향");
    Text(IdMainState, L"상태 확인 불가", {430, 52, 788, 76}, 10, Hmi::Red, true);
    Button(IdMainRun, L"정방향 운전", {430, 88, 560, 122}, Hmi::Tone::Blue);
    Button(IdMainStop, L"정지", {572, 88, 700, 122}, Hmi::Tone::Red);
    Text(0,L"PWM",{430,138,486,160},9,Hmi::Muted);Edit(MainPwm,{488,132,564,168},false,true).SetWindowText(L"128");
    Text(0,L"ms",{582,138,620,160},9,Hmi::Muted);Edit(MainMs,{626,132,760,168},false,true).SetWindowText(L"300");
    Text(0, L"1..192 PWM / 1..5000ms · 자동 이송시간 유지", {430, 176, 788, 210}, 9, Hmi::Muted);
    Text(IdNotice, L"미연결 상태에서는 장비 시험을 실행할 수 없습니다.",
        {430, 222, 788, 286}, 9, Hmi::Muted);

    Panel({820, 0, 1218, 348}, L"보조 컨베이어", L"양방향");
    Text(IdAuxState, L"상태 확인 불가", {840, 52, 1198, 76}, 10, Hmi::Red, true);
    Button(IdAuxForward, L"정회전", {840, 88, 944, 122}, Hmi::Tone::Blue);
    Button(IdAuxReverse, L"역회전", {956, 88, 1060, 122}, Hmi::Tone::Blue);
    Button(IdAuxStop, L"정지", {1072, 88, 1198, 122}, Hmi::Tone::Red);
    Text(0,L"PWM",{840,138,896,160},9,Hmi::Muted);Edit(AuxPwm,{898,132,974,168},false,true).SetWindowText(L"128");
    Text(0,L"ms",{992,138,1030,160},9,Hmi::Muted);Edit(AuxMs,{1036,132,1170,168},false,true).SetWindowText(L"300");
    Text(0, L"정지 후 방향 변경 · 기존 출력 OFF 간격 유지",
        {840, 176, 1198, 210}, 9, Hmi::Muted);
    Text(0, L"AUTO 운전 또는 검사 중에는 점검 출력을 차단합니다.",
        {840, 222, 1198, 266}, 9, Hmi::Muted);

    Panel({1230, 0, 1660, 348}, L"서보모터 3개", L"MCU 장치 대응 확인 필요");
    Text(IdServoState, L"서보 출력 보고: 상태 확인 불가", {1250, 52, 1640, 76}, 9, Hmi::Red, true);
    for(unsigned i=0;i<3;++i){const int y=88+46*i;CString label;label.Format(L"서보 %u",i+1);
        Button(IdServo1+i,label,{1250,y,1340,y+34});
        Edit(Angle1+i,{1345,y,1405,y+34},false,true).SetWindowText(i==0?L"180":i==1?L"0":L"5");
        const wchar_t* labels[]={L"-5",L"+5",L"-1",L"+1"};
        for(unsigned j=0;j<4;++j)Button(StepFirst+i*4+j,labels[j],{1410+int(j)*58,y,1464+int(j)*58,y+34});
    }
    Text(0, L"메인·보조 컨베이어가 모두 정지한 뒤 시험합니다.",
        {1250, 222, 1640, 266}, 9, Hmi::Muted);
    Text(0, L"각도는 명령 목표(-1 미확인). 실제 축 위치는 미계측입니다.",
        {1250, 290, 1640, 332}, 9, Hmi::Muted);
}
void CManualDlg::Refresh()
{
    if(m_compact){RefreshCompact();return;}
    for(UINT id:{IdRequestManual,IdRequestAuto}){
        auto* button=static_cast<CHmiButton*>(Control(id));
        const auto& report=m_data.machine;
        const bool selected=report.connected&&report.fresh&&
            (id==IdRequestManual?(report.mode==L"BENCH"||report.mode==L"MANUAL"):(report.mode==L"LIVE"||report.mode==L"AUTO"));
        button->retainSelectionWhenDisabled=true;
        if(button->selected!=selected){button->selected=selected;button->Invalidate(FALSE);}
    }
    if(!m_data.simulation){
        const auto& s=m_data.machine;
        if(m_manualGeneration!=s.serialGeneration||!s.connected||!s.fresh||s.stopRequested||s.reportedMcuState==L"FAULT"){
            m_manualConfirmed=false;m_manualGeneration=s.serialGeneration;
        }
        const auto blocked=m_data.ManualBlockedReason();
        const bool available=blocked.IsEmpty()&&!m_commands.IsPending()&&m_manualConfirmed;
        SetText(IdMode,s.fresh?s.mode:CString(L"모드 확인 불가"));
        SetText(IdModeHint,!blocked.IsEmpty()?blocked:!m_manualConfirmed?CString(L"점검 모드 진입을 눌러 실제 수동 조작 확인"):L"실제 수동 점검 · 자동 설정은 변경하지 않음");
        Control(IdRequestManual)->SetWindowText(L"BENCH 점검");Control(IdRequestAuto)->SetWindowText(L"LIVE 복귀");
        Enable(IdRequestManual,m_commands.CanSubmit(L"SET_MODE",L"BENCH"));
        Enable(IdRequestAuto,m_commands.CanSubmit(L"SET_MODE",L"LIVE"));
        Control(IdMainRun)->SetWindowText(L"짧게 이동");
        Control(IdMainStop)->SetWindowText(L"전체 정지");Control(IdAuxStop)->SetWindowText(L"전체 정지");
        const UINT inputs[]={IdMainRun,IdAuxForward,IdAuxReverse,IdServo1,IdServo2,IdServo3,MainPwm,MainMs,AuxPwm,AuxMs,Angle1,Angle2,Angle3};
        for(UINT id:inputs)Enable(id,available);
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<4;++j)Enable(StepFirst+i*4+j,available&&s.manualTarget[i]>=0);
        Enable(IdMainStop,m_commands.CanSubmit(L"AUTO_STOP"));Enable(IdAuxStop,m_commands.CanSubmit(L"AUTO_STOP"));
        CString main,aux,servo;
        if(s.fresh&&s.mainPwmKnown)main.Format(L"MCU 출력 PWM %u",s.mainPwm);else main=L"메인 출력 확인 불가";
        if(s.fresh&&s.auxKnown)aux.Format(L"보조 PWM %d / 예약 %d",s.auxPwm,s.auxPending);else aux=L"보조 출력 확인 불가";
        servo.Format(L"명령 목표 S1=%d / S2=%d / S3=%d",s.manualTarget[0],s.manualTarget[1],s.manualTarget[2]);
        SetText(IdMainState,main);SetText(IdAuxState,aux);SetText(IdServoState,servo);
        const auto& last=m_commands.Last();
        SetText(IdPhase,last.id.IsEmpty()?CString(L"요청 없음"):last.command+L" · "+PhaseLabel(last.phase));
        SetText(IdAck,last.ackText);SetText(IdReportedStatus,L"현재 MCU 보고: "+s.reportedMcuState);
        SetText(IdReason,last.reason);SetText(IdNotice,L"시간은 실제 PWM 출력부터 계산. 종료/STOP 후 자동 재출발 없음. 정지는 전체 출력에 적용.");
        return;
    }
    const auto& machine = m_data.machine;
    const bool known = machine.connected && machine.fresh;
    const bool noFault = known && machine.faultCode == 0 && machine.state != L"FAULT";
    const bool stopped = known && machine.state == L"STOPPED" && !machine.inspectionBusy;
    const bool beltsStopped = known && machine.mainConveyor == L"STOP" && machine.subConveyor == L"STOP";
    const bool manual = known && machine.mode == L"MANUAL";
    const bool pending = m_commands.IsPending();
    const bool available = m_data.simulation && noFault && stopped && manual && !pending;
    const bool modeChange = m_data.simulation && noFault && stopped && beltsStopped && !pending;

    CString mode = L"모드 확인 불가";
    if (known && (machine.mode == L"AUTO" || machine.mode == L"MANUAL")) mode = machine.mode;
    else if (known && machine.mode == L"BENCH") mode = L"BENCH · MCU 시험 모드";
    else if (known && machine.mode == L"LIVE") mode = L"LIVE · MCU 검사 연동 모드";
    SetText(IdMode, mode);
    SetTone(IdMode, known ? Hmi::Tone::Blue : Hmi::Tone::Red);

    CString permission;
    if (!known) permission = L"수동 제어 차단 · 최신 상태 확인 필요";
    else if (!m_data.simulation) permission = L"현재 MCU 연결: 수동 구동 명령 미지원";
    else if (!noFault) permission = L"수동 시험 차단 · 설비 FAULT 확인";
    else if (!stopped) permission = L"수동 제어 차단 · 운전 또는 검사 진행 중";
    else if (!manual) permission = L"수동 제어 차단 · MANUAL 전환 필요";
    else if (pending) permission = L"명령 처리 중 · ACK / 상태 보고 대기";
    else permission = L"수동 시험 허용 (시연)";
    SetText(IdModeHint, permission);
    SetTone(IdModeHint, available ? Hmi::Tone::Green : Hmi::Tone::Red);

    Enable(IdRequestManual, modeChange && machine.mode != L"MANUAL");
    Enable(IdRequestAuto, modeChange && machine.mode != L"AUTO");
    Enable(IdMainRun, available && machine.mainConveyor == L"STOP");
    Enable(IdAuxForward, available && machine.subConveyor == L"STOP");
    Enable(IdAuxReverse, available && machine.subConveyor == L"STOP");
    // Stops remain available under the command manager's demonstration FAULT policy.
    Enable(IdMainStop, m_data.simulation && known && manual && !pending && machine.mainConveyor != L"STOP");
    Enable(IdAuxStop, m_data.simulation && known && manual && !pending && machine.subConveyor != L"STOP");
    for (UINT id = IdServo1; id <= IdServo3; ++id) Enable(id, available && beltsStopped);

    CString mainState = L"상태 확인 불가";
    if (known && machine.mainConveyor == L"STOP") mainState = L"정지 출력";
    else if (known && machine.mainConveyor == L"RUN") mainState = L"정방향 출력";
    else if (known && machine.mainConveyor.Left(4) == L"PWM ") mainState = machine.mainConveyor;
    SetText(IdMainState, mainState);
    CString auxState = L"상태 확인 불가";
    if (known && machine.subConveyor == L"STOP") auxState = L"정지 출력";
    else if (known && machine.subConveyor == L"FORWARD") auxState = L"정회전 출력";
    else if (known && machine.subConveyor == L"REVERSE") auxState = L"역회전 출력";
    SetText(IdAuxState, auxState);
    SetText(IdServoState, !known ? L"서보 출력 보고: 상태 확인 불가" :
        machine.servoState == L"IDLE" ? CString(L"서보 출력 보고: 대기") : L"서보 출력 보고: " + machine.servoState);

    const auto& last = m_commands.Last();
    const bool stopRecord = last.command == L"!" || last.command == L"AUTO_STOP"
        || last.command == L"MAIN_STOP" || last.command == L"AUX_STOP";
    // Stored HALT is an earlier report, never proof that the current mechanism
    // is physically stopped. Reconnect/boot and freshness are checked separately.
    const bool pastHalt = !m_data.simulation && stopRecord && last.phase == L"HALT_REPORTED"
        && (!known || !machine.stopWritten || machine.reportedMcuState != L"STOPPED");
    CString phase = last.id.IsEmpty() ? L"요청 없음" : CommandLabel(last) + L" · " + PhaseLabel(last.phase);
    if (!m_data.simulation && !last.id.IsEmpty())
        phase = (pastHalt ? CString(L"과거 STOP 기록 · ") :
            stopRecord ? CString(L"마지막 STOP 기록 · ") : CString(L"마지막 명령 · ")) + PhaseLabel(last.phase);
    SetText(IdPhase, phase);
    CString ack = L"ACK: 대기";
    if (!last.id.IsEmpty())
    {
        if (last.phase == L"SENT") ack = L"ACK: 수락 응답 대기";
        else if (last.phase == L"ACK_ACCEPTED" || last.phase == L"STATUS_RECEIVED") ack = L"ACK: 수락 (시연)";
        else ack = L"ACK: " + last.ackText;
    }
    if (!m_data.simulation)
    {
        if (last.id.IsEmpty()) ack = L"송신 기록 없음";
        else if (last.phase == L"QUEUED") ack = L"송신 대기 · MCU 접수 미확인";
        else if (last.phase == L"WRITTEN" || last.phase == L"HALT_REPORTED" || last.phase == L"REPORT_RECEIVED")
            ack = L"OS 송신 완료 기록 · 개별 ACK 없음";
        else ack = L"송신/처리 결과 확인 불가";
    }
    SetText(IdAck, ack);
    CString status = L"상태 보고: 대기";
    if (last.phase == L"STATUS_RECEIVED") status = L"상태 보고: 출력 상태 수신 (시연)";
    else if (last.phase == L"SENT" || last.phase == L"ACK_ACCEPTED") status = L"상태 보고: 후속 상태 대기";
    else if (last.phase == L"OUTCOME_UNKNOWN") status = L"상태 보고: 결과 확인 불가";
    else if (last.phase == L"REJECTED") status = L"상태 보고: 새 상태 없음";
    if (!m_data.simulation)
    {
        status = L"현재 MCU 보고: " + (!known || machine.reportedMcuState.IsEmpty() ?
            CString(L"확인 불가") : machine.reportedMcuState);
        if (stopRecord) status += L" · 물리 정지 미확인";
    }
    SetText(IdReportedStatus, status);
    SetText(IdReason, last.reason);
    SetTone(IdPhase, pending || last.phase == L"OUTCOME_UNKNOWN" || last.phase == L"REJECTED" ?
        Hmi::Tone::Red : Hmi::Tone::Blue);

}

void CManualDlg::OnManualAction(UINT id)
{
    if(m_compact){OnCompactAction(id);return;}
    if(!m_data.simulation){
        if(id==IdMainStop||id==IdAuxStop){m_manualConfirmed=false;m_commands.Submit(L"AUTO_STOP");Refresh();return;}
        if(id==IdRequestManual){
            if(!m_commands.CanSubmit(L"SET_MODE",L"BENCH"))return;
            if(AfxMessageBox(L"실제 수동 점검을 요청합니다. 벨트/서보의 간섭과 전원 차단 수단을 확인했습니까? 개별 이동은 다음 버튼에서 명시적으로 요청합니다.",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
            m_manualConfirmed=m_commands.Submit(L"SET_MODE",L"BENCH");m_manualGeneration=m_data.machine.serialGeneration;
        }else if(id==IdRequestAuto){m_manualConfirmed=false;m_commands.Submit(L"SET_MODE",L"LIVE");}
        else if(id==IdMainRun||id==IdAuxForward||id==IdAuxReverse){
            const bool main=id==IdMainRun;int pwm=0,ms=0;
            if(!ReadNumber(main?MainPwm:AuxPwm,1,192,pwm)||!ReadNumber(main?MainMs:AuxMs,1,5000,ms)){SetText(IdNotice,L"PWM 1..192 / 시간 1..5000ms를 입력해 주세요.");return;}
            CString payload;payload.Format(L"%s %d %d",main?L"MAIN":L"AUX",id==IdAuxReverse?-pwm:pwm,ms);SubmitManual(payload);
        }else if(id>=IdServo1&&id<=IdServo3){
            const unsigned axis=id-IdServo1;int angle=0;if(!ReadNumber(Angle1+axis,0,180,angle)){SetText(IdNotice,L"서보 각도 0..180 필요");return;}
            CString payload;payload.Format(L"SERVO %u %d",axis+1,angle);SubmitManual(payload,axis);
        }else if(id>=StepFirst&&id<StepFirst+12){
            const unsigned axis=(id-StepFirst)/4,index=(id-StepFirst)%4;const int delta[]={-5,5,-1,1};
            const int old=m_data.machine.manualTarget[axis],angle=old+delta[index];
            if(old<0||angle<0||angle>180){SetText(IdNotice,L"현재 명령 목표 확인 후 허용 범위에서 조절해 주세요.");return;}
            CString value;value.Format(L"%d",angle);Control(Angle1+axis)->SetWindowText(value);
            CString payload;payload.Format(L"SERVO %u %d",axis+1,angle);SubmitManual(payload,axis);
        }
        Refresh();return;
    }
    CString command, argument;
    switch (id)
    {
    case IdRequestManual: command = L"SET_MODE"; argument = L"MANUAL"; break;
    case IdRequestAuto: command = L"SET_MODE"; argument = L"AUTO"; break;
    case IdMainRun: command = L"MAIN_RUN"; break;
    case IdMainStop: command = L"MAIN_STOP"; break;
    case IdAuxForward: command = L"AUX_FORWARD"; break;
    case IdAuxReverse: command = L"AUX_REVERSE"; break;
    case IdAuxStop: command = L"AUX_STOP"; break;
    case IdServo1: case IdServo2: case IdServo3:
        command = L"SERVO_TEST";
        // These are local demonstration role slots, not an agreed MCU wire ID.
        argument.Format(L"%u", id - IdServo1 + 1);
        break;
    default: return;
    }

    const bool submitted = m_commands.Submit(command, argument);
    SetText(IdNotice, submitted ? L"시험 요청 등록 (시연) · 출력 보고는 실제 동작 완료와 별개입니다." :
        L"요청 미등록 · 점검 모드의 처리 사유를 확인해 주세요.");
    SetTone(IdNotice, submitted ? Hmi::Tone::Blue : Hmi::Tone::Red);
    Refresh();
    if (GetParent()) GetParent()->PostMessage(WM_APP + 40);
}

bool CManualDlg::ReadNumber(UINT id,int low,int high,int& value) const{
    CString text;GetDlgItemText(id,text);text.Trim();std::uint32_t n=0;
    if(!manual_control::Number(CStringA(text).GetString(),high,n)||n<static_cast<unsigned>(low))return false;
    value=static_cast<int>(n);return true;
}
void CManualDlg::SubmitManual(const CString& payload,int axis){
    if(!m_manualConfirmed||!m_data.ManualBlockedReason().IsEmpty())return;
    if(axis>=0&&m_data.machine.manualTarget[axis]<0&&AfxMessageBox(L"첫 서보 명령은 실제 시작 위치를 알 수 없어 속도 제한을 보장하지 않습니다. 기구 간섭을 확인한 후 이 각도로 이동합니까?",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    if(!m_commands.Submit(L"MANUAL",payload))SetText(IdNotice,L"수동 요청 차단 · 최신 상태/처리 사유 확인");
}


void CManualDlg::BuildCompact()
{
    const auto centered = [](CStatic& label) {
        label.ModifyStyle(SS_TYPEMASK, SS_CENTER | SS_CENTERIMAGE | SS_ENDELLIPSIS);
    };
    Panel({0, 0, 398, 224}, L"운전 모드");
    centered(Text(IdMode, L"현재 모드: 확인 불가", {20, 56, 378, 88}, 10, Hmi::Red, true));
    auto& autoMode = Button(IdRequestAuto, L"AUTO", {81, 106, 193, 140});
    auto& manualMode = Button(IdRequestManual, L"MANUAL", {205, 106, 317, 140});
    autoMode.retainSelectionWhenDisabled = true;
    manualMode.retainSelectionWhenDisabled = true;
    centered(Text(IdModeHint, L"수동 제어: 차단", {20, 152, 378, 176}, 9, Hmi::Red, true));
    centered(Text(IdReason, L"Arduino 연결 필요", {20, 182, 378, 206}, 9, Hmi::Red));

    Panel({410, 0, 808, 224}, L"메인 컨베이어");
    centered(Text(IdMainState, L"현재 상태: 확인 불가", {430, 89, 788, 121}, 10, Hmi::Red, true));
    Button(IdMainRun, L"정방향 운전", {495, 139, 621, 173});
    Button(IdMainStop, L"정지", {633, 139, 723, 173}, Hmi::Tone::Red);

    Panel({820, 0, 1218, 224}, L"보조 컨베이어");
    centered(Text(IdAuxState, L"현재 상태: 확인 불가", {840, 89, 1198, 121}, 10, Hmi::Red, true));
    Button(IdAuxForward, L"정회전", {863, 139, 959, 173});
    Button(IdAuxReverse, L"역회전", {971, 139, 1067, 173});
    Button(IdAuxStop, L"정지", {1079, 139, 1175, 173}, Hmi::Tone::Red);

    Panel({1230, 0, 1660, 224}, L"서보모터");
    centered(Text(IdServoState, L"현재 상태: 확인 불가", {1250, 89, 1640, 121}, 10, Hmi::Red, true));
    Button(IdServo1, L"서보 1", {1268, 139, 1378, 173});
    Button(IdServo2, L"서보 2", {1390, 139, 1500, 173});
    Button(IdServo3, L"서보 3", {1512, 139, 1622, 173});
}
bool CManualDlg::CompactEnabled(UINT id) const {
    if(id==IdRequestManual)return m_commands.CanSubmit(L"SET_MODE",L"BENCH");
    if(id==IdRequestAuto)return m_commands.CanSubmit(L"SET_MODE",L"LIVE");
    if(id==IdMainStop||id==IdAuxStop)return m_commands.CanSubmit(L"AUTO_STOP");
    return m_data.ManualBlockedReason().IsEmpty()&&!m_commands.IsPending();
}
void CManualDlg::OnCompactAction(UINT id) {
    if(!CompactEnabled(id))return;
    if(GetParent())GetParent()->SendMessage(WM_APP+48,id);
}
void CManualDlg::RefreshCompact() {
    const auto& s=m_data.machine;const bool known=s.connected&&s.fresh;
    const auto blocked=m_data.ManualBlockedReason();
    const bool allowed=blocked.IsEmpty()&&!m_commands.IsPending()&&m_compactConfirmed;
    SetText(IdMode,L"현재 모드: "+(known?s.mode:CString(L"확인 불가")));
    SetTone(IdMode,known?Hmi::Tone::Green:Hmi::Tone::Red);
    SetText(IdModeHint,allowed?L"수동 제어: 가능":L"수동 제어: 차단");
    SetTone(IdModeHint,allowed?Hmi::Tone::Green:Hmi::Tone::Red);
    const CString reason=!s.connected?CString(L"Arduino 연결 필요"):!blocked.IsEmpty()?blocked:m_commands.IsPending()?CString(L"명령 응답 대기"):!m_compactConfirmed?CString(L"상세 창에서 수동 점검 확인 필요"):CString();
    SetText(IdReason,reason);Control(IdReason)->ShowWindow(reason.IsEmpty()?SW_HIDE:SW_SHOW);
    for(UINT id=IdRequestManual;id<=IdServo3;++id)Enable(id,CompactEnabled(id));
    for(UINT id:{IdRequestAuto,IdRequestManual}){
        auto* b=static_cast<CHmiButton*>(Control(id));const bool selected=known&&s.mode==(id==IdRequestAuto?L"AUTO":L"MANUAL");
        if(b->selected!=selected){b->selected=selected;b->Invalidate(FALSE);}
    }
    const bool fault=known&&(s.faultCode!=0||s.state==L"FAULT");
    CString main=!known||!s.mainPwmKnown?L"확인 불가":fault?L"오류":s.mainPwm?L"정방향 구동":L"정지";
    CString aux=!known||!s.auxKnown?L"확인 불가":fault?L"오류":s.auxPwm>0?L"정회전":s.auxPwm<0?L"역회전":L"정지";
    CString servo=!known?L"확인 불가":fault?L"오류":s.servoState==L"IDLE"?L"대기":s.servoState==L"BUSY"||s.servoState==L"MOVING"?L"동작 중":L"확인 불가";
    for(const auto& item:{std::make_pair(UINT(IdMainState),main),std::make_pair(UINT(IdAuxState),aux),std::make_pair(UINT(IdServoState),servo)}){
        SetText(item.first,L"현재 상태: "+item.second);SetTone(item.first,item.second==L"확인 불가"||item.second==L"오류"?Hmi::Tone::Red:Hmi::Tone::Green);
    }
}
