#include "pch.h"
#include "CMonitoringDlg.h"
#include "../resource.h"
#include "../Communication/CInspectionParser.h"
#include <limits>

namespace
{
// Keep the process row readable even at the minimum scroll-canvas height.
constexpr int ProcessRowTop = 40, ProcessRowBottom = 78;
CString PinNumbers(const std::vector<int>& pins)
{
    CString text;
    for (int pin : pins)
    {
        CString value; value.Format(L"%d", pin);
        if (!text.IsEmpty()) text += L", "; text += value;
    }
    return text;
}
CString BundlePins(const ApiInspectionSnapshot& snapshot)
{
    if (snapshot.componentType == L"CAMERA_MODULE") return L"해당 없음";
    CString result;
    for (const auto& camera : snapshot.cameras)
    {
        if (camera.missingPins.empty()) continue;
        if (!result.IsEmpty()) result += L" / "; result += camera.role + L" " + PinNumbers(camera.missingPins);
    }
    return result.IsEmpty() ? snapshot.executionStatus == L"COMPLETED" ? CString(L"없음") : CString(L"미확정") : result;
}
CString BundleDefects(const ApiInspectionSnapshot& snapshot)
{
    CString text; std::vector<CString> codes;
    for (const auto& camera : snapshot.cameras)
        for (const auto& code : camera.defectCodes)
        {
            bool seen = false; for (const auto& existing : codes) if (existing == code) { seen = true; break; }
            if (!seen) codes.push_back(code);
        }
    for (const auto& code : codes) { if (!text.IsEmpty()) text += L", "; text += ApiDefectLabel(code); }
    return !text.IsEmpty() ? text : snapshot.executionStatus == L"COMPLETED" ? CString(L"없음") : CString(L"미확정");
}
CString Output(const CString& code, bool known, bool auxiliary)
{
    if (!known) return L"확인 불가";
    if (!auxiliary && code.Left(3) == L"PWM")
    {
        CString pwm = code;
        const int suffix = pwm.Find(L" ("); if (suffix >= 0) pwm = pwm.Left(suffix);
        pwm.Replace(L"PWM=", L"PWM "); pwm.Replace(L"PWM:", L"PWM ");
        return pwm;
    }
    if (code == L"STOP") return L"정지";
    if (code == L"RUN" || code == L"FORWARD") return auxiliary ? L"정회전" : L"정방향";
    if (code == L"REVERSE" && auxiliary) return L"역회전";
    return L"확인 불가";
}
CString ShortReadReason(const CDataManager& data)
{
    const CString error = data.apiReadError;
    if (data.apiReadHttpStatus == 503) return L"서버 처리 오류";
    if (data.apiReadHttpStatus == 401 || data.apiReadHttpStatus == 403) return L"접근 권한 확인";
    if (data.apiReadHttpStatus >= 500) return L"서버 오류";
    if (data.apiReadHttpStatus > 0 && data.apiReadHttpStatus != 200)
    {
        CString reason; reason.Format(L"HTTP %d", data.apiReadHttpStatus); return reason;
    }
    if (error.Find(L"시간") >= 0 || error.Find(L"timeout") >= 0) return L"응답 시간 초과";
    if (error.Find(L"JSON") >= 0 || error.Find(L"필드") >= 0 || error.Find(L"형식") >= 0) return L"응답 형식 오류";
    return L"서버 응답 확인";
}
CString ShortBlockedReason(const CDataManager& data, const CString& blocked)
{
    const auto& machine = data.machine;
    if (!machine.connected) return L"Arduino 연결 필요";
    if (!machine.fresh) return L"MCU 상태 수신 필요";
    if (machine.faultCode || machine.state == L"FAULT")
    {
        CString fault = L"설비 오류";
        if (machine.faultCode) fault.Format(L"설비 오류 · 코드 %d", machine.faultCode);
        if (!machine.faultMessage.IsEmpty()) fault += L" · " + machine.faultMessage.Left(70);
        return fault;
    }
    if (blocked.IsEmpty()) return L"시작 가능";
    return blocked;
}
CString OperatorAction(const CDataManager& data, const CString& reason)
{
    if (reason == L"시작 가능") return L"자동 시작을 눌러 주세요.";
    if (!data.machine.connected) return L"점검·설정에서 Arduino를 연결해 주세요.";
    if (!data.machine.fresh) return L"점검·설정에서 통신 상태를 확인해 주세요.";
    if (data.machine.faultCode || data.machine.state == L"FAULT") return L"장비 오류를 확인하고 점검해 주세요.";
    if (reason == L"자동 운전 연결 필요") return L"현재는 상태 확인과 운전 정지를 사용할 수 있습니다.";
    if (reason == L"명령 처리 중" || reason == L"현재 공정 종료 대기") return L"처리 완료 후 상태를 확인해 주세요.";
    return L"점검·설정에서 운전 조건을 확인해 주세요.";
}
}

BEGIN_MESSAGE_MAP(CMonitoringDlg, CHmiPage)
    ON_NOTIFY(LVN_ITEMCHANGED,2695,&CMonitoringDlg::OnRecentSelection)
    ON_NOTIFY(LVN_GETINFOTIP,2695,&CMonitoringDlg::OnRecentInfoTip)
    ON_BN_CLICKED(2697,&CMonitoringDlg::OnRecentRefresh)
    ON_BN_CLICKED(2190,&CMonitoringDlg::OnRetryUploads)
    ON_CONTROL_RANGE(BN_CLICKED,2180,2182,&CMonitoringDlg::OnOperatorAction)
    ON_WM_SIZE()
    ON_WM_CTLCOLOR()
    ON_BN_CLICKED(2140, &CMonitoringDlg::OnPreviewCamera)
    ON_BN_CLICKED(2141, &CMonitoringDlg::OnQualityDetails)
    ON_BN_CLICKED(2691, &CMonitoringDlg::OnBrowsePassage)
    ON_BN_CLICKED(2692, &CMonitoringDlg::OnBrowseLatest)
    ON_BN_CLICKED(2698, &CMonitoringDlg::OnShowCurrentInspection)
    ON_EN_CHANGE(2690, &CMonitoringDlg::OnPassageChanged)
END_MESSAGE_MAP()

CMonitoringDlg::CMonitoringDlg(CDataManager& data, CCommandManager& commands, CWnd* parent)
    : CHmiPage(IDD_MONITORING_DLG, data, commands, parent) {}

void CMonitoringDlg::Build()
{
    const auto center = [](CStatic& text) {
        text.ModifyStyle(SS_TYPEMASK, SS_CENTER | SS_CENTERIMAGE | SS_ENDELLIPSIS);
    };
    Panel({0, 0, 1660, 80}, L"공정 진행");
    Text(FlowStatus, L"상태 확인 불가", {111, 8, 680, 30}, 9, Hmi::Ink, true).ModifyStyle(0, SS_CENTERIMAGE);
    m_flow.Create(L"", WS_CHILD | WS_VISIBLE, {14, ProcessRowTop, 1405, ProcessRowBottom}, this, 2150);
    Button(PreviewCamera, L"실시간 카메라 확인", {1430, ProcessRowTop, 1644, ProcessRowBottom}, Hmi::Tone::Blue);
    const int left[] = {0, 558, 1116}, right[] = {546, 1104, 1660};
    const UINT images[] = {TopImage, LeftImage, RightImage};
    const wchar_t* channels[] = {L"TOP", L"LEFT", L"RIGHT"};
    const wchar_t* titles[] = {L"TOP · 상부 검사", L"LEFT · 좌측 검사", L"RIGHT · 우측 검사"};
    for (int i = 0; i < 3; ++i)
    {
        Panel({left[i], 92, right[i], 658}, titles[i]);
        ApiImage(images[i], {left[i] + 1, 134, right[i] - 1, 614}, channels[i]);
        center(Text(CameraStateFirst + i, L"검사 대기", {left[i] + 14, 618, right[i] - 14, 652}, 10, Hmi::Ink, true));
    }
    Panel({0, 670, 820, 884}, L"최근 검사 결과");
    Text(InspectionNote, L"결과 수신 대기", {185, 678, 548, 703}, 9, Hmi::Ink)
        .ModifyStyle(SS_TYPEMASK, SS_RIGHT | SS_CENTERIMAGE | SS_ENDELLIPSIS);
    Button(CurrentInspection,L"현재 검사",{556,676,682,706});
    Button(2697,L"새로고침",{690,676,802,706});
    // Left: the selected product. Right: independent passage search and list.
    const wchar_t* resultLabels[] = {L"검사 ID", L"제품", L"불량 유형", L"누락 핀"};
    const UINT resultValues[] = {InspectionTitle, Product, Detail, MissingPins};
    Text(ResultLabelFirst,L"최종 판정",{16,716,108,744},9,Hmi::Ink,true).ModifyStyle(0,SS_CENTERIMAGE);
    center(Text(FinalResult,L"—",{116,716,390,744},12,Hmi::Ink,true));
    for(int i=0;i<4;++i){
        const int y=748+i*32;
        Text(ResultLabelFirst+1+i,resultLabels[i],{16,y,108,y+28},9,Hmi::Ink).ModifyStyle(0,SS_CENTERIMAGE);
        auto& value=Text(resultValues[i],L"—",{116,y,390,y+28},10,Hmi::Ink,true);
        value.ModifyStyle(SS_TYPEMASK,SS_LEFT|SS_CENTERIMAGE|SS_ENDELLIPSIS|SS_NOTIFY);
    }
    center(Text(PassageLabel,L"회차",{414,716,452,748},9,Hmi::Ink));
    auto& passage=Edit(PassageInput,{458,716,568,748},false,true);
    passage.ModifyStyle(0,ES_NUMBER);passage.SetLimitText(19);
    Button(PassageQuery,L"조회",{578,716,658,748},Hmi::Tone::Blue);
    Button(LatestQuery,L"최신 DB 결과",{668,716,802,748});
    auto& recent=List(2695,{414,758,802,842},{{L"회차",58},{L"제품",100},{L"판정",68},{L"생성 시각(KST)",164}});
    recent.SetExtendedStyle(recent.GetExtendedStyle()|LVS_EX_INFOTIP);
    center(Text(BrowseNotice,L"목록 연결 대기",{414,846,802,874},9,Hmi::Ink));
    if (m_resultTips.Create(this, TTS_ALWAYSTIP | TTS_NOPREFIX))
    {
        m_resultTips.SetMaxTipWidth(560);
        m_resultTips.SetDelayTime(TTDT_AUTOPOP, 12000);
        for (const UINT id : resultValues) m_resultTips.AddTool(Control(id), L"—");
    }
    Panel({832, 670, 1660, 884}, L"품질 현황");
    Text(QualityStatus, L"", {942, 678, 1476, 703}, 9, Hmi::Ink).ModifyStyle(0, SS_CENTERIMAGE);
    Button(QualityDetails, L"품질 알림", {1490, 678, 1644, 707});
    for (int i = 0; i < 3; ++i)
    {
        const int x = 844 + i * 272;
        m_qualityCards[static_cast<size_t>(i)].Create(L"", WS_CHILD | WS_VISIBLE, {x, 730, x + 266, 862}, this, 2151 + i);
    }
    Panel({0, 896, 820, 1044}, L"운전 상태");
    Button(2180,L"운전 준비",{166,902,306,934},Hmi::Tone::Blue);
    Button(2181,L"비움 확인·다음 검사 준비",{314,902,624,934});
    Button(2182,L"오류 복구",{632,902,802,934});
    center(Text(MachineTitle, L"운전 시작 불가", {16, 948, 220, 974}, 11, Hmi::Red, true));
    center(Text(ReadinessReason, L"Arduino 연결 필요", {230, 948, 802, 974}, 10, Hmi::Ink, true));
    center(Text(SideEstimate, L"점검·설정에서 Arduino를 연결해 주세요.", {16, 980, 802, 1002}, 10, Hmi::Ink));
    center(Text(OutputStates, L"", {16, 1008, 802, 1030}, 9, Hmi::Ink));
    center(Text(CountSummary, L"", {16, 1018, 802, 1038}, 9, Hmi::Ink, true));
    Panel({832, 896, 1660, 1044}, L"서버 · 수신 상태");
    Text(2191,L"",{1020,902,1474,932},9,Hmi::Ink).ModifyStyle(0,SS_CENTERIMAGE);
    Button(2190,L"저장 재시도",{1486,902,1644,932});
    const wchar_t* names[] = {L"검사 서버", L"검사 결과", L"검사 이미지"};
    const UINT controls[] = {SaveLocal, SendServer, SaveDatabase};
    for (int i = 0; i < 3; ++i)
    {
        const int x = 848 + i * 268;
        center(Text(2124 + i, names[i], {x, 958, x + 250, 982}, 10, Hmi::Ink));
        center(Text(controls[i], L"대기", {x, 990, x + 250, 1018}, 11, Hmi::Ink, true));
    }
    center(Text(StorageReceipt, L"", {848, 1020, 1644, 1042}, 9, Hmi::Ink));
    const bool recovery=m_data.uploadRetryAvailable;
    if(Control(2190))Control(2190)->ShowWindow(recovery?SW_SHOW:SW_HIDE);
    if(Control(2191))Control(2191)->ShowWindow(recovery?SW_SHOW:SW_HIDE);
    Enable(2190,recovery&&!m_data.uploadRecoveryBusy&&!m_data.storagePending);
    SetText(2191,recovery?(m_data.uploadRecoveryBusy?CString(L"미전송 확인·재시도 중"):m_data.uploadOutboxStatus):CString());
    ArrangeWidgets();
}

void CMonitoringDlg::ArrangeWidgets()
{
    CRect client; GetClientRect(client); if (client.IsRectEmpty()) return;
    const auto scaled = [this](CRect rect) { return MapLayoutRect(rect); };
    const auto place = [&](CWnd* window, const CRect& rect) {
        if (!window || !window->GetSafeHwnd()) return;
        CRect old; window->GetWindowRect(old); ScreenToClient(old);
        if (old != rect) window->MoveWindow(rect, FALSE);
    };
    place(&m_flow, scaled({14, ProcessRowTop, 1405, ProcessRowBottom}));
    if(auto* notice=Control(BrowseNotice))notice->SetWindowPos(&CWnd::wndTop,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    const int left[] = {0, 558, 1116}, right[] = {546, 1104, 1660};
    const UINT images[] = {TopImage, LeftImage, RightImage};
    int commonUnit = (std::numeric_limits<int>::max)();
    for (int i = 0; i < 3; ++i)
    {
        const CRect available = scaled({left[i] + 1, 134, right[i] - 1, 614});
        commonUnit = (std::min)(commonUnit, (std::min)(available.Width() / 4, available.Height() / 3));
    }
    commonUnit = (std::max)(1, commonUnit);
    for (int i = 0; i < 3; ++i)
    {
        const CRect available = scaled({left[i] + 1, 134, right[i] - 1, 614});
        const int width = commonUnit * 4, height = commonUnit * 3;
        const int x = available.left + (available.Width() - width) / 2;
        const int y = available.top + (available.Height() - height) / 2;
        place(Control(images[i]), {x, y, x + width, y + height});
        const int cardX = 844 + i * 272;
        place(&m_qualityCards[static_cast<size_t>(i)], scaled({cardX, 730, cardX + 266, 862}));
    }
    const bool counts = m_data.productionReceived && !m_data.productionScope.IsEmpty();
    const int titleY = counts ? 938 : 948;
    place(Control(MachineTitle), scaled({16, titleY, 220, titleY + 26}));
    place(Control(ReadinessReason), scaled({230, titleY, 802, titleY + 26}));
    place(Control(SideEstimate), scaled({16, counts ? 970 : 980, 802, counts ? 990 : 1002}));
    place(Control(OutputStates), scaled({16, counts ? 994 : 1008, 802, counts ? 1014 : 1030}));
    place(Control(CountSummary), scaled({16, 1018, 802, 1038}));
    CString receipt; if (Control(StorageReceipt)) Control(StorageReceipt)->GetWindowText(receipt);
    for (int i = 0; i < 3; ++i)
    {
        const int x = 848 + i * 268;
        place(Control(2124 + i), scaled({x, receipt.IsEmpty() ? 950 : 940, x + 250, receipt.IsEmpty() ? 978 : 968}));
        place(Control(SaveLocal + i), scaled({x, receipt.IsEmpty() ? 986 : 974, x + 250, receipt.IsEmpty() ? 1028 : 1016}));
    }
}
void CMonitoringDlg::OnSize(UINT type, int cx, int cy) { CHmiPage::OnSize(type, cx, cy); ArrangeWidgets(); }
HBRUSH CMonitoringDlg::OnCtlColor(CDC* dc, CWnd* control, UINT type)
{
    const auto brush = CHmiPage::OnCtlColor(dc, control, type);
    if (type == CTLCOLOR_STATIC && (control->GetDlgCtrlID() == FlowStatus || control->GetDlgCtrlID() == InspectionNote))
    {
        dc->SetBkColor(RGB(248, 250, 252));
        return static_cast<HBRUSH>(m_flowHeaderBackground.GetSafeHandle());
    }
    return brush;
}
void CMonitoringDlg::OnPreviewCamera() { if (GetParent()) GetParent()->PostMessage(WM_APP + 44); }
void CMonitoringDlg::OnQualityDetails() { if (GetParent()) GetParent()->PostMessage(WM_APP + 45); }

bool CMonitoringDlg::PassagePath(const CString& input, CString& path, CString& error)
{
    CString value = input; value.Trim(); path.Empty(); error.Empty();
    if (value.IsEmpty() || value.GetLength() > 19) { error = L"회차 번호를 입력해 주세요."; return false; }
    unsigned long long number = 0;
    for (int i = 0; i < value.GetLength(); ++i)
    {
        if (value[i] < L'0' || value[i] > L'9') { error = L"회차 번호는 양의 정수입니다."; return false; }
        const unsigned digit = value[i] - L'0';
        if (number > (9223372036854775807ULL - digit) / 10) { error = L"회차 번호 범위 초과"; return false; }
        number = number * 10 + digit;
    }
    if (!number) { error = L"회차 번호는 1 이상입니다."; return false; }
    path.Format(L"/api/v1/mfc/inspections/%llu", number); return true;
}

void CMonitoringDlg::OnBrowsePassage()
{
    if (!m_data.apiPolling) { m_historyNotice = L"서버 연결 테스트 필요"; Refresh(); return; }
    CString input, path, error; Control(PassageInput)->GetWindowText(input);
    if (!PassagePath(input, path, error)) { m_historyNotice = error; Refresh(); return; }
    m_requestedInspectionPath = path; m_historyNotice.Empty();
    m_showCurrentInspection=false;
    if (GetParent()) GetParent()->SendMessage(WM_APP + 47);
}
void CMonitoringDlg::OnBrowseLatest()
{
    if (!m_data.apiPolling) return;
    m_requestedInspectionPath = L"/api/v1/mfc/inspections/latest"; m_historyNotice.Empty();
    m_showCurrentInspection=false;
    if (GetParent()) GetParent()->SendMessage(WM_APP + 47,1);
}
void CMonitoringDlg::OnShowCurrentInspection()
{
    // This view switch does not inspect, upload, clear, or send a device command.
    m_showCurrentInspection=true;m_historyNotice.Empty();Refresh();
}
void CMonitoringDlg::OnPassageChanged()
{
    m_historyNotice.Empty();
    if (Control(PassageQuery)) Refresh();
}

BOOL CMonitoringDlg::PreTranslateMessage(MSG* message)
{
    if (m_resultTips.GetSafeHwnd()) m_resultTips.RelayEvent(message);
    return CHmiPage::PreTranslateMessage(message);
}

void CMonitoringDlg::SetResultValue(UINT id, const CString& value)
{
    CString previous; Control(id)->GetWindowText(previous);
    if (previous == value) return;
    SetText(id, value);
    if (m_resultTips.GetSafeHwnd()) m_resultTips.UpdateTipText(value, Control(id));
}

void CMonitoringDlg::Refresh()
{
    if (!Control(TopImage)) return;
    const auto& current = m_data.currentInspection;
    // 새 유효 회차가 시작되면 과거 DB 조회를 끝내고 검사 중 상태부터 표시한다.
    // 같은 회차의 TOP/SIDE 결과나 HTTP 응답 갱신만으로 수동 선택을 빼앗지 않는다.
    if(current.hasContext && !current.stale &&
       (!m_seenCurrentPassage.valid || m_seenCurrentPassage.connection!=current.context.connection ||
        m_seenCurrentPassage.session!=current.context.session || m_seenCurrentPassage.passage!=current.context.passage)) {
        m_seenCurrentPassage=current.context;m_seenCurrentPassage.valid=true;
        m_showCurrentInspection=true;m_historyNotice.Empty();
    }
    const bool local = m_showCurrentInspection&&current.hasContext;
    const auto snapshot = local ? current.inspection : m_data.apiInspection;
    const bool stale = local ? current.stale : m_data.apiInspectionStale;
    m_flow.SetState(m_data.machine); SetText(FlowStatus, m_flow.StateText());
    const UINT images[] = {TopImage, LeftImage, RightImage};
    bool waiting = !snapshot, failedImage = false, anyImage = false, applicable = false;
    CString failedChannel;
    for (size_t i = 0; i < 3; ++i)
    {
        const ApiCameraResult* camera = snapshot ? &snapshot->cameras[i] : nullptr;
        auto* image = static_cast<CHmiApiImage*>(Control(images[i]));
        image->SetInspection(snapshot.get(), camera, local ? static_cast<std::uint64_t>(current.context.request) : m_data.apiInspectionSequence, stale);
        CString state = camera ? ApiCameraStatusLabel(camera->status) : CString(L"검사 대기");
        if (camera && !camera->missingPins.empty()) state += L" · 누락 핀 " + PinNumbers(camera->missingPins);
        if (stale && camera) state = L"마지막 결과 · " + state;
        if (snapshot && snapshot->dataSource == L"DEMO") state = L"시험 · " + state;
        SetText(CameraStateFirst + static_cast<UINT>(i), state);
        SetTone(CameraStateFirst + static_cast<UINT>(i), stale || !camera ? Hmi::Tone::Red : camera->status == L"PASS" ? Hmi::Tone::Green : camera->status == L"DEFECT" || camera->status == L"ERROR" ? Hmi::Tone::Red : camera->status == L"NOT_REQUIRED" ? Hmi::Tone::Neutral : Hmi::Tone::Red);
        if (!camera || camera->status == L"NOT_REQUIRED") continue;
        applicable = true;
        if (camera->status == L"PENDING" || camera->imageState == L"WAITING") waiting = true;
        if (image->HasLoadedImage()) anyImage = true;
        if (!image->DecodeError().IsEmpty() || camera->imageState == L"ERROR" || camera->imageState == L"MISSING")
        {
            failedImage = true; if (!failedChannel.IsEmpty()) failedChannel += L"/"; failedChannel += camera->role;
        }
    }
    SetText(FinalResult, snapshot ? ApiJudgmentLabel(*snapshot) : CString(L"—"));
    SetTone(FinalResult, !snapshot || stale ? Hmi::Tone::Amber : snapshot->executionStatus == L"FAULT" || snapshot->finalJudgment == L"DEFECT" ? Hmi::Tone::Red : snapshot->finalJudgment == L"PASS" ? Hmi::Tone::Green : Hmi::Tone::Amber);
    SetResultValue(InspectionTitle, snapshot ? snapshot->inspectionId : CString(L"—"));
    SetResultValue(Product, snapshot ? snapshot->componentType == L"UNKNOWN" ? CString(L"보류") : snapshot->componentType == L"CAMERA_MODULE" ? CString(L"카메라 모듈") : snapshot->componentType : CString(L"—"));
    SetResultValue(Detail, snapshot ? BundleDefects(*snapshot) : CString(L"—"));
    SetResultValue(MissingPins, snapshot ? BundlePins(*snapshot) : CString(L"—"));
    CString source = !snapshot ? CString(L"결과 수신 대기") : snapshot->dataSource == L"DEMO" ? CString(L"시험 결과") : CString(L"최근 검사 기록");
    if (snapshot && snapshot->dataSource == L"DATABASE" && m_data.apiResultPath != L"/api/v1/mfc/inspections/latest") source = L"조회한 검사 기록";
    if (snapshot && stale) source = m_data.apiConnected ? L"최신 확인 불가 · 마지막 결과" : L"연결 끊김 · 마지막 결과";
    if (m_data.apiResultState == L"EMPTY") source = snapshot ? L"검사 기록 없음 · 마지막 결과" : L"검사 기록 없음";
    if (m_data.apiResultState == L"STOPPED") source = snapshot ? L"조회 중지 · 마지막 결과" : L"조회 중지";
    const CString latestPath = L"/api/v1/mfc/inspections/latest";
    const bool historical = m_data.recentMode?!m_data.recentLatest:m_data.apiResultPath != latestPath;
    if (historical)
    {
        CString passage = m_data.apiResultPath.Mid(CString(L"/api/v1/mfc/inspections/").GetLength());
        source = L"과거 기록 · 회차 " + passage + (snapshot && !stale ? CString() : L" · " + source);
    }
    if(m_data.recentMode&&m_data.recentLatest&&snapshot){CString id;id.Format(L"%lld",static_cast<long long>(m_data.recentSelectedPassage));source=(m_data.recentFailed||stale?CString(L"마지막 조회 기록 · 회차 "):CString(L"최신 실제 검사 · 회차 "))+id;}
    if(local) source=(current.stale?CString(L"이전 현재 검사 · "):CString(L"현재 검사 · "))+current.stateText;
    SetText(InspectionNote, source);
    RefreshRecentList();
    CString browseNotice=m_historyNotice.IsEmpty()?m_data.recentListStatus:m_historyNotice;
    if(local)browseNotice=L"DB 목록 별도 조회 · "+browseNotice;
    else if(current.hasContext)browseNotice=L"DB 기록 표시 중 · 현재 검사는 위 버튼에서 확인";
    SetText(BrowseNotice,browseNotice);
    SetTone(BrowseNotice,m_data.recentFailed?Hmi::Tone::Red:Hmi::Tone::Neutral);
    Enable(2697,m_data.apiPolling&&!m_data.recentBusy);
    CString entry, path, pathError; Control(PassageInput)->GetWindowText(entry);
    Enable(PassageQuery, m_data.apiPolling && PassagePath(entry, path, pathError));
    Enable(LatestQuery,m_data.apiPolling&&(local||historical||m_data.recentFailed));
    Enable(CurrentInspection,current.hasContext&&!local);
    const auto& cards = m_data.quality.Cards();
    for (size_t i = 0; i < cards.size(); ++i)
    {
        m_qualityCards[i].SetCard(cards[i]);
    }
    SetText(QualityStatus, m_data.quality.AlertsFresh() ?
        m_data.quality.SummaryStatusText() : m_data.quality.StatusText());
    SetTone(QualityStatus, m_data.quality.AlertsFresh() && m_data.quality.SummaryFresh() ? Hmi::Tone::Neutral : Hmi::Tone::Red);
    static_cast<CHmiButton*>(Control(QualityDetails))->SetNotificationCount(
        m_data.quality.UnreadCount(), m_data.quality.CountAtLimit());
    const auto& machine = m_data.machine;
    const bool known = machine.connected && machine.fresh;
    const CString blocked = m_data.StartBlockedReason(m_commands.IsPending());
    const CString reason = ShortBlockedReason(m_data, blocked);
    const bool fault = known && (machine.faultCode || machine.state == L"FAULT");
    const bool continuous = known && !machine.stopRequested && machine.continuousEnabled;
    const bool runFresh = continuous && m_data.ContinuousRunFresh(GetTickCount64());
    const bool running = known && !machine.stopRequested && (machine.state == L"RUNNING" || m_flow.ActiveStep() > 0);
    CString runNotice=!runFresh?L"MCU 연속 운전 상태 확인 중 · 투입 대기":machine.inputAllowed?
        L"투입 가능 · 메인 운전 중 · 다음 제품 1개를 넣어 주세요":
        machine.continuousPhase==L"AUX_FINISH_WAIT"?L"보조 배출 중 · 메인 운전 유지 · 다음 투입 대기":
        machine.continuousPhase==L"SENSOR_CLEAR_WAIT"?L"회차 마무리 중 · 센서 미감지 확인 후 다음 투입 자동 허용":
        L"제품 검사·배출 중 · 다음 투입 대기";
    SetText(MachineTitle, fault ? L"설비 오류" : continuous ? runFresh&&machine.inputAllowed?L"연속 운전 · 투입 가능":L"연속 운전 · 투입 대기" : running ? L"공정 진행 중" : m_flow.ActiveStep() == 0 ? L"투입 대기" : blocked.IsEmpty() ? L"운전 준비 완료" : L"운전 시작 불가");
    SetTone(MachineTitle, fault ? Hmi::Tone::Red : continuous||running||blocked.IsEmpty() ? Hmi::Tone::Green : Hmi::Tone::Red);
    SetText(ReadinessReason, continuous&&!fault ? runNotice : running && !fault ? m_flow.StateText() : reason);
    SetTone(ReadinessReason, !fault && (continuous||running||blocked.IsEmpty()) ? Hmi::Tone::Green : Hmi::Tone::Red);
    SetText(SideEstimate, continuous&&!fault?L"운전 정지 전까지 자동 반복 · 검사·정상 배출 때는 메인 정지":!blocked.IsEmpty()?blocked:m_commands.OperatorNotice());
    SetText(OutputStates, L"메인 출력 " + Output(machine.mainConveyor, known, false) + L"    보조 출력 " + Output(machine.subConveyor, known, true) +
        L"    TOP " + (!known || !machine.topIrKnown ? CString(L"확인 불가") : machine.topIr ? CString(L"감지") : CString(L"미감지")) +
        L"    SIDE " + (!known || !machine.sideIrKnown ? CString(L"확인 불가") : machine.sideIr ? CString(L"감지") : CString(L"미감지")));
    Enable(2180,m_commands.CanBeginOperatorAction(CCommandManager::OperatorAction::Prepare));
    Enable(2181,m_commands.CanBeginOperatorAction(CCommandManager::OperatorAction::NextInspection));
    Enable(2182,m_commands.CanBeginOperatorAction(CCommandManager::OperatorAction::Recover));
    Control(2181)->ShowWindow(machine.continuousSupported?SW_HIDE:SW_SHOW);
    Control(2182)->ShowWindow(machine.continuousSupported?SW_HIDE:SW_SHOW);
    const bool showProduction = m_data.productionReceived && !m_data.productionScope.IsEmpty();
    Control(CountSummary)->ShowWindow(showProduction ? SW_SHOW : SW_HIDE);
    if (showProduction)
    {
        CString counts; counts.Format(L"%s    검사 %d   정상 %d   불량 %d   보류 %d", m_data.productionScope.GetString(), m_data.production.total, m_data.production.pass, m_data.production.defect, m_data.production.hold);
        SetText(CountSummary, counts);
    }
    const CString server = m_data.apiResultState == L"STOPPED" ? L"조회 중지" : m_data.apiConnected ? L"서버 연결됨" :
        m_data.apiResultState == L"ERROR" ? m_data.apiEverConnected ? L"연결 끊김" : L"연결 실패" :
        m_data.apiEverConnected ? L"연결 끊김" : m_data.apiPolling ? L"연결 확인 중" : L"미연결";
    CString result = L"수신 대기";
    if (m_data.apiResultState == L"RECEIVED") result = stale ? L"마지막 결과" : L"결과 수신";
    else if (m_data.apiResultState == L"EMPTY") result = L"검사 기록 없음";
    else if (m_data.apiResultState == L"ERROR") result = m_data.apiConnected ? L"조회 실패" : m_data.apiEverConnected ? L"연결 끊김" : L"연결 실패";
    else if (m_data.apiResultState == L"STOPPED") result = L"조회 중지";
    const CString imageState = failedImage ? L"수신 실패 · " + failedChannel : stale && anyImage ? CString(L"마지막 이미지") : waiting ? CString(L"수신 대기") : anyImage ? CString(L"수신 완료") : !applicable ? CString(L"해당 없음") : CString(L"이미지 없음");
    SetText(2124,L"검사 서버");SetText(2125,L"검사 결과");SetText(2126,L"검사 이미지");
    SetText(SaveLocal, server); SetText(SendServer, result); SetText(SaveDatabase, imageState);
    SetTone(SaveLocal, m_data.apiConnected ? Hmi::Tone::Green : Hmi::Tone::Red);
    SetTone(SendServer, m_data.apiResultState == L"ERROR" ? Hmi::Tone::Red : m_data.apiResultState == L"RECEIVED" && !stale ? Hmi::Tone::Green : Hmi::Tone::Red);
    SetTone(SaveDatabase, failedImage ? Hmi::Tone::Red : anyImage && !stale && !waiting ? Hmi::Tone::Green : !applicable && snapshot ? Hmi::Tone::Neutral : Hmi::Tone::Red);
    CString detail;
    if (m_data.apiResultState == L"ERROR") detail = L"검사 결과 조회 실패 · " + ShortReadReason(m_data);
    else if (!m_data.apiLastResultAt.IsEmpty()) detail = L"최근 수신  " + m_data.apiLastResultAt;
    SetText(StorageReceipt, detail);
    if(local && m_data.pcInspectionOwner){
        SetText(2124,L"PC 검사 이미지");SetText(2125,L"검사 업로드");SetText(2126,L"DB 저장 응답");
        SetText(SaveLocal,anyImage?L"검사 이미지 수신":L"검사 대기");
        SetText(SendServer,m_data.storagePending?L"전송 처리 중":L"전송 상태 확인");
        SetText(SaveDatabase,m_data.liveStorageText);
        CString trace;trace.Format(L"서버 작업 %d · 저장 응답 대기",current.serverWorkOrderId);
        for(const auto& saved:m_data.workStorage)if(current.inspection&&saved.inspectionId==current.inspection->inspectionId)
            trace.Format(L"서버 작업 %d → DB 회차 %s",saved.workId,saved.dbPassageId.IsEmpty()?L"미저장":saved.dbPassageId.GetString());
        SetText(StorageReceipt,trace);
        // An API query success is never evidence that this current product was saved.
        SetTone(SaveLocal,anyImage?Hmi::Tone::Green:Hmi::Tone::Red);
        SetTone(SendServer,Hmi::Tone::Neutral);SetTone(SaveDatabase,Hmi::Tone::Neutral);
    }
    const bool recovery=m_data.uploadRetryAvailable;
    if(Control(2190))Control(2190)->ShowWindow(recovery?SW_SHOW:SW_HIDE);
    if(Control(2191))Control(2191)->ShowWindow(recovery?SW_SHOW:SW_HIDE);
    Enable(2190,recovery&&!m_data.uploadRecoveryBusy&&!m_data.storagePending);
    SetText(2191,recovery?(m_data.uploadRecoveryBusy?CString(L"미전송 확인·재시도 중"):m_data.uploadOutboxStatus):CString());
    ArrangeWidgets();
}

void CMonitoringDlg::OnOperatorAction(UINT id){if(GetParent())GetParent()->SendMessage(WM_APP+46,id-2180+2491);}

CRect CMonitoringDlg::MapLayoutRect(CRect rect) const
{
    auto result=CHmiPage::MapLayoutRect(rect);
    const auto header=CHmiPage::MapLayoutRect({0,92,546,130});
    const auto oldEnd=CHmiPage::MapLayoutRect({0,658,0,658});
    const int unit=(std::max)(1,static_cast<int>(header.Width()-2)/4);
    const int imageBottom=header.bottom+unit*3;
    const int statusTop=imageBottom+4, statusBottom=statusTop+34;
    const int newEnd=statusBottom+6;
    const int reduction=(std::max)(0,static_cast<int>(oldEnd.top)-newEnd);
    const auto y=[&](int logical,int native){
        if(logical==134)return static_cast<int>(header.bottom);
        if(logical==614)return imageBottom;
        if(logical==618)return statusTop;
        if(logical==652)return statusBottom;
        if(logical>=658)return native-reduction;
        return native;
    };
    result.top=y(rect.top,result.top);result.bottom=y(rect.bottom,result.bottom);
    return result;
}

void CMonitoringDlg::OnRetryUploads(){
    if(!m_data.uploadRetryAvailable||m_data.uploadRecoveryBusy||m_data.storagePending)return;
    m_data.uploadRetryRequested=true;SetText(2191,L"재시도 요청");
}

void CMonitoringDlg::RefreshRecentList(){
    auto* list=static_cast<CListCtrl*>(Control(2695));if(!list)return;
    m_updatingRecent=true;
    if(m_recentRenderedRevision!=m_data.recentRevision){
        const int top=list->GetTopIndex();list->SetRedraw(FALSE);list->DeleteAllItems();
        if(m_data.recentInspections)for(const auto& item:m_data.recentInspections->items){
            CString number;number.Format(L"%lld",static_cast<long long>(item.passage));const int row=list->InsertItem(list->GetItemCount(),number);
            list->SetItemData(row,static_cast<DWORD_PTR>(item.passage));list->SetItemText(row,1,item.component==L"UNKNOWN"?L"보류":item.component==L"CAMERA_MODULE"?L"카메라 모듈":L"MCP3008");
            list->SetItemText(row,2,item.judgment==L"PASS"?L"정상":item.judgment==L"DEFECT"?L"불량":item.judgment==L"HOLD"?L"보류":L"미확정");
            list->SetItemText(row,3,item.createdKst.Mid(5,11));
        }
        if(list->GetItemCount())list->EnsureVisible((std::min)(top,list->GetItemCount()-1),FALSE);
        list->SetRedraw(TRUE);list->Invalidate(FALSE);m_recentRenderedRevision=m_data.recentRevision;
    }
    for(int i=0;i<list->GetItemCount();++i){const bool selected=static_cast<std::int64_t>(list->GetItemData(i))==m_data.recentSelectedPassage;
        const UINT want=selected?LVIS_SELECTED:0;if((list->GetItemState(i,LVIS_SELECTED))!=want)list->SetItemState(i,want,LVIS_SELECTED);
    }
    list->EnableWindow(m_data.apiPolling&&list->GetItemCount()>0);m_updatingRecent=false;
}
void CMonitoringDlg::OnRecentSelection(NMHDR* header,LRESULT* result){
    *result=0;if(m_updatingRecent||!m_data.apiPolling)return;
    const auto* change=reinterpret_cast<NMLISTVIEW*>(header);
    if(!(change->uChanged&LVIF_STATE)||!(change->uNewState&LVIS_SELECTED)||(change->uOldState&LVIS_SELECTED)||change->iItem<0)return;
    auto* list=static_cast<CListCtrl*>(Control(2695));CString number;number.Format(L"%llu",static_cast<unsigned long long>(list->GetItemData(change->iItem)));
    Control(PassageInput)->SetWindowText(number);OnBrowsePassage();
}
void CMonitoringDlg::OnRecentRefresh(){if(GetParent())GetParent()->SendMessage(WM_APP+49);}
void CMonitoringDlg::OnRecentInfoTip(NMHDR* header,LRESULT* result){
    *result=0;auto* tip=reinterpret_cast<NMLVGETINFOTIP*>(header);
    if(!m_data.recentInspections||tip->iItem<0||static_cast<size_t>(tip->iItem)>=m_data.recentInspections->items.size())return;
    const auto& item=m_data.recentInspections->items[tip->iItem];const CString text=item.inspectionId+L" · "+item.createdKst+L" KST";
    wcsncpy_s(tip->pszText,tip->cchTextMax,text.GetString(),_TRUNCATE);
}
