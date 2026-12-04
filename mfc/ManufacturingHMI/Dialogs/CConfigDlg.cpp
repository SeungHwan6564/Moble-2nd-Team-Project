#include "pch.h"
#include "CConfigDlg.h"
#include "CManualDlg.h"
#include "CJobRecipeDlg.h"
#include "CAlarmDlg.h"
#include "CAdvancedMcuDlg.h"
#include "../resource.h"
#include "../Core/CDataManager.h"
#include "../Core/CCommandManager.h"
#include "../Communication/CMegaBenchProtocol.h"
#ifdef MOBLE_PC_INTEGRATION
#include "../Core/CVisionIntegration.h"
#endif

namespace
{
CString ResultReception(const CDataManager& data)
{
    if (!data.apiConnected && (!data.apiConnectionError.IsEmpty() || data.apiResultState == L"ERROR")) return L"수신 불가";
    if (data.apiResultState == L"ERROR") return L"조회 오류";
    if (data.apiResultState == L"EMPTY") return (data.recentMode?data.recentLatest:data.apiResultPath == L"/api/v1/mfc/inspections/latest") ? L"검사 대기" : L"회차 기록 없음";
    if (data.apiResultState == L"STOPPED") return L"대기";
    const auto snapshot = data.apiInspection;
    if (!snapshot) return data.apiPolling ? CString(L"수신 중") : CString(L"대기");
    if (data.apiInspectionStale) return L"최신 확인 불가";
    bool pending = snapshot->executionStatus == L"PENDING", imagePending = false, imageError = false;
    if (snapshot->executionStatus == L"FAULT") return L"검사 오류";
    for (const auto& camera : snapshot->cameras)
    {
        if (camera.status == L"ERROR") return L"검사 오류";
        if (camera.status == L"NOT_REQUIRED") continue;
        pending = pending || camera.status == L"PENDING";
        imagePending = imagePending || camera.imageState == L"WAITING";
        imageError = imageError || camera.imageState == L"ERROR" || camera.imageState == L"MISSING";
    }
    if (pending || snapshot->finalJudgment.IsEmpty()) return L"검사 중";
    if (imageError) return L"이미지 수신 오류";
    if (imagePending) return L"이미지 수신 중";
    return (data.recentMode?data.recentLatest:data.apiResultPath == L"/api/v1/mfc/inspections/latest") ? L"최신 결과 수신" : L"과거 결과 수신";
}
void Center(CStatic& text)
{
    text.ModifyStyle(SS_TYPEMASK, SS_CENTER | SS_CENTERIMAGE | SS_ENDELLIPSIS);
}
}


BEGIN_MESSAGE_MAP(CConfigDlg, CHmiPage)
    ON_BN_CLICKED(McuConnect, &CConfigDlg::OnMcuConnect)
    ON_BN_CLICKED(McuDisconnect, &CConfigDlg::OnMcuDisconnect)
    ON_BN_CLICKED(ApiTest, &CConfigDlg::OnApiTest)
    ON_EN_CHANGE(ApiBase, &CConfigDlg::OnApiUrlChanged)
    ON_BN_CLICKED(OpenJob, &CConfigDlg::OnOpenJob)
    ON_BN_CLICKED(OpenAlarms, &CConfigDlg::OnOpenAlarms)
    ON_BN_CLICKED(RescanPorts, &CConfigDlg::OnRescanPorts)
    ON_CONTROL_RANGE(BN_CLICKED, SessionRegister, ClearCycle, &CConfigDlg::OnPrepare)
    ON_CONTROL_RANGE(BN_CLICKED, 2491, 2494, &CConfigDlg::OnOperatorAction)
    ON_MESSAGE(WM_APP+47, &CConfigDlg::OnAdvancedCommand)
    ON_MESSAGE(WM_APP+48, &CConfigDlg::OnCompactManualRequest)
    ON_WM_SIZE()
    ON_MESSAGE(WM_APP + 40, &CConfigDlg::OnManualChanged)
END_MESSAGE_MAP()

CConfigDlg::CConfigDlg(CDataManager& data, CCommandManager& commands, CWnd* parent)
    : CHmiPage(IDD_CONFIG_DLG, data, commands, parent)
{
    m_commands.SetSerialSender([this](const CString& line) { return m_serial.SendLine(line); });
    m_commands.SetRecoveryHandler([this](std::uint64_t generation){return m_serial.AcknowledgeRecovered(generation);});
    m_commands.SetEnvironmentCancelHandler([this]{m_serial.CancelEnvironmentSettings();});
    m_data.workRequest=[this](const CString& operation,const CString& name,const CString& recipe,int id){
        auto base=ServerUrl();base.Trim();base.TrimRight(L"/");CString error;
        if(!CApiClient::ValidateBaseUrl(base,error)){m_data.Log(error);return false;}
        if(base!=m_workBase){
            if(!m_workBase.IsEmpty()&&!m_data.WorkMutationBlockedReason().IsEmpty())return false;
            const auto generation=m_workOrders.Connect(base);if(!generation)return false;
            m_workBase=base;m_data.ConnectWorkOrders(base,generation);
        }
        if(operation==L"CURRENT")return true;
        if(!m_data.WorkMutationBlockedReason().IsEmpty())return false;
        if(!m_workOrders.Submit(operation,name,recipe,id))return false;
        m_data.work.pending=true;return true;
    };
#ifdef MOBLE_PC_INTEGRATION
    if(!m_data.simulation)m_vision=std::make_unique<CVisionIntegration>(m_data,m_serial);
#endif
}

CConfigDlg::~CConfigDlg()
{
    // Remove the captured owner before joining the serial worker and destroying controls.
    m_commands.SetSerialSender({});
    m_commands.SetRecoveryHandler({});
    m_commands.SetEnvironmentCancelHandler({});
    m_data.workRequest={};m_workOrders.Disconnect();
    CloseSerial();
    if(m_advanced && m_advanced->GetSafeHwnd())m_advanced->DestroyWindow();
    if(m_jobDialog && m_jobDialog->GetSafeHwnd()) m_jobDialog->DestroyWindow();
    if(m_alarmDialog && m_alarmDialog->GetSafeHwnd()) m_alarmDialog->DestroyWindow();
    if (m_manual && m_manual->GetSafeHwnd()) m_manual->DestroyWindow();
}

void CConfigDlg::Build()
{
    Panel({0, 0, 824, 238}, L"Arduino USB Serial");
    Text(2450, L"COM 포트", {20, 52, 240, 74}, 9, Hmi::Ink).ModifyStyle(0, SS_CENTERIMAGE);
    Combo(ComPort, {20, 82, 240, 270});
    Button(RescanPorts, L"새로고침", {252, 82, 354, 116});
    Text(2451, L"통신 속도", {380, 52, 520, 74}, 9, Hmi::Ink).ModifyStyle(0, SS_CENTERIMAGE);
    Text(BaudRate, L"115200 bps", {380, 82, 520, 116}, 10, Hmi::Ink, true).ModifyStyle(0, SS_CENTERIMAGE);
    Button(McuConnect, L"연결", {544, 82, 642, 116}, Hmi::Tone::Blue);
    Button(McuDisconnect, L"연결 해제", {654, 82, 804, 116});
    Text(2460, L"연결 상태", {20, 140, 240, 162}, 9, Hmi::Ink).ModifyStyle(0, SS_CENTERIMAGE);
    Text(2461, L"Arduino 응답", {268, 140, 804, 162}, 9, Hmi::Ink).ModifyStyle(0, SS_CENTERIMAGE);
    Center(Text(McuState, L"미연결", {20, 168, 240, 196}, 10, Hmi::Red, true));
    Center(Text(McuResponse, L"대기", {268, 168, 804, 196}, 10, Hmi::Red, true));
    Text(McuFeedback, L"", {20, 204, 804, 232}, 9, Hmi::Red);
    RefreshPorts();

    Panel({836, 0, 1660, 238}, L"ASP.NET Core API 서버");
    Text(2452, L"서버 URL", {856, 52, 1494, 74}, 9, Hmi::Ink).ModifyStyle(0, SS_CENTERIMAGE);
    Edit(ApiBase, {856, 82, 1494, 116}, false, true).SetWindowText(m_data.serverBaseUrl);
    Button(ApiTest, L"연결 테스트", {1506, 82, 1640, 116}, Hmi::Tone::Blue);
    Text(2458, L"API 서버 상태", {856, 140, 1120, 162}, 9, Hmi::Ink).ModifyStyle(0, SS_CENTERIMAGE);
    Text(2459, L"최근 검사 데이터 수신 상태", {1150, 140, 1640, 162}, 9, Hmi::Ink).ModifyStyle(0, SS_CENTERIMAGE);
    Center(Text(ApiState, L"미연결", {856, 168, 1120, 196}, 10, Hmi::Red, true));
    Center(Text(ApiFeedback, L"대기", {1150, 168, 1640, 196}, 10, Hmi::Red, true));
    Text(ApiError, L"", {856, 204, 1640, 232}, 9, Hmi::Red);

    Panel({0, 250, 1660, 404}, L"카메라 연결 상태");
    const wchar_t* names[] = {L"TOP", L"LEFT", L"RIGHT"};
    const UINT states[] = {CameraTopState, CameraLeftState, CameraRightState};
    for (int i = 0; i < 3; ++i)
    {
        const int x = 20 + i * 552;
        Center(Text(2454 + i, names[i], {x, 302, x + 512, 328}, 10, Hmi::Ink, true));
        Center(Text(states[i], L"미연결", {x, 342, x + 512, 374}, 10, Hmi::Red, true));
    }
    m_manual = std::make_unique<CManualDlg>(m_data, m_commands, this);
    m_manual->UseCompactLayout();
    if (m_manual->Create(IDD_MANUAL_DLG, this)) { ArrangeManual(); m_manual->ShowWindow(SW_SHOW); }
    else
    {
        m_manual.reset();
        Text(ManualHostNotice, L"점검 화면 생성 오류", {20, 442, 1640, 474}, 10, Hmi::Red, true);
    }
    // Operator workflows remain explicit; the compact manual panel does not
    // replace SESSION/HOME preparation or empty/recovery acknowledgement.
    Button(2491,L"운전 준비",{20,660,230,694},Hmi::Tone::Blue);
    Button(2492,L"비움 확인·다음 검사 준비",{242,660,570,694});
    Button(2493,L"오류 복구",{582,660,794,694});
    Button(2494,L"상세 MCU 점검",{806,660,1074,694});
    Button(OpenJob,L"작업 · 레시피",{1086,660,1358,694});
    Button(OpenAlarms,L"알람 · 조치",{1370,660,1640,694});
    Text(2495,L"운전 준비·다음 검사·복구는 명시 요청 후 MCU 응답을 확인합니다. 자동 START 없음.",{20,704,1640,736},10,Hmi::Ink,true);
}

void CConfigDlg::RefreshCameras()
{
    const wchar_t* channels[]={L"TOP",L"LEFT",L"RIGHT"};
    const UINT ids[]={CameraTopState,CameraLeftState,CameraRightState};
    for(unsigned i=0;i<3;++i){
        const auto* frame=m_data.Camera(channels[i]);
        const bool actual=frame&&frame->connected&&!frame->demo;
        const bool fresh=actual&&m_data.CameraFresh(channels[i],GetTickCount64());
        SetText(ids[i],fresh?L"정상":actual?L"수신 오류":L"미연결");
        SetTone(ids[i],fresh?Hmi::Tone::Green:Hmi::Tone::Red);
    }
}

void CConfigDlg::Refresh()
{
    if (!Control(McuState)) return;
    const auto& machine = m_data.machine;
    const bool actualMcu = machine.connected && !m_data.simulation;
    SetText(McuState,!actualMcu?L"미연결":machine.fresh?L"연결됨":L"응답 확인 중");
    SetTone(McuState,actualMcu&&machine.fresh?Hmi::Tone::Green:Hmi::Tone::Red);
    SetText(McuResponse,!actualMcu?L"대기":machine.fresh?L"설비 상태 수신":L"최신 상태 대기");
    SetTone(McuResponse,actualMcu&&machine.fresh?Hmi::Tone::Green:Hmi::Tone::Red);
    CString feedback=m_mcuFeedback;
    if(actualMcu&&machine.fresh)feedback.Format(L"SESSION=%s 확인=%u | HOME1/2=%u/%u | 준비정보=%u · 상세 MCU에서 NC·출력 확인",
        machine.mcuSession.GetString(),machine.externalSessionConfirmed,machine.homeReady[0],machine.homeReady[1],machine.preparationComplete);
    SetText(McuFeedback,feedback);SetTone(McuFeedback,actualMcu&&machine.fresh?Hmi::Tone::Neutral:Hmi::Tone::Red);
    Control(McuFeedback)->ShowWindow(feedback.IsEmpty()?SW_HIDE:SW_SHOW);
    Enable(McuConnect,m_hasPorts&&!m_serial.IsConnected()&&!machine.connected);
    Enable(McuDisconnect,m_serial.IsConnected()||machine.connected);
    Enable(ComPort,m_hasPorts&&!machine.connected);Enable(RescanPorts,!machine.connected);
    SetText(ApiState,m_data.apiConnected?L"정상":!m_data.apiConnectionError.IsEmpty()?L"통신 오류":m_data.apiPolling?L"확인 중":L"미연결");
    SetTone(ApiState,m_data.apiConnected?Hmi::Tone::Green:Hmi::Tone::Red);
    const CString receipt=ResultReception(m_data);SetText(ApiFeedback,receipt);
    SetTone(ApiFeedback,receipt==L"최신 결과 수신"||receipt==L"과거 결과 수신"?Hmi::Tone::Green:Hmi::Tone::Red);
    SetText(ApiError,!m_apiFeedback.IsEmpty()?m_apiFeedback:m_data.apiReadError);
    Enable(2491,m_commands.CanBeginOperatorAction(CCommandManager::OperatorAction::Prepare));
    Enable(2492,m_commands.CanBeginOperatorAction(CCommandManager::OperatorAction::NextInspection));
    Enable(2493,m_commands.CanBeginOperatorAction(CCommandManager::OperatorAction::Recover));
    // Legacy single-cycle helpers remain for older firmware; LIVE continuous
    // runs advance within the Mega and do not require these operator clicks.
    Control(2492)->ShowWindow(machine.continuousSupported?SW_HIDE:SW_SHOW);
    Control(2493)->ShowWindow(machine.continuousSupported?SW_HIDE:SW_SHOW);
    const bool runFresh=m_data.ContinuousRunFresh(GetTickCount64());
    CString runNotice;
    if(machine.continuousEnabled)runNotice=!runFresh?L"연속 운전 상태 확인 중 · 새 제품 투입 대기":
        machine.inputAllowed?L"연속 운전 · 투입 가능 · 제품을 한 개씩 넣어 주세요":
        machine.continuousPhase==L"AUX_FINISH_WAIT"?L"보조 처리 중 · 메인 운전 유지 · 다음 투입 대기":
        machine.continuousPhase==L"SENSOR_CLEAR_WAIT"?L"회차 마무리 중 · 센서 미감지 확인 후 다음 투입 자동 허용":
        L"제품 검사·배출 중 · 다음 투입 대기";
    SetText(2495,runNotice.IsEmpty()?m_commands.OperatorNotice():runNotice);
    if(m_advanced&&m_advanced->GetSafeHwnd())m_advanced->Refresh();
    RefreshCameras();
    if (m_manual && m_manual->GetSafeHwnd()) {m_manual->SetCompactConfirmation(m_advanced && m_advanced->ManualConfirmed());m_manual->Refresh();}
    if (m_jobDialog && m_jobDialog->GetSafeHwnd() && m_jobDialog->IsWindowVisible()) m_jobDialog->Refresh();
    if (m_alarmDialog && m_alarmDialog->GetSafeHwnd() && m_alarmDialog->IsWindowVisible()) m_alarmDialog->Refresh();
    // Periodic refresh never overwrites the operator's server address edits.
}

void CConfigDlg::NotifyParent()
{
    Refresh();
    if (GetParent()) GetParent()->PostMessage(WM_APP + 40);
}

CString CConfigDlg::ServerUrl() const
{
    CString url = m_data.serverBaseUrl;
    if (const CWnd* edit = GetDlgItem(ApiBase)) edit->GetWindowText(url);
    url.Trim();
    return url;
}

void CConfigDlg::OnMcuConnect()
{
    if (m_data.simulation || m_serial.IsConnected() || m_data.machine.connected || !m_hasPorts) return;
    auto* ports = static_cast<CComboBox*>(Control(ComPort));
    if (ports->GetCurSel() == CB_ERR)
    {
        m_mcuFeedback = L"COM 포트를 선택해 주세요.";
        NotifyParent();
        return;
    }
    CString port;
    ports->GetLBText(ports->GetCurSel(), port);
    if (m_serial.Connect(port, 115200) && m_serial.IsConnected())
    {
        m_data.SetSerialLink(true, m_serial.Generation());
        m_lastSerialPoll = 0;
        m_mcuFeedback = L"포트 연결 · 운전 허용은 최신 MCU 상태 보고 후 판단";
    }
    else
    {
        m_data.SetSerialLink(false, m_serial.Generation());
        m_mcuFeedback = m_serial.LastError();
        m_data.Log(m_serial.LastError());
    }
    NotifyParent();
}

void CConfigDlg::OnMcuDisconnect()
{
    CloseSerial();
    m_mcuFeedback = L"연결 해제 · 설비 정지 여부는 확인 불가";
    NotifyParent();
}

void CConfigDlg::OnApiTest()
{
    const CString url = ServerUrl();
    CString error;
    if (!CApiClient::ValidateBaseUrl(url, error))
    {
        m_apiFeedback = error;
        NotifyParent();
        return;
    }
    m_apiFeedback.Empty();
    if(m_data.workRequest)m_data.workRequest(L"CURRENT",L"",L"",0);
    // Main owns the cancellable worker. No HTTP or image IO on the UI thread.
    if (GetParent()) GetParent()->PostMessage(WM_APP + 42);
}

void CConfigDlg::RefreshPorts()
{
    auto* ports=static_cast<CComboBox*>(Control(ComPort));
    if(!ports || m_serial.IsConnected() || m_data.machine.connected) return;
    CString selected;
    if(ports->GetCurSel()!=CB_ERR) ports->GetLBText(ports->GetCurSel(),selected);
    ports->ResetContent();m_hasPorts=false;
    for(unsigned number=1;number<=256;++number) {
        CString port;port.Format(L"COM%u",number);wchar_t target[512]{};
        if(::QueryDosDeviceW(port,target,_countof(target))) {ports->AddString(port);m_hasPorts=true;}
    }
    if(!m_hasPorts) ports->AddString(L"검색된 포트 없음");
    const int previous=ports->FindStringExact(-1,selected);
    ports->SetCurSel(previous==CB_ERR?0:previous);
}
void CConfigDlg::OnRescanPorts() {RefreshPorts();Refresh();}
void CConfigDlg::OnPrepare(UINT id)
{
    if(m_data.simulation)return;
    CString command,argument;
    if(id==SessionRegister){
        GUID guid{};if(FAILED(CoCreateGuid(&guid)))return;
        wchar_t text[40]{};StringFromGUID2(guid,text,40);argument=L"PC";
        for(wchar_t c:text)if((c>=L'0'&&c<=L'9')||(c>=L'A'&&c<=L'F')){argument+=c;if(argument.GetLength()==16)break;}
        command=L"SESSION";
    }else if(id==HomeOne||id==HomeTwo){
        if(AfxMessageBox(L"HOME은 서보를 움직일 수 있습니다. 기구 간섭·전원 차단 수단을 확인했습니까?",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
        command=id==HomeOne?L"HOME1":L"HOME2";
    }else if(id==BenchMode){command=m_data.machine.reportedMcuState==L"IDLE"?L"SET_MODE":L"BENCH";argument=L"BENCH";}
    else if(id==LiveMode){command=L"SET_MODE";argument=L"LIVE";}
    else {
        if(AfxMessageBox(L"벨트·슈트·분류 장치와 남은 제품을 직접 확인했습니까? 이 확인은 센서 증명이 아닙니다. 자동 재시작하지 않습니다.",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
        command=id==VerifyEmpty?L"VERIFYEMPTY":id==ResumeRun?L"RESUME":L"CLEAR";
    }
    m_commands.Submit(command,argument);NotifyParent();
}
void CConfigDlg::OnOpenJob()
{
    if(!m_jobDialog) m_jobDialog=std::make_unique<CJobRecipeDlg>(m_data,GetTopLevelParent());
    m_jobDialog->Open();
}
void CConfigDlg::OnOpenAlarms()
{
    if(!m_alarmDialog) m_alarmDialog=std::make_unique<CAlarmDlg>(m_data,GetTopLevelParent());
    m_alarmDialog->Open();
}

void CConfigDlg::ArrangeManual()
{
    // Native combo height excludes its drop list; align its closed face with the button.
    if(auto* combo=Control(ComPort))if(auto* button=Control(RescanPorts)){
        CRect box,refresh;combo->GetWindowRect(box);button->GetWindowRect(refresh);
        ScreenToClient(box);ScreenToClient(refresh);
        const int top=refresh.CenterPoint().y-box.Height()/2;
        combo->SetWindowPos(nullptr,box.left,top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    if (!m_manual || !m_manual->GetSafeHwnd()) return;
    const CRect host = MapLayoutRect({0, 416, 1660, 648});
    m_manual->MoveWindow(host, TRUE);
}

void CConfigDlg::OnSize(UINT type, int cx, int cy)
{
    CHmiPage::OnSize(type, cx, cy);
    ArrangeManual();
}

LRESULT CConfigDlg::OnManualChanged(WPARAM, LPARAM)
{
    NotifyParent();
    return 0;
}

void CConfigDlg::CloseSerial()
{
#ifdef MOBLE_PC_INTEGRATION
    if(m_vision)m_vision->Cancel();
#endif
    const bool wasConnected=m_data.machine.connected;
    m_serial.Disconnect();
    if (wasConnected) m_data.SetSerialLink(false, m_serial.Generation());
}

void CConfigDlg::PumpSerial()
{
    if (m_data.simulation) return;
    PumpWorkOrders();
    const auto now = ::GetTickCount64();
    for (const auto& event : m_serial.DrainEvents())
    {
        if (event.generation != m_data.machine.serialGeneration) continue;
        if (event.kind == SerialEvent::Kind::Line)
        {
            if(event.text.rfind("ENV,",0)==0||event.text.rfind("ENV_READY,",0)==0||
                event.text.rfind("ENV_ACK,",0)==0||event.text.rfind("ENV_ERR,",0)==0){
                // Environment replies never acknowledge/reject a process command,
                // and samples never extend Mega preparation/heartbeat freshness.
                m_commands.ObserveSerialEvent(event);
                m_data.ApplyEnvironmentLine(event.text,now);continue;
            }
            if(m_data.ApplyEnvironmentLine(event.text,now))continue;
            m_data.ApplyMegaMessage(ParseMegaBenchLine(event.text), event.generation, now);
            const auto& machine = m_data.machine;
            m_mcuFeedback.Format(L"SESSION=%s PASSAGE=%u REQUEST=%u · %s",
                machine.mcuSession.GetString(), machine.mcuPassage, machine.mcuRequest,
                m_data.pcInspectionOwner ? L"PC 검사 연결 · 결과/MCU 접수 별도" : L"수신만 / AI 미실행");
        }
        m_commands.ObserveSerialEvent(event);
        if (event.kind == SerialEvent::Kind::Error)
        {
            m_mcuFeedback = m_serial.LastError();
            m_data.Log(L"[Serial 오류] " + m_mcuFeedback);
        }
    }
    if (m_data.machine.connected && !m_serial.IsConnected())
    {
        m_data.SetSerialLink(false, m_serial.Generation());
        m_mcuFeedback = m_serial.LastError();
    }
    m_data.ExpireSerialStatus(now);
    // A modeless detail window can remain open while another main page is active.
    if(m_advanced&&m_advanced->GetSafeHwnd()&&m_advanced->IsWindowVisible())m_advanced->Refresh();
#ifdef MOBLE_PC_INTEGRATION
    if(m_vision)m_vision->Pump();
#endif
    if (m_serial.IsConnected() &&
        (m_lastSerialPoll == 0 || now - m_lastSerialPoll >= 1000))
    {
        // Background STATUS uses the same bounded writer and never replaces the
        // operator's STOP history. A queued STOP has priority over this query.
        m_lastSerialPoll = now;
        if (!m_serial.SendLine(L"STATUS"))
        {
            m_mcuFeedback = m_serial.LastError();
            m_data.Log(L"[Serial 조회 오류] " + m_mcuFeedback);
        }
    }
}

void CConfigDlg::PumpWorkOrders(){
    const auto revision=m_data.work.revision;
    WorkOrderEvent event;while(m_workOrders.TryPop(event))m_data.ApplyWorkOrderEvent(event,GetTickCount64());
    m_data.ExpireWorkOrder(GetTickCount64());
    const auto state=m_data.machine.reportedMcuState;
    if(revision!=m_data.work.revision&&m_data.machine.connected&&!m_data.machine.stopRequested&&
        !state.IsEmpty()&&state!=L"IDLE"&&state!=L"STOPPED"&&state!=L"FAULT"&&state!=L"WAIT_CLEAR"){
        m_data.Log(L"[작업 변경/실패] 진행 중 회차 취소 및 STOP 요청 · 자동 재출발 없음");
        m_commands.Submit(L"AUTO_STOP");
    }
}

LRESULT CConfigDlg::OnAdvancedCommand(WPARAM id,LPARAM){OnPrepare(static_cast<UINT>(id));return 0;}
void CConfigDlg::OnOperatorAction(UINT id){
    if(id==2494){if(!m_advanced)m_advanced=std::make_unique<CAdvancedMcuDlg>(m_data,m_commands,this);m_advanced->Open();return;}
    const auto action=id==2491?CCommandManager::OperatorAction::Prepare:id==2492?CCommandManager::OperatorAction::NextInspection:CCommandManager::OperatorAction::Recover;
    if(!m_commands.CanBeginOperatorAction(action))return;
    const bool prepareRecovery=id==2491&&(m_data.machine.reportedMcuState==L"STOPPED"||m_data.machine.reportedMcuState==L"FAULT"||
        m_data.machine.stopRequested||m_data.machine.auxStopLatch||m_data.machine.estopLatched);
    CString prompt=id==2491?(prepareRecovery?
        L"원인 조치와 비상정지 버튼 해제 후, 제품·메인/보조 벨트·슈트가 비어 있고 장비가 실제 정지했는지 확인했습니까? 기존 복구 절차를 확인한 뒤 필요한 HOME1/2와 LIVE 준비를 진행합니다. HOME은 서보를 움직입니다. 운전 시작은 별도로 눌러야 합니다.\nMCU 원인: "+m_data.machine.faultMessage:
        CString(L"운전 준비를 요청합니다. 필요한 HOME1/2는 실제 서보를 움직입니다. 기구 간섭과 전원 차단 수단을 확인했습니까? 운전 시작은 별도로 눌러야 합니다.")):
        id==2492?L"제품 수거와 메인·보조 벨트·슈트의 비움을 직접 확인했습니까? 확인 후 현재 회차만 정리합니다. 자동 START하지 않습니다.":
        L"오류 원인을 조치하고 제품·벨트·슈트·분류 장치가 비었으며 실제로 정지했는지 확인했습니까? ESTOP 등 MCU 거부 시 중단합니다. 복구 후 HOME/LIVE/START는 실행하지 않습니다.\nMCU 원인: "+m_data.machine.faultMessage;
    if(AfxMessageBox(prompt,MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    GUID guid{};CString session=L"PC";if(FAILED(CoCreateGuid(&guid)))return;
    wchar_t text[40]{};StringFromGUID2(guid,text,40);
    for(wchar_t c:text)if((c>=L'0'&&c<=L'9')||(c>=L'A'&&c<=L'F')){session+=c;if(session.GetLength()==16)break;}
    m_commands.BeginOperatorAction(action,true,session);NotifyParent();
}

std::int64_t CConfigDlg::RequestedPassage() const { return 0; }
void CConfigDlg::OnQueryAccepted() {}
void CConfigDlg::OnQueryCancelled() {}
void CConfigDlg::OnApiStop(){if(GetParent())GetParent()->PostMessage(WM_APP+43);}

void CConfigDlg::OnApiUrlChanged()
{
    if (!Control(ApiError)) return;
    m_apiFeedback.Empty();
    if (m_data.apiPolling && ServerUrl() != m_data.serverBaseUrl && GetParent())
        GetParent()->SendMessage(WM_APP + 43); // Cancel the old address without blocking its worker.
    Refresh();
}

CString CConfigDlg::CameraConnectionState(const CString& channel) const
{
    const int id = channel == L"TOP" ? CameraTopState : channel == L"LEFT" ? CameraLeftState : CameraRightState;
    CString state;
    if (const auto* control = GetDlgItem(id)) control->GetWindowText(state);
    return state.IsEmpty() ? CString(L"미연결") : state;
}

LRESULT CConfigDlg::OnCompactManualRequest(WPARAM id, LPARAM) {
    if(id<2160||id>2169)return 0;
    if(!m_advanced)m_advanced=std::make_unique<CAdvancedMcuDlg>(m_data,m_commands,this);
    m_advanced->OpenManual(static_cast<UINT>(id));
    Refresh();return 0;
}
