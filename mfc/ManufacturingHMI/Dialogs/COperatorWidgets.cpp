#include "pch.h"
#include "COperatorWidgets.h"
#include <cmath>

namespace
{
bool IsAny(const CString& value, std::initializer_list<const wchar_t*> values)
{
    for (const auto* item : values) if (value == item) return true;
    return false;
}
CString QualityLabel(QualityLevel level)
{
    switch (level)
    {
    case QualityLevel::Collecting: return L"수집 중";
    case QualityLevel::Normal: return L"정상";
    case QualityLevel::Caution: return L"주의";
    case QualityLevel::InspectionRequested: return L"점검 요청";
    default: return L"수신 대기";
    }
}
COLORREF QualityColor(QualityLevel level)
{
    switch (level)
    {
    case QualityLevel::Normal: return Hmi::Green;
    case QualityLevel::Caution: return Hmi::Amber;
    case QualityLevel::InspectionRequested: return Hmi::Red;
    default: return Hmi::Muted;
    }
}
}

BEGIN_MESSAGE_MAP(COperatorProcessFlow, CStatic)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_MESSAGE(WM_PRINTCLIENT, &COperatorProcessFlow::OnPrintClient)
END_MESSAGE_MAP()

void COperatorProcessFlow::SetState(const MachineStatus& machine)
{
    int step = -1;
    CString state = L"상태 확인 불가";
    if (machine.connected && machine.fresh)
    {
        const CString report = machine.reportedMcuState.IsEmpty() ? machine.processStep : machine.reportedMcuState;
        if (machine.faultCode || machine.state == L"FAULT") state = L"설비 오류";
        else if (machine.stopRequested || machine.state == L"STOPPED") state = L"정지";
        else if (IsAny(report, {L"IDLE", L"WAIT_PRODUCT", L"WAIT_TOP_IR", L"WAIT_START"})) { step = 0; state = L"제품 투입 대기"; }
        else if (IsAny(report, {L"TOP_DELAY", L"TOP_SETTLE", L"WAIT_TOP_RESULT", L"TOP_INSPECTION"})) { step = 1; state = L"상부 검사"; }
        else if (IsAny(report, {L"SEEK_SIDE", L"SIDE_DELAY", L"SIDE_SETTLE", L"WAIT_SIDE_RESULT", L"SIDE_INSPECTION", L"MOVE_SIDE"})) { step = 2; state = L"측면 검사"; }
        else if (IsAny(report, {L"CLASSIFICATION", L"FINAL_JUDGMENT", L"WAIT_CLASSIFY", L"FINAL_RESULT", L"WAIT_LABEL_POLICY", L"WAIT_ROUTE_CHOICE"})) { step = 3; state = L"최종 판정"; }
        else if (report.Left(6) == L"EJECT_" || IsAny(report, {L"MOVE_SERVO2", L"SERVO2_SETTLE", L"DISCHARGE", L"SORTING", L"EJECT", L"WAIT_AUX_READY", L"TRANSFER_AUX", L"WAIT_CLEAR", L"RUN_AUX_FINISH_WAIT", L"RUN_SENSOR_CLEAR_WAIT"})) { step = 4; state = L"분류"; }
        else if (machine.state == L"RUNNING") state = L"운전 중 · 공정 확인 중";
    }
    if (m_active == step && m_state == state) return;
    m_active = step; m_state = state;
    if (GetSafeHwnd()) Invalidate(FALSE);
}

void COperatorProcessFlow::OnPaint() { CPaintDC dc(this); DrawCanvas(dc); }
BOOL COperatorProcessFlow::OnEraseBkgnd(CDC*) { return TRUE; }
LRESULT COperatorProcessFlow::OnPrintClient(WPARAM w, LPARAM)
{
    CDC dc; dc.Attach(reinterpret_cast<HDC>(w)); DrawCanvas(dc); dc.Detach(); return 0;
}
void COperatorProcessFlow::DrawCanvas(CDC& target)
{
    CRect area; GetClientRect(area); if (area.IsRectEmpty()) return;
    CDC dc; dc.CreateCompatibleDC(&target); CBitmap bitmap; bitmap.CreateCompatibleBitmap(&target, area.Width(), area.Height());
    auto* oldBitmap = dc.SelectObject(&bitmap); dc.FillSolidRect(area, Hmi::Panel);
    CFont font; Hmi::Font(font, 10, true);
    const wchar_t* names[] = {L"1  투입 대기", L"2  상부 검사", L"3  측면 검사", L"4  최종 판정", L"5  분류"};
    const int gap = 18;
    const int width = (std::max)(1,(std::min)(170,(area.Width()-gap*4)/5));
    const int left=(area.Width()-(width*5+gap*4))/2;
    const int height=(std::min)(30,area.Height());
    const int top=(area.Height()-height)/2;
    for (int i = 0; i < 5; ++i)
    {
        CRect box(left+i*(width+gap),top,left+i*(width+gap)+width,top+height);
        const bool current = i == m_active;
        dc.FillSolidRect(box, current ? Hmi::NavSelected : RGB(236, 241, 247));
        Hmi::Label(dc, names[i], box, font, current ? RGB(255, 255, 255) : Hmi::Ink, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (i < 4)
        {
            CRect arrow(box.right, top, box.right+gap, top+height);
            Hmi::Label(dc, L"›", arrow, font, Hmi::Muted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
    target.BitBlt(0, 0, area.Width(), area.Height(), &dc, 0, 0, SRCCOPY); dc.SelectObject(oldBitmap);
}

BEGIN_MESSAGE_MAP(COperatorQualityCard, CStatic)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_MESSAGE(WM_PRINTCLIENT, &COperatorQualityCard::OnPrintClient)
END_MESSAGE_MAP()

void COperatorQualityCard::SetCard(const QualityCard& card)
{
    if (m_card.code == card.code && m_card.label == card.label && m_card.componentType == card.componentType &&
        m_card.level == card.level && m_card.validCount == card.validCount && m_card.defectCount == card.defectCount &&
        m_card.hasCounts == card.hasCounts && m_card.hasRate == card.hasRate && m_card.rate == card.rate) return;
    m_card = card; if (GetSafeHwnd()) Invalidate(FALSE);
}
void COperatorQualityCard::OnPaint() { CPaintDC dc(this); DrawCanvas(dc); }
BOOL COperatorQualityCard::OnEraseBkgnd(CDC*) { return TRUE; }
LRESULT COperatorQualityCard::OnPrintClient(WPARAM w, LPARAM)
{
    CDC dc; dc.Attach(reinterpret_cast<HDC>(w)); DrawCanvas(dc); dc.Detach(); return 0;
}
void COperatorQualityCard::DrawCanvas(CDC& target)
{
    CRect area; GetClientRect(area); if (area.IsRectEmpty()) return;
    CDC dc; dc.CreateCompatibleDC(&target); CBitmap bitmap; bitmap.CreateCompatibleBitmap(&target, area.Width(), area.Height());
    auto* oldBitmap = dc.SelectObject(&bitmap); dc.FillSolidRect(area, Hmi::Panel);
    CFont label, number, badge; Hmi::Font(label, 10, true); Hmi::Font(number, 11, true); Hmi::Font(badge, 9, true);
    Hmi::Label(dc, m_card.label, {10, 2, area.right - 8, 27}, label, Hmi::Ink);
    const int diameter = (std::max)(12, (std::min)(76, area.Height() - 40));
    CRect ring(13, 35, 13 + diameter, 35 + diameter); ring.DeflateRect(5, 5);
    const COLORREF color = QualityColor(m_card.level);
    const bool ready = m_card.hasRate && std::isfinite(m_card.rate) &&
        (m_card.level == QualityLevel::Normal || m_card.level == QualityLevel::Caution || m_card.level == QualityLevel::InspectionRequested);
    CPen track(PS_SOLID, 8, ready ? RGB(214, 235, 224) : RGB(223, 228, 235));
    auto* oldPen = dc.SelectObject(&track); auto* oldBrush = dc.SelectStockObject(NULL_BRUSH);
    dc.Ellipse(ring);
    if (ready)
    {
        CPen arc(PS_SOLID, 8, color); dc.SelectObject(&arc);
        // Rate is supplied as a percent by the aggregate model.
        const double rate = (std::max)(0.0, (std::min)(100.0, m_card.rate));
        if (rate >= 99.99) dc.Ellipse(ring);
        else if (rate > 0)
        {
            const double theta = (rate * 3.14159265358979323846 / 50.0) - 3.14159265358979323846 / 2.0;
            const CPoint center = ring.CenterPoint();
            const CPoint end(center.x + static_cast<int>(std::cos(theta) * diameter), center.y + static_cast<int>(std::sin(theta) * diameter));
            dc.SetArcDirection(AD_CLOCKWISE); dc.Arc(ring, CPoint(center.x, ring.top - diameter), end);
        }
        dc.SelectObject(&track);
    }
    dc.SelectObject(oldPen); dc.SelectObject(oldBrush);
    CString percentage = L"—"; if (ready) percentage.Format(L"%.1f%%", m_card.rate);
    Hmi::Label(dc, percentage, ring, number, Hmi::Ink, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    CRect status(ring.right + 17, ring.top + 14, area.right - 12, ring.top + 40);
    dc.FillSolidRect(status, ready ? color : RGB(237, 241, 246));
    Hmi::Label(dc, QualityLabel(m_card.level), status, badge, ready ? RGB(255, 255, 255) : Hmi::Ink, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    target.BitBlt(0, 0, area.Width(), area.Height(), &dc, 0, 0, SRCCOPY); dc.SelectObject(oldBitmap);
}
