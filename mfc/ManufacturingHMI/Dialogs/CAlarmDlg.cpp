#include "pch.h"
#include "CAlarmDlg.h"

BEGIN_MESSAGE_MAP(CAlarmDlg, CDialogEx)
    ON_BN_CLICKED(Acknowledge, &CAlarmDlg::OnAcknowledge)
    ON_BN_CLICKED(Record, &CAlarmDlg::OnRecord)
    ON_BN_CLICKED(Close, &CAlarmDlg::OnCloseButton)
    ON_NOTIFY(LVN_ITEMCHANGED, Alerts, &CAlarmDlg::OnSelection)
    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_WM_CLOSE()
END_MESSAGE_MAP()

CAlarmDlg::CAlarmDlg(CDataManager& data, CWnd* parent)
    : CDialogEx(IDD, parent), m_data(data), m_owner(parent) {}

void CAlarmDlg::Open(bool activate)
{
    if (!GetSafeHwnd() && !Create(IDD, m_owner)) return;
    Refresh();
    if (activate) { CenterWindow(m_owner); ShowWindow(SW_SHOW); SetForegroundWindow(); }
}

BOOL CAlarmDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    m_list.SubclassDlgItem(Alerts, this);
    m_list.SetExtendedStyle(m_list.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    const wchar_t* columns[] = {L"알림 ID", L"발생 시각", L"불량 종류", L"서버 상태", L"로컬 확인"};
    const int widths[] = {145, 170, 180, 130, 160};
    for (int index = 0; index < 5; ++index)
        m_list.InsertColumn(index, columns[index], LVCFMT_LEFT, widths[index]);
    static_cast<CEdit*>(GetDlgItem(Note))->SetLimitText(1000);
    Refresh(); SetTimer(1, 500, nullptr);
    return TRUE;
}

bool CAlarmDlg::SourceAvailable() const
{
    return m_data.qualityReceived && m_data.apiConnected && !m_data.apiInspectionStale;
}

const QualityAlert* CAlarmDlg::Selected() const
{
    if (m_selectedId.IsEmpty()) return nullptr;
    for (const auto& alert : m_data.alerts)
        if (alert.id == m_selectedId && alert.createdAt == m_selectedCreatedAt
            && alert.inspectionId == m_selectedInspection) return &alert;
    return nullptr;
}

void CAlarmDlg::Refresh()
{
    if (!GetSafeHwnd() || !m_list.GetSafeHwnd()) return;
    const auto& machine = m_data.machine;
    const bool known = machine.connected && machine.fresh;
    const bool fault = machine.state == L"FAULT" || machine.reportedMcuState == L"FAULT"
        || machine.faultCode != 0;
    CString faultText = L"현재 설비 FAULT: 상태 확인 불가 · 최신 MCU 보고 필요";
    CString codeText = L"오류 코드: 확인 불가";
    if (known)
    {
        if (fault)
        {
            faultText = L"현재 설비 FAULT: 발생 보고";
            if (!machine.faultMessage.IsEmpty()) faultText += L" · " + machine.faultMessage;
            if (machine.faultCode != 0) codeText.Format(L"오류 코드: %d", machine.faultCode);
            else codeText = L"오류 코드: 미제공 · MCU 상태 FAULT";
        }
        else
        {
            faultText = L"현재 MCU 보고: " + machine.reportedMcuState
                + L" · FAULT 발생 보고 없음";
            codeText = L"오류 코드: 발생 보고 없음 · 물리 안전 확인과 별개";
        }
    }
    if (m_data.simulation) faultText = L"[시연] " + faultText;
    SetDlgItemText(Fault, faultText); SetDlgItemText(Code, codeText);
    CString availability;
    if (m_data.simulation) availability = L"[시연 데이터] 실제 품질 알림이 아니므로 확인·조치 기록을 제한합니다.";
    else if (!m_data.qualityReceived) availability = L"품질 알림: 미수신 · 품질 알림 조회/API 규약 연결 필요";
    else if (!SourceAvailable()) availability = L"품질 알림: 마지막 수신 정보 · 최신 확인 불가 / 로컬 기록 제한";
    else if (m_data.alerts.empty()) availability = L"품질 알림: 수신한 목록 없음";
    else availability = L"수신한 품질 알림 · 로컬 확인은 서버 상태·문제 해결·설비 정지와 별개입니다.";
    SetDlgItemText(Availability, availability);
    m_rebuilding = true;
    m_list.SetRedraw(FALSE); m_list.DeleteAllItems();
    int selected = -1;
    if (m_data.qualityReceived)
    {
        for (size_t index = 0; index < m_data.alerts.size() && index < 200; ++index)
        {
            const auto& alert = m_data.alerts[index];
            const int row = m_list.InsertItem(static_cast<int>(index), alert.id);
            m_list.SetItemText(row, 1, alert.createdAt);
            m_list.SetItemText(row, 2, alert.defectType);
            m_list.SetItemText(row, 3, alert.status.IsEmpty() ? L"미수신" : alert.status);
            const auto* local = m_data.operations.AlertRecord(alert);
            m_list.SetItemText(row, 4, local && !local->acknowledgedAt.IsEmpty()
                ? local->acknowledgedAt : CString(L"미확인"));
            m_list.SetItemData(row, static_cast<DWORD_PTR>(index));
            if (alert.id == m_selectedId && alert.createdAt == m_selectedCreatedAt
                && alert.inspectionId == m_selectedInspection) selected = row;
        }
    }
    if (selected >= 0) m_list.SetItemState(selected, LVIS_SELECTED, LVIS_SELECTED);
    else { m_selectedId.Empty(); m_selectedCreatedAt.Empty(); m_selectedInspection.Empty(); }
    m_list.SetRedraw(TRUE); m_list.Invalidate();
    m_rebuilding = false;
    RefreshSelection();
}

void CAlarmDlg::RefreshSelection()
{
    const auto* alert = Selected();
    CString detail = L"품질 알림을 선택해 주세요.\r\n로컬 기록은 프로그램 종료 시 사라지며 서버 저장·해결 상태를 바꾸지 않습니다.";
    bool allowed = SourceAvailable() && !m_data.simulation && alert;
    if (alert)
    {
        CString lower(alert->id); lower.MakeLower();
        allowed = allowed && lower.Find(L"demo") < 0 && !alert->createdAt.IsEmpty();
        detail.Format(L"검사 ID: %s  /  제품: %s  /  서버 상태: %s\r\n관련 공정: %s",
            alert->inspectionId.IsEmpty() ? L"미제공" : alert->inspectionId.GetString(),
            alert->productType.GetString(), alert->status.GetString(), alert->relatedProcess.GetString());
        const auto* local = m_data.operations.AlertRecord(*alert);
        if (local)
        {
            detail += L"\r\n로컬 확인: " + (local->acknowledgedAt.IsEmpty()
                ? CString(L"미확인") : local->acknowledgedAt);
            if (!local->actions.empty())
                detail += L"\r\n최근 로컬 조치: " + local->actions.back().at + L"  " + local->actions.back().note;
        }
        if (!alert->note.IsEmpty()) detail += L"\r\n서버 메모: " + alert->note;
    }
    SetDlgItemText(Detail, detail);
    GetDlgItem(Acknowledge)->EnableWindow(allowed);
    GetDlgItem(Note)->EnableWindow(allowed); GetDlgItem(Record)->EnableWindow(allowed);
    SetDlgItemText(Reason, m_feedback.IsEmpty()
        ? L"확인·조치는 이 PC의 세션 기록입니다. FAULT 해제·서버 확인·품질 알림 해결은 연결되지 않았습니다."
        : m_feedback);
}

void CAlarmDlg::OnSelection(NMHDR* header, LRESULT* result)
{
    *result = 0;
    if (m_rebuilding) return;
    const auto* change = reinterpret_cast<NMLISTVIEW*>(header);
    if (!(change->uChanged & LVIF_STATE)) return;
    const int row = m_list.GetNextItem(-1, LVNI_SELECTED);
    if (row < 0) return;
    const size_t index = static_cast<size_t>(m_list.GetItemData(row));
    if (index >= m_data.alerts.size()) return;
    const auto& alert = m_data.alerts[index];
    const bool changed = m_selectedId != alert.id || m_selectedCreatedAt != alert.createdAt
        || m_selectedInspection != alert.inspectionId;
    m_selectedId = alert.id; m_selectedCreatedAt = alert.createdAt;
    m_selectedInspection = alert.inspectionId;
    if (changed) { SetDlgItemText(Note, L""); m_feedback.Empty(); }
    RefreshSelection();
}

void CAlarmDlg::OnAcknowledge()
{
    const auto* alert = Selected();
    if (!alert) { m_feedback = L"품질 알림을 선택해 주세요."; RefreshSelection(); return; }
    if (m_data.operations.AcknowledgeAlert(*alert, SourceAvailable(), m_data.simulation, m_feedback))
        m_data.Log(L"[로컬 확인] 품질 알림 " + alert->id + L" · 해결/FAULT 해제 없음");
    Refresh();
}
void CAlarmDlg::OnRecord()
{
    const auto* alert = Selected();
    if (!alert) { m_feedback = L"품질 알림을 선택해 주세요."; RefreshSelection(); return; }
    CString note; GetDlgItemText(Note, note);
    if (m_data.operations.RecordAlertAction(*alert, SourceAvailable(), m_data.simulation, note, m_feedback))
    {
        SetDlgItemText(Note, L"");
        m_data.Log(L"[로컬 조치 메모] 품질 알림 " + alert->id + L" · 서버 저장 없음");
    }
    Refresh();
}
void CAlarmDlg::OnTimer(UINT_PTR id) { if (id == 1 && IsWindowVisible()) Refresh(); CDialogEx::OnTimer(id); }
void CAlarmDlg::OnDestroy() { KillTimer(1); CDialogEx::OnDestroy(); }
void CAlarmDlg::OnCancel() { ShowWindow(SW_HIDE); }
void CAlarmDlg::OnCloseButton() { OnCancel(); }
void CAlarmDlg::OnClose() { OnCancel(); }
