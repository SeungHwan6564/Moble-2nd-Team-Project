#include "pch.h"
#include "CAdvancedMcuDlg.h"
#include "CManualDlg.h"
#include "../resource.h"
CAdvancedMcuDlg::CAdvancedMcuDlg(CDataManager& d,CCommandManager& c,CWnd* p):CDialogEx(148,p),m_data(d),m_commands(c){}
CAdvancedMcuDlg::~CAdvancedMcuDlg(){if(m_manual&&m_manual->GetSafeHwnd())m_manual->DestroyWindow();}
void CAdvancedMcuDlg::Open(bool activate){if(!GetSafeHwnd()&&!Create(148,GetParent()))return;Refresh();if(activate){CenterWindow();ShowWindow(SW_SHOW);}}
BOOL CAdvancedMcuDlg::OnInitDialog(){
    CDialogEx::OnInitDialog();Hmi::Font(m_font,10);
    const wchar_t* labels[]={L"SESSION 등록",L"HOME1",L"HOME2",L"BENCH",L"LIVE",L"VERIFYEMPTY",L"RESUME",L"CLEAR"};
    for(unsigned i=0;i<8;++i){m_buttons[i].Create(labels[i],WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON,CRect(12+i*126,12,132+i*126,48),this,2480+i);m_buttons[i].SetFont(&m_font);}
    m_report.Create(WS_CHILD|WS_VISIBLE|WS_BORDER|WS_VSCROLL|ES_MULTILINE|ES_READONLY,CRect(12,60,1020,265),this,2490);m_report.SetFont(&m_font);
    m_manual=std::make_unique<CManualDlg>(m_data,m_commands,this);
    if(m_manual->Create(IDD_MANUAL_DLG,this)){m_manual->MoveWindow(12,277,1008,310);m_manual->ShowWindow(SW_SHOW);}
    SetWindowPos(nullptr,0,0,1050,635,SWP_NOMOVE|SWP_NOZORDER);return TRUE;
}
BOOL CAdvancedMcuDlg::OnCommand(WPARAM w,LPARAM l){
    const UINT id=LOWORD(w);
    if(HIWORD(w)==BN_CLICKED&&id>=2480&&id<=2487){GetParent()->SendMessage(WM_APP+47,id);Refresh();return TRUE;}
    return CDialogEx::OnCommand(w,l);
}
void CAdvancedMcuDlg::Refresh(){
    if(!GetSafeHwnd())return;
    const auto& s=m_data.machine;const auto& result=m_commands.Last();
    const wchar_t* cmd[]={L"SESSION",L"HOME1",L"HOME2",L"SET_MODE",L"SET_MODE",L"VERIFYEMPTY",L"RESUME",L"CLEAR"};
    for(unsigned i=0;i<8;++i){CString arg=i==0?L"PC_CHECK":i==3?L"BENCH":i==4?L"LIVE":L"";CString c=cmd[i];if(i==3&&s.reportedMcuState!=L"IDLE")c=L"BENCH";m_buttons[i].EnableWindow(!m_data.simulation&&m_commands.CanSubmit(c,arg));}
    CString estop=L"입력 미수신/미지원 · 정상이라고 판정하지 않음";
    if(s.estopSupported){
        const auto now=GetTickCount64();
        if(!s.estopKnown||!s.estopTick||now<s.estopTick||now-s.estopTick>3000)estop=L"D26 NC 입력 보고 만료/확인 불가 · 동작 제한";
        else estop.Format(L"D26 NC=%s · LATCH=%d · %s",s.estopOpen?L"OPEN":L"CLOSED",s.estopLatched,
            s.estopOpen?L"물리 버튼 해제·배선 확인 필요":s.estopLatched?L"VERIFYEMPTY → RESUME → CLEAR 필요":L"입력 CLOSED 보고 · 물리 안전 보장과 별개");
    }
    CString text;text.Format(L"최신=0이면 아래 수치는 초기/과거 보고이며 현재 물리 상태는 미확인입니다.\r\nMCU=%s · 최신=%d · MODE=%s · SESSION=%s / 확인=%d\r\nHOME1/2=%d/%d (MCU 명령 보고, 물리 위치 미계측) · 준비정보=%d\r\nSTOP 요청=%d · AUX STOP_LATCH=%d · FAULT=%s\r\nESTOP: %s\r\n메인 PWM=%u · 보조 PWM=%d / 예약=%d / PHASE=%u / READY=%d · LINK=%s\r\nTOP=%s / CLEAR=%d · SIDE=%s / CLEAR=%d\r\n마지막 명령=%s · %s\r\n%s\r\n%s\r\n%s",
        s.reportedMcuState.GetString(),s.fresh,s.mode.GetString(),s.mcuSession.GetString(),s.externalSessionConfirmed,
        s.homeReady[0],s.homeReady[1],s.preparationComplete,s.stopRequested,s.auxStopLatch,s.faultMessage.GetString(),
        estop.GetString(),
        s.mainPwm,s.auxPwm,s.auxPending,s.auxPhase,s.auxReady,s.linkPhase.GetString(),
        !s.fresh||!s.topIrKnown?L"확인 불가":s.topIr?L"감지":L"미감지",s.topClear,
        !s.fresh||!s.sideIrKnown?L"확인 불가":s.sideIr?L"감지":L"미감지",s.sideClear,
        result.command.GetString(),result.phase.GetString(),result.ackText.GetString(),result.reason.GetString(),m_commands.OperatorNotice().GetString());
    CString previous;m_report.GetWindowText(previous);if(previous!=text)m_report.SetWindowText(text);
    if(m_manual&&m_manual->GetSafeHwnd())m_manual->Refresh();
}

bool CAdvancedMcuDlg::ManualConfirmed() const {return m_manual&&m_manual->ManualConfirmed();}
void CAdvancedMcuDlg::OpenManual(UINT action) {
    const bool stop=action==2163||action==2166;
    Open(!stop);if(!m_manual||!m_manual->GetSafeHwnd())return;
    // STOP uses the unchanged original handler. Mode and movement choices open
    // the existing controls: AUTO/MANUAL labels never silently become BENCH/LIVE.
    if(stop){
        auto* b=m_manual->GetDlgItem(action);
        if(b&&b->IsWindowEnabled())m_manual->SendMessage(WM_COMMAND,MAKEWPARAM(action,BN_CLICKED),reinterpret_cast<LPARAM>(b->GetSafeHwnd()));
    }else{
        const UINT input=action==2160||action==2161?action:action==2162?2170:action==2164||action==2165?2172:2174+(action-2167);
        if(auto* edit=m_manual->GetDlgItem(input))edit->SetFocus();
    }
    Refresh();
}
