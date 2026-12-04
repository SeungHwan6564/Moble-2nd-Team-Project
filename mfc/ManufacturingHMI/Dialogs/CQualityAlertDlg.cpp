#include "pch.h"
#include "CQualityAlertDlg.h"
#include <algorithm>
#include <utility>

namespace {
CString LevelLabel(QualityLevel level)
{
    switch(level) {
    case QualityLevel::Caution:return L"주의";
    case QualityLevel::InspectionRequested:return L"점검 요청";
    case QualityLevel::Normal:return L"정상";
    case QualityLevel::Collecting:return L"수집 중";
    default:return L"수신 대기";
    }
}
CString ItemLabel(const QualityNotice& notice)
{
    const CString component = notice.componentType == L"CAMERA_MODULE" ? CString(L"카메라 모듈") : notice.componentType;
    return component.IsEmpty() ? notice.label : component + L" · " + notice.label;
}
CString ProcessLabel(const QualityNotice& notice)
{
    return notice.processName.IsEmpty() ? CString(L"미지정") : notice.processName;
}
void SetCell(CListCtrl& list, int row, int column, const CString& text)
{
    if (list.GetItemText(row, column) != text) list.SetItemText(row, column, text);
}
void SetDialogText(CWnd& dialog, int id, const CString& text)
{
    CString previous;dialog.GetDlgItemText(id,previous);
    if(previous!=text)dialog.SetDlgItemText(id,text);
}
}
BEGIN_MESSAGE_MAP(CQualityAlertDlg,CDialogEx)
    ON_WM_CLOSE()
    ON_WM_ERASEBKGND()
    ON_WM_CTLCOLOR()
    ON_MESSAGE(WM_PRINTCLIENT,&CQualityAlertDlg::OnPrintClient)
    ON_BN_CLICKED(IDC_QUALITY_ACK,&CQualityAlertDlg::OnAcknowledge)
    ON_BN_CLICKED(IDC_QUALITY_CLOSE,&CQualityAlertDlg::OnCancel)
    ON_NOTIFY(LVN_ITEMCHANGED,IDC_QUALITY_LIST,&CQualityAlertDlg::OnSelection)
END_MESSAGE_MAP()
CQualityAlertDlg::CQualityAlertDlg(CQualityMonitor& quality,CWnd* owner)
    : CDialogEx(IDD_QUALITY_ALERT_DLG,owner),m_quality(quality),m_owner(owner) {}
BOOL CQualityAlertDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    m_list.SubclassDlgItem(IDC_QUALITY_LIST,this);
    m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
    const wchar_t* columns[]={L"품종·불량 유형",L"점검 대상 공정",L"발생 시간 (한국)",L"알림 수준"};
    CRect listRect; m_list.GetClientRect(listRect);
    const int width = (std::max)(listRect.Width() - GetSystemMetrics(SM_CXVSCROLL) - 4, 400);
    const int widths[]={width*34/100,width*23/100,width*27/100,width-width*34/100-width*23/100-width*27/100};
    for(int i=0;i<4;++i)m_list.InsertColumn(i,columns[i],LVCFMT_LEFT,widths[i]);
    Refresh();return TRUE;
}
void CQualityAlertDlg::Open(bool activate)
{
    if(!GetSafeHwnd() && !Create(IDD_QUALITY_ALERT_DLG,m_owner))return;
    Refresh();
    if(activate) {CenterWindow(m_owner);ShowWindow(SW_SHOW);SetForegroundWindow();}
}
void CQualityAlertDlg::ShowNotice(const QualityNotice& notice,bool activate)
{
    m_selected=notice.id;
    Open(activate);
    if(m_list.GetSafeHwnd()) {
        const int row=m_list.GetNextItem(-1,LVNI_SELECTED);
        if(row>=0)m_list.EnsureVisible(row,FALSE);
    }
}
void CQualityAlertDlg::SetAcknowledgeHandler(std::function<bool(const CString&)> handler)
{
    m_acknowledge=std::move(handler);
    Refresh();
}
void CQualityAlertDlg::Refresh()
{
    if(!GetSafeHwnd() || !m_list.GetSafeHwnd())return;
    const auto& records=m_quality.Records();
    std::vector<CString> ids;
    for(const auto& notice:records) ids.push_back(notice.id);
    const bool changed=ids!=m_rowIds;
    m_rebuilding=true;
    if(changed) {
        m_list.SetRedraw(FALSE);m_list.DeleteAllItems();m_rowIds=ids;
        for(size_t i=0;i<ids.size();++i)m_list.InsertItem(static_cast<int>(i),L"");
    }
    int row=0,selection=-1;
    for(const auto& notice:records) {
        SetCell(m_list,row,0,ItemLabel(notice));
        SetCell(m_list,row,1,ProcessLabel(notice));
        SetCell(m_list,row,2,notice.occurredKst);
        SetCell(m_list,row,3,LevelLabel(notice.level));
        if(notice.id==m_selected)selection=row;
        ++row;
    }
    if(selection<0 && !m_rowIds.empty()) {selection=0;m_selected=m_rowIds.front();}
    if(selection<0)m_selected.Empty();
    if(selection>=0 && (m_list.GetItemState(selection,LVIS_SELECTED)&LVIS_SELECTED)==0)
        m_list.SetItemState(selection,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
    if(changed) {m_list.SetRedraw(TRUE);m_list.Invalidate(FALSE);}
    m_rebuilding=false;
    const auto* chosen=m_selected.IsEmpty()?nullptr:m_quality.Find(m_selected);
    CString title=m_quality.StatusText(),detail;
    if(m_quality.AlertsFresh())title=L"품질 알림 · "+title;
    if(chosen) {
        detail=ItemLabel(*chosen)+L" · "+LevelLabel(chosen->level)
            +L"\r\n공정: "+ProcessLabel(*chosen)+L"    발생: "+chosen->occurredKst;
        if(!chosen->message.IsEmpty())detail+=L"\r\n"+chosen->message;
        if(!chosen->checkGuide.IsEmpty())detail+=L"\r\n점검 안내: "+chosen->checkGuide;
        const CString error=m_quality.AckError(chosen->id);
        if(m_quality.AckPending(chosen->id))detail+=L"\r\n서버에 알림 확인 요청 중";
        else if(!error.IsEmpty())detail+=L"\r\n확인 실패: "+error;
    } else detail=m_quality.AlertsFresh()?CString(L"미확인 품질 알림이 없습니다."):m_quality.StatusText();
    SetDialogText(*this,IDC_QUALITY_TITLE,title);SetDialogText(*this,IDC_QUALITY_DETAIL,detail);
    const bool pending=chosen && m_quality.AckPending(chosen->id);
    SetDialogText(*this,IDC_QUALITY_ACK,pending?L"확인 중":L"알림 확인");
    GetDlgItem(IDC_QUALITY_ACK)->EnableWindow(chosen && chosen->status==L"OPEN" &&
        m_quality.AlertsFresh() && !pending && static_cast<bool>(m_acknowledge));
}
void CQualityAlertDlg::OnSelection(NMHDR* header,LRESULT* result)
{
    *result=0;if(m_rebuilding)return;
    const auto* change=reinterpret_cast<NMLISTVIEW*>(header);
    if(!(change->uChanged&LVIF_STATE) || !(change->uNewState&LVIS_SELECTED))return;
    const int row=m_list.GetNextItem(-1,LVNI_SELECTED);
    if(row>=0 && static_cast<size_t>(row)<m_rowIds.size())m_selected=m_rowIds[static_cast<size_t>(row)];
    Refresh();
}
void CQualityAlertDlg::OnAcknowledge()
{
    const auto* notice=m_selected.IsEmpty()?nullptr:m_quality.Find(m_selected);
    if(notice && notice->status==L"OPEN" && m_quality.AlertsFresh() &&
        !m_quality.AckPending(m_selected) && m_acknowledge)m_acknowledge(m_selected);
    Refresh();
}
void CQualityAlertDlg::OnCancel(){ShowWindow(SW_HIDE);}
void CQualityAlertDlg::OnClose(){OnCancel();}
BOOL CQualityAlertDlg::OnEraseBkgnd(CDC* dc)
{
    CRect client;GetClientRect(client);dc->FillSolidRect(client,RGB(241,244,248));return TRUE;
}
LRESULT CQualityAlertDlg::OnPrintClient(WPARAM w,LPARAM)
{
    CDC dc;dc.Attach(reinterpret_cast<HDC>(w));OnEraseBkgnd(&dc);dc.Detach();return 0;
}
HBRUSH CQualityAlertDlg::OnCtlColor(CDC* dc,CWnd* control,UINT type)
{
    const auto brush=CDialogEx::OnCtlColor(dc,control,type);
    if(type==CTLCOLOR_STATIC || type==CTLCOLOR_DLG) {
        dc->SetBkColor(RGB(241,244,248));dc->SetTextColor(RGB(36,51,72));
        return static_cast<HBRUSH>(m_background.GetSafeHandle());
    }
    return brush;
}
