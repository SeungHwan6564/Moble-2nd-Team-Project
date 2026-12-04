#include "pch.h"
#include "CCameraPreviewDlg.h"
#include "HmiTheme.h"
#include "../resource.h"
#include <algorithm>

namespace
{
void SetChangedText(CWnd& control, const CString& text)
{
    CString previous; control.GetWindowText(previous);
    if (previous != text) control.SetWindowText(text);
}
}

BEGIN_MESSAGE_MAP(CCameraPreviewDlg, CDialogEx)
    ON_WM_CLOSE()
    ON_WM_TIMER()
    ON_WM_SHOWWINDOW()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_ERASEBKGND()
    ON_WM_PAINT()
    ON_MESSAGE(WM_PRINTCLIENT, &CCameraPreviewDlg::OnPrintClient)
    ON_WM_CTLCOLOR()
    ON_CBN_SELCHANGE(IDC_CAMERA_SELECT, &CCameraPreviewDlg::OnCameraChanged)
    ON_CBN_SELENDOK(IDC_CAMERA_SELECT, &CCameraPreviewDlg::OnCameraAccepted)
    ON_CBN_SELENDCANCEL(IDC_CAMERA_SELECT, &CCameraPreviewDlg::OnCameraCancelled)
    ON_CBN_SELCHANGE(IDC_CAMERA_VIEW_MODE, &CCameraPreviewDlg::OnViewChanged)
    ON_CBN_SELENDOK(IDC_CAMERA_VIEW_MODE, &CCameraPreviewDlg::OnViewAccepted)
    ON_CBN_SELENDCANCEL(IDC_CAMERA_VIEW_MODE, &CCameraPreviewDlg::OnViewCancelled)
    ON_BN_CLICKED(IDC_CAMERA_CLOSE, &CCameraPreviewDlg::OnCloseButton)
END_MESSAGE_MAP()

CCameraPreviewDlg::CCameraPreviewDlg(CDataManager& data, CWnd* parent)
    : CDialogEx(IDD_CAMERA_PREVIEW_DLG, parent), m_owner(parent), m_data(data),
      m_background(Hmi::Bg), m_videoBackground(Hmi::Video)
{
}

void CCameraPreviewDlg::DoDataExchange(CDataExchange* exchange)
{
    CDialogEx::DoDataExchange(exchange);
    DDX_Control(exchange, IDC_CAMERA_SELECT, m_camera);
    DDX_Control(exchange, IDC_CAMERA_VIEW_MODE, m_viewMode);
    DDX_Control(exchange, IDC_CAMERA_VIDEO, m_video);
    DDX_Control(exchange, IDC_CAMERA_VIDEO_LEFT, m_videoLeft);
    DDX_Control(exchange, IDC_CAMERA_VIDEO_RIGHT, m_videoRight);
    DDX_Control(exchange, IDC_CAMERA_TITLE, m_titles[0]);
    DDX_Control(exchange, IDC_CAMERA_TITLE_LEFT, m_titles[1]);
    DDX_Control(exchange, IDC_CAMERA_TITLE_RIGHT, m_titles[2]);
    DDX_Control(exchange, IDC_CAMERA_CONNECTION, m_connection);
    DDX_Control(exchange, IDC_CAMERA_RECEPTION, m_reception);
    DDX_Control(exchange, IDC_CAMERA_CONNECTION_LEFT, m_connectionLeft);
    DDX_Control(exchange, IDC_CAMERA_RECEPTION_LEFT, m_receptionLeft);
    DDX_Control(exchange, IDC_CAMERA_CONNECTION_RIGHT, m_connectionRight);
    DDX_Control(exchange, IDC_CAMERA_RECEPTION_RIGHT, m_receptionRight);
}

BOOL CCameraPreviewDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    Hmi::Font(m_font, 10);
    Hmi::Font(m_titleFont, 11, true);
    for (CWnd* child = GetWindow(GW_CHILD); child; child = child->GetNextWindow())
    {
        child->SetFont(&m_font);
        child->ModifyStyle(0, WS_CLIPSIBLINGS);
    }
    for (auto& title : m_titles) title.SetFont(&m_titleFont);
    m_camera.AddString(L"TOP");
    m_camera.AddString(L"LEFT");
    m_camera.AddString(L"RIGHT");
    m_camera.SetCurSel(0);
    m_viewMode.AddString(L"단일 카메라");
    m_viewMode.AddString(L"3분할 · 전체 카메라");
    m_viewMode.SetCurSel(0);
    for (auto* combo : { &m_camera, &m_viewMode })
    {
        combo->SetItemHeight(-1, 24);
        combo->SetItemHeight(0, 24);
    }
    m_video.ModifyStyle(SS_TYPEMASK, SS_LEFT);
    m_videoLeft.ModifyStyle(SS_TYPEMASK, SS_LEFT);
    m_videoRight.ModifyStyle(SS_TYPEMASK, SS_LEFT);
    FitWorkArea();
    Arrange();
    RefreshState();
    return TRUE;
}

CString CCameraPreviewDlg::SelectedCamera() const
{
    const wchar_t* cameras[] = { L"TOP", L"LEFT", L"RIGHT" };
    return m_selectedCamera >= 0 && m_selectedCamera < 3 ? cameras[m_selectedCamera] : L"TOP";
}

void CCameraPreviewDlg::FitWorkArea()
{
    MONITORINFO monitor = {}; monitor.cbSize = sizeof(monitor);
    const HWND reference = m_owner && m_owner->GetSafeHwnd() ? m_owner->GetSafeHwnd() : GetSafeHwnd();
    if (!GetMonitorInfo(MonitorFromWindow(reference, MONITOR_DEFAULTTONEAREST), &monitor)) return;
    const CRect work(monitor.rcWork);
    CRect owner;
    if(m_owner&&m_owner->GetSafeHwnd())m_owner->GetTopLevelParent()->GetWindowRect(owner);
    if(owner.IsRectEmpty())owner=work;
    const int width=(std::max)(1,(std::min)(work.Width()-24,owner.Width()-48));
    const int height=(std::max)(1,(std::min)(work.Height()-24,owner.Height()-48));
    const int x=(std::max)(work.left,(std::min)(owner.CenterPoint().x-width/2,work.right-width));
    const int y=(std::max)(work.top,(std::min)(owner.CenterPoint().y-height/2,work.bottom-height));
    SetWindowPos(nullptr,x,y,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
}

void CCameraPreviewDlg::Open(bool activate)
{
    if (!GetSafeHwnd() && !Create(IDD_CAMERA_PREVIEW_DLG, m_owner)) return;
    RefreshState();
    if (activate)
    {
        FitWorkArea();
        ShowWindow(IsIconic() ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow();
    }
}

void CCameraPreviewDlg::Arrange()
{
    if (!m_video.GetSafeHwnd()) return;
    CRect client; GetClientRect(client);
    const int width = client.Width(), height = client.Height();
    if (width <= 0 || height <= 0) return;
    constexpr int margin = 18, gap = 16, chrome = 108;
    const int top = 62, bottom = (std::max)(top + 1, height - 54);
    const int availableWidth = (std::max)(4, width - margin * 2);
    const int availableHeight = (std::max)(3, bottom - top);
    GetDlgItem(IDC_CAMERA_VIEW_LABEL)->MoveWindow(margin, 16, 64, 30);
    m_viewMode.MoveWindow(margin + 72, 16, 202, 180);
    GetDlgItem(IDC_CAMERA_SELECT_LABEL)->MoveWindow(margin + 300, 16, 60, 30);
    m_camera.MoveWindow(margin + 366, 16, 150, 180);
    m_camera.EnableWindow(!m_splitView);
    GetDlgItem(IDC_CAMERA_CLOSE)->MoveWindow((std::max)(margin, width - margin - 96),
        (std::max)(0, height - 42), 96, 30);

    CHmiLiveView* views[] = { &m_video, &m_videoLeft, &m_videoRight };
    CStatic* connections[] = { &m_connection, &m_connectionLeft, &m_connectionRight };
    CStatic* receptions[] = { &m_reception, &m_receptionLeft, &m_receptionRight };
    const int horizontal = (std::max)(1, (std::min)((availableWidth - gap * 2) / 12,
        (availableHeight - chrome) / 3));
    const int twoRows = (std::max)(1, (std::min)((availableWidth - gap) / 8,
        (availableHeight - chrome * 2 - gap) / 6));
    const bool stacked = m_splitView && twoRows > horizontal;
    const int unit = m_splitView ? (stacked ? twoRows : horizontal) :
        (std::max)(1, (std::min)(availableWidth / 4, (availableHeight - chrome) / 3));
    const int canvasWidth = unit * 4, canvasHeight = unit * 3;
    const int cardHeight = chrome + canvasHeight;
    const int gridHeight = stacked ? cardHeight * 2 + gap : cardHeight;
    const int gridTop = top + (availableHeight - gridHeight) / 2;
    for (int i = 0; i < 3; ++i)
    {
        const bool visible = m_splitView || i == 0;
        m_titles[i].ShowWindow(visible ? SW_SHOW : SW_HIDE);
        views[i]->ShowWindow(visible ? SW_SHOW : SW_HIDE);
        connections[i]->ShowWindow(visible ? SW_SHOW : SW_HIDE);
        receptions[i]->ShowWindow(visible ? SW_SHOW : SW_HIDE);
        if (!visible) continue;
        int x = (width - canvasWidth) / 2, y = gridTop;
        if (m_splitView && !stacked)
            x = (width - (canvasWidth * 3 + gap * 2)) / 2 + i * (canvasWidth + gap);
        else if (stacked && i < 2)
            x = (width - (canvasWidth * 2 + gap)) / 2 + i * (canvasWidth + gap);
        else if (stacked) y += cardHeight + gap;
        m_titles[i].MoveWindow(x, y, canvasWidth, 28, FALSE);
        views[i]->MoveWindow(x, y + 34, canvasWidth, canvasHeight, FALSE);
        connections[i]->MoveWindow(x, y + 34 + canvasHeight + 8, canvasWidth, 28, FALSE);
        receptions[i]->MoveWindow(x, y + 34 + canvasHeight + 40, canvasWidth, 26, FALSE);
    }
    // Moving/hiding a child leaves an exposed parent area. Repaint that area
    // as well as all child canvases; otherwise old resource-position pixels linger.
    RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void CCameraPreviewDlg::ReleaseFrames()
{
    const ULONGLONG now = GetTickCount64();
    m_video.SetFrame(nullptr, true, now);
    m_videoLeft.SetFrame(nullptr, true, now);
    m_videoRight.SetFrame(nullptr, true, now);
}

void CCameraPreviewDlg::RefreshState()
{
    if (!m_video.GetSafeHwnd()) return;
    if (m_frameInbox) m_frameInbox->DrainTo(m_data);
    CHmiLiveView* views[] = { &m_video, &m_videoLeft, &m_videoRight };
    CStatic* connections[] = { &m_connection, &m_connectionLeft, &m_connectionRight };
    CStatic* receptions[] = { &m_reception, &m_receptionLeft, &m_receptionRight };
    const wchar_t* channels[] = { L"TOP", L"LEFT", L"RIGHT" };
    const ULONGLONG now = GetTickCount64();
    const bool inspection = m_data.machine.inspectionBusy;
    const bool known = m_data.machine.connected && m_data.machine.fresh;
    for (int i = 0; i < 3; ++i)
    {
        if (!m_splitView && i != 0)
        {
            views[i]->SetFrame(nullptr, true, now);
            continue;
        }
        const CString channel = m_splitView ? CString(channels[i]) : SelectedCamera();
        views[i]->channel = channel;
        SetChangedText(m_titles[i], channel);
        const auto* frame = m_data.Camera(channel);
        CString reception, connection;
        COLORREF color = Hmi::Red;
        if (inspection)
        {
            views[i]->SetFrame(nullptr, true, now);
            connection = frame && frame->connected && !frame->demo ? L"확인 중" : L"미연결";
            if (connection == L"확인 중") color = Hmi::Red;
            reception = known ? L"영상 수신: 일시중지 · 검사 촬영 우선" :
                L"영상 수신: 일시중지 · 검사 상태 확인 필요";
        }
        else
        {
            // Camera-module N/A applies to inspection results, not a physical
            // maintenance preview. This consumer never opens a camera device.
            views[i]->SetFrame(frame, true, now);
            if (!frame || !frame->connected)
            {
                connection = L"미연결";
                reception = L"영상 수신: 대기";
            }
            else if (frame->demo)
            {
                connection = L"미연결";
                reception = L"영상 수신: 시연 프레임";
            }
            else if (views[i]->IsFrameFresh())
            {
                connection = L"정상 · 프레임 수신 확인"; color = Hmi::Green;
                reception.Format(L"영상 수신: 수신 중 · 프레임 %llu",
                    static_cast<unsigned long long>(views[i]->Sequence()));
            }
            else if (!frame->receivedTick || !frame->sequence)
            {
                connection = L"확인 중"; color = Hmi::Red;
                reception = L"영상 수신: 대기";
            }
            else
            {
                connection = L"수신 오류";
                reception = !m_data.CameraFresh(channel, now) ? L"영상 수신: 최신 프레임 없음" :
                    L"영상 수신: 이미지 디코딩 실패";
            }
        }
        if (m_connectionColors[i] != color)
        {
            m_connectionColors[i] = color;
            connections[i]->Invalidate(FALSE);
        }
        SetChangedText(*connections[i], L"연결 상태: " + connection);
        SetChangedText(*receptions[i], reception);
    }
}

void CCameraPreviewDlg::OnCameraChanged()
{
    if (!m_camera.GetDroppedState()) OnCameraAccepted();
}
void CCameraPreviewDlg::OnCameraAccepted()
{
    const int choice = m_camera.GetCurSel();
    if (choice >= 0 && choice < 3) m_selectedCamera = choice;
    RefreshState();
}
void CCameraPreviewDlg::OnCameraCancelled()
{
    m_camera.SetCurSel(m_selectedCamera);
    RefreshState();
}
void CCameraPreviewDlg::OnViewChanged()
{
    if (!m_viewMode.GetDroppedState()) OnViewAccepted();
}
void CCameraPreviewDlg::OnViewAccepted()
{
    const int choice = m_viewMode.GetCurSel();
    if (choice < 0 || choice > 1) return;
    m_splitView = choice == 1;
    Arrange();
    RefreshState();
}
void CCameraPreviewDlg::OnViewCancelled()
{
    m_viewMode.SetCurSel(m_splitView ? 1 : 0);
    RefreshState();
}
void CCameraPreviewDlg::OnShowWindow(BOOL show, UINT status)
{
    CDialogEx::OnShowWindow(show, status);
    if (show)
    {
        if (!m_timerActive) m_timerActive = SetTimer(1, 33, nullptr) != 0;
        RefreshState();
    }
    else
    {
        KillTimer(1); m_timerActive = false;
        ReleaseFrames();
    }
}
void CCameraPreviewDlg::OnTimer(UINT_PTR id)
{
    if (id == 1) RefreshState();
    CDialogEx::OnTimer(id);
}
void CCameraPreviewDlg::OnSize(UINT type, int cx, int cy)
{
    CDialogEx::OnSize(type, cx, cy);
    if (type != SIZE_MINIMIZED) Arrange();
}
void CCameraPreviewDlg::OnGetMinMaxInfo(MINMAXINFO* info)
{
    CDialogEx::OnGetMinMaxInfo(info);
    MONITORINFO monitor = {}; monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfo(MonitorFromWindow(GetSafeHwnd(), MONITOR_DEFAULTTONEAREST), &monitor))
    {
        const CRect work(monitor.rcWork);
        info->ptMinTrackSize.x = (std::min)(1000, work.Width());
        info->ptMinTrackSize.y = (std::min)(720, work.Height());
    }
}
BOOL CCameraPreviewDlg::OnEraseBkgnd(CDC* dc)
{
    CRect client; GetClientRect(client); dc->FillSolidRect(client, Hmi::Bg); return TRUE;
}
void CCameraPreviewDlg::OnPaint()
{
    CPaintDC dc(this);
    CRect client; GetClientRect(client); dc.FillSolidRect(client, Hmi::Bg);
}
LRESULT CCameraPreviewDlg::OnPrintClient(WPARAM w, LPARAM)
{
    CDC dc; dc.Attach(reinterpret_cast<HDC>(w));
    CRect client; GetClientRect(client); dc.FillSolidRect(client, Hmi::Bg);
    dc.Detach(); return 0;
}
void CCameraPreviewDlg::OnCloseButton() { OnCancel(); }
void CCameraPreviewDlg::OnCancel()
{
    KillTimer(1); m_timerActive = false;
    ReleaseFrames();
    ShowWindow(SW_HIDE);
}
void CCameraPreviewDlg::OnClose() { OnCancel(); }
HBRUSH CCameraPreviewDlg::OnCtlColor(CDC* dc, CWnd* control, UINT type)
{
    HBRUSH brush = CDialogEx::OnCtlColor(dc, control, type);
    const UINT id = control->GetDlgCtrlID();
    if (id == IDC_CAMERA_VIDEO || id == IDC_CAMERA_VIDEO_LEFT || id == IDC_CAMERA_VIDEO_RIGHT)
    {
        dc->SetBkColor(Hmi::Video);
        dc->SetTextColor(RGB(204, 222, 234));
        return static_cast<HBRUSH>(m_videoBackground.GetSafeHandle());
    }
    if (type == CTLCOLOR_STATIC || type == CTLCOLOR_DLG)
    {
        dc->SetBkColor(Hmi::Bg); dc->SetTextColor(Hmi::Ink);
        if (id == IDC_CAMERA_CONNECTION) dc->SetTextColor(m_connectionColors[0]);
        else if (id == IDC_CAMERA_CONNECTION_LEFT) dc->SetTextColor(m_connectionColors[1]);
        else if (id == IDC_CAMERA_CONNECTION_RIGHT) dc->SetTextColor(m_connectionColors[2]);
        return static_cast<HBRUSH>(m_background.GetSafeHandle());
    }
    return brush;
}
