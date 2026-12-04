#include "pch.h"
#include "HmiTheme.h"
#include <algorithm>
#include <cmath>
#include <atlbase.h>
#include <wincodec.h>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace Hmi
{
COLORREF Foreground(Tone t)
{
    switch (t) { case Tone::Blue: return Blue; case Tone::Green: return Green;
    case Tone::Red: return Red; case Tone::Amber: return Amber; default: return Ink; }
}
COLORREF Background(Tone t)
{
    switch (t) { case Tone::Blue: return RGB(230, 242, 253); case Tone::Green: return RGB(225, 244, 233);
    case Tone::Red: return RGB(252, 231, 233); case Tone::Amber: return RGB(255, 245, 224);
    default: return RGB(245, 248, 251); }
}
void Font(CFont& font, double points, bool bold)
{
    if (font.GetSafeHandle()) font.DeleteObject();
    // Layout coordinates already use device pixels; avoid applying display scaling twice.
    font.CreateFontW(-static_cast<int>(std::lround(points * 96.0 / 72.0)), 0, 0, 0,
        bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"맑은 고딕");
}
void Label(CDC& dc, const CString& text, CRect r, CFont& font, COLORREF color, UINT format)
{
    CFont* previous = dc.SelectObject(&font);
    dc.SetBkMode(TRANSPARENT); dc.SetTextColor(color);
    dc.DrawText(text, r, format | DT_NOPREFIX);
    dc.SelectObject(previous);
}
}

void CHmiButton::SetNotificationCount(unsigned count, bool atLimit)
{
    if (m_notificationCount == count && m_notificationCountAtLimit == atLimit) return;
    m_notificationCount = count;
    m_notificationCountAtLimit = atLimit;
    if (GetSafeHwnd()) Invalidate(FALSE);
}

void CHmiButton::DrawItem(LPDRAWITEMSTRUCT item)
{
    CDC dc; dc.Attach(item->hDC);
    CRect r(item->rcItem);
    const bool disabled = (item->itemState & ODS_DISABLED) != 0;
    const bool showDisabledSelection = disabled && selected && retainSelectionWhenDisabled;
    const bool down = (item->itemState & ODS_SELECTED) != 0;
    if (navigation) dc.FillSolidRect(r, Hmi::Navy);
    const bool solid = tone != Hmi::Tone::Neutral || selected;
    COLORREF bg = solid ? Hmi::Foreground(selected ? Hmi::Tone::Blue : tone) : RGB(247, 250, 253);
    if (navigation) bg = selected ? Hmi::NavSelected : Hmi::Navy;
    else if (outlined) bg = Hmi::Background(tone);
    if (disabled && !showDisabledSelection) bg = RGB(231, 236, 241);
    else if (down) bg = Hmi::Navy;
    CBrush brush(bg); CPen pen(PS_SOLID, 1, outlined && !disabled ? Hmi::Foreground(tone) : solid || navigation ? bg : Hmi::Line);
    auto oldBrush = dc.SelectObject(&brush); auto oldPen = dc.SelectObject(&pen);
    dc.RoundRect(r, CPoint(5, 5));
    dc.SelectObject(oldPen); dc.SelectObject(oldBrush);
    CString caption; GetWindowText(caption);
    CFont* font = GetFont(); CFont* oldFont = font ? dc.SelectObject(font) : nullptr;
    dc.SetTextColor(disabled && !showDisabledSelection ? RGB(152, 163, 176) : showDisabledSelection ? RGB(255,255,255) : navigation ? RGB(232,241,251) : down || (solid && !outlined) ? RGB(255,255,255) : Hmi::Foreground(tone));
    dc.SetBkMode(TRANSPARENT);
    const CRect bounds = r;
    CRect badge;
    if (m_notificationCount)
    {
        const int height = (std::min)(22, (std::max)(16, r.Height() - 8));
        const int width = height + (m_notificationCount >= 10 ? 6 : 0) + (m_notificationCount > 99 ? 4 : 0)
            + (m_notificationCountAtLimit ? 7 : 0);
        badge = CRect(r.right - width - 5, r.top + (r.Height() - height) / 2,
            r.right - 5, r.top + (r.Height() + height) / 2);
        r.right = badge.left - 2;
    }
    r.DeflateRect(5, 1); dc.DrawText(caption, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (!badge.IsRectEmpty())
    {
        CBrush badgeBrush(RGB(224, 49, 67)); CPen badgePen(PS_SOLID, 1, RGB(224, 49, 67));
        auto previousBrush = dc.SelectObject(&badgeBrush); auto previousPen = dc.SelectObject(&badgePen);
        dc.RoundRect(badge, CPoint(badge.Height(), badge.Height()));
        dc.SelectObject(previousPen); dc.SelectObject(previousBrush);
        CString count; count.Format(L"%u", m_notificationCount);
        if (m_notificationCountAtLimit) count += L"+";
        CFont badgeFont; Hmi::Font(badgeFont, badge.Height() >= 20 ? 9 : 8, true);
        Hmi::Label(dc, count, badge, badgeFont, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    r = bounds;
    if (item->itemState & ODS_FOCUS) { r.DeflateRect(2, 2); dc.DrawFocusRect(r); }
    if (oldFont) dc.SelectObject(oldFont); dc.Detach();
}

BEGIN_MESSAGE_MAP(CHmiEditFrame, CStatic)
    ON_WM_PAINT()
    ON_MESSAGE(WM_PRINTCLIENT, &CHmiEditFrame::OnPrintClient)
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()
void CHmiEditFrame::DrawCanvas(CDC& dc)
{
    CRect bounds; GetClientRect(bounds);
    dc.FillSolidRect(bounds, Hmi::Panel);
    dc.Draw3dRect(bounds, Hmi::Line, Hmi::Line);
}
void CHmiEditFrame::OnPaint() { CPaintDC dc(this); DrawCanvas(dc); }
LRESULT CHmiEditFrame::OnPrintClient(WPARAM w, LPARAM)
{
    CDC dc; dc.Attach(reinterpret_cast<HDC>(w)); DrawCanvas(dc); dc.Detach(); return 0;
}
BOOL CHmiEditFrame::OnEraseBkgnd(CDC*) { return TRUE; }

BEGIN_MESSAGE_MAP(CHmiLiveView, CStatic)
    ON_WM_PAINT()
    ON_MESSAGE(WM_PRINTCLIENT, &CHmiLiveView::OnPrintClient)
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()
BOOL CHmiLiveView::OnEraseBkgnd(CDC*) { return TRUE; }
void CHmiLiveView::OnPaint() { CPaintDC dc(this); DrawCanvas(dc); }
LRESULT CHmiLiveView::OnPrintClient(WPARAM w, LPARAM)
{
    CDC dc; dc.Attach(reinterpret_cast<HDC>(w)); DrawCanvas(dc); dc.Detach(); return 0;
}
void CHmiLiveView::SetFrame(const CameraFrameSnapshot* frame, bool applicable, ULONGLONG nowTick)
{
    const bool validChannel = frame && frame->channel == channel;
    const bool live = validChannel && frame->connected && frame->sequence != 0
        && frame->receivedTick != 0 && nowTick >= frame->receivedTick && nowTick - frame->receivedTick <= 2000;
    const bool demo = validChannel && frame->demo;
    CString notice;
    if (!validChannel || !frame->connected) notice = L"미연결 · 영상 수신 대기";
    else if (!live) notice = L"영상 수신 중단 / 대기";
    if (demo) notice = L"시연 영상 · 실제 카메라 수신 아님";
    if (!applicable && notice.IsEmpty()) notice = L"측면 검사 해당 없음 (N/A)";
    auto bytes = live ? frame->encodedImage : nullptr;
    bool changed = m_demo != demo || m_applicable != applicable || m_notice != notice;
    if (m_sequence != (validChannel ? frame->sequence : 0) || m_bytes != bytes)
    {
        m_image.Destroy(); m_overlays.clear(); m_bytes = bytes;
        m_sequence = validChannel ? frame->sequence : 0;
        if (bytes && !bytes->empty() && bytes->size() <= 24 * 1024 * 1024)
        {
            HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes->size());
            if (memory)
            {
                void* target = GlobalLock(memory);
                if (target)
                {
                    memcpy(target, bytes->data(), bytes->size()); GlobalUnlock(memory);
                    IStream* stream = nullptr;
                    if (SUCCEEDED(CreateStreamOnHGlobal(memory, TRUE, &stream)))
                    {
                        if (FAILED(m_image.Load(stream))) m_image.Destroy();
                        stream->Release(); // Also frees the HGLOBAL buffer.
                    }
                    else GlobalFree(memory);
                }
                else GlobalFree(memory);
            }
        }
        changed = true;
    }
    if (live && m_image.IsNull()) { notice = L"영상 디코딩 대기 / 오류"; changed = changed || notice != m_notice; }
    if (live && applicable && !demo) m_overlays = frame->overlays;
    else m_overlays.clear();
    const bool fresh = live && !demo && !m_image.IsNull();
    changed = changed || m_fresh != fresh;
    m_fresh = fresh; m_demo = demo; m_applicable = applicable; m_notice = notice;
    if (changed) Invalidate(FALSE);
}
void CHmiLiveView::DrawCanvas(CDC& target)
{
    CRect bounds; GetClientRect(bounds); if (bounds.IsRectEmpty()) return;
    CDC dc; dc.CreateCompatibleDC(&target); CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&target, bounds.Width(), bounds.Height()); auto old = dc.SelectObject(&bitmap);
    dc.FillSolidRect(bounds, Hmi::Video);
    CFont smallFont, normal; Hmi::Font(smallFont, 8); Hmi::Font(normal, 10, true);
    if (!m_image.IsNull())
    {
        const double scale = (std::min)(bounds.Width() / static_cast<double>(m_image.GetWidth()),
            bounds.Height() / static_cast<double>(m_image.GetHeight()));
        const int width = static_cast<int>(m_image.GetWidth() * scale), height = static_cast<int>(m_image.GetHeight() * scale);
        const int x = (bounds.Width() - width) / 2, y = (bounds.Height() - height) / 2;
        const int mode = dc.SetStretchBltMode(HALFTONE); m_image.Draw(dc, x, y, width, height); dc.SetStretchBltMode(mode);
        CPen pen(PS_SOLID, 2, RGB(84,208,163)); auto previousPen = dc.SelectObject(&pen); auto previousBrush = dc.SelectStockObject(NULL_BRUSH);
        for (const auto& overlay : m_overlays)
        {
            CRect clipped; CRect imageBounds(0, 0, m_image.GetWidth(), m_image.GetHeight());
            if (clipped.IntersectRect(overlay, imageBounds))
                dc.Rectangle(x + static_cast<int>(clipped.left * scale), y + static_cast<int>(clipped.top * scale),
                    x + static_cast<int>(clipped.right * scale), y + static_cast<int>(clipped.bottom * scale));
        }
        dc.SelectObject(previousBrush); dc.SelectObject(previousPen);
    }
    CString center = m_notice;
    if (!m_applicable && m_image.IsNull()) center = L"측면 검사 해당 없음 (N/A)\n" + m_notice;
    if (!center.IsEmpty())
    {
        CRect message(12, bounds.Height() / 3, bounds.right - 12, bounds.Height() * 2 / 3);
        Hmi::Label(dc, center, message, normal, RGB(201,214,228), DT_CENTER | DT_VCENTER | DT_WORDBREAK);
    }
    target.BitBlt(0, 0, bounds.Width(), bounds.Height(), &dc, 0, 0, SRCCOPY); dc.SelectObject(old);
}

BEGIN_MESSAGE_MAP(CHmiInspectionView, CStatic)
    ON_WM_PAINT()
    ON_MESSAGE(WM_PRINTCLIENT, &CHmiInspectionView::OnPrintClient)
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()
BOOL CHmiInspectionView::OnEraseBkgnd(CDC*) { return TRUE; }
void CHmiInspectionView::SetResult(const CString& p, const CString& s)
{
    SetFrame(L"", p, s, L"", L"", false);
}
void CHmiInspectionView::SetFrame(const CString& id, const CString& p,
    const CString& s, const CString& path, const CString& imageId, bool demo)
{
    if (m_inspectionId == id && product == p && status == s && m_path == path
        && m_imageInspectionId == imageId && m_demo == demo) return;
    m_image.Destroy(); m_regions.clear(); m_imageNotice.Empty();
    m_inspectionId = id; product = p; status = s; m_path = path;
    m_imageInspectionId = imageId; m_demo = demo;
    if (!path.IsEmpty() && (s == L"PASS" || s == L"DEFECT"))
    {
        if (id.IsEmpty() || imageId != id) m_imageNotice = L"검사 ID 불일치 · 이미지 대기";
        else if (FAILED(m_image.Load(path))) m_imageNotice = L"이미지 표시 실패";
    }
    Invalidate(FALSE);
}
void CHmiInspectionView::SetDefectRegions(const std::vector<CRect>& regions)
{
    m_regions = regions;
    Invalidate(FALSE);
}
void CHmiInspectionView::OnPaint() { CPaintDC dc(this); DrawCanvas(dc); }
LRESULT CHmiInspectionView::OnPrintClient(WPARAM w, LPARAM) { CDC dc; dc.Attach(reinterpret_cast<HDC>(w)); DrawCanvas(dc); dc.Detach(); return 0; }
void CHmiInspectionView::DrawCanvas(CDC& target)
{ CRect rc; GetClientRect(rc); if (rc.IsRectEmpty()) return;
    CDC dc; dc.CreateCompatibleDC(&target); CBitmap bitmap; bitmap.CreateCompatibleBitmap(&target, rc.Width(), rc.Height());
    auto oldBitmap = dc.SelectObject(&bitmap); dc.FillSolidRect(rc, RGB(35, 53, 65));
    const int w = rc.Width(), h = rc.Height();
    CFont smallFont, title; Hmi::Font(smallFont, (std::max)(7.0, (std::min)(w / 43.0, h / 13.0)));
    Hmi::Font(title, (std::max)(8.0, (std::min)(w / 38.0, h / 12.0)), true);
    const bool na = status == L"NOT_APPLICABLE";
    const bool pending = status.IsEmpty() || status == L"PENDING";
    const bool error = status == L"ERROR" || (!na && !pending && status != L"PASS" && status != L"DEFECT");
    if (na || pending || error || !m_imageNotice.IsEmpty() || (m_image.IsNull() && !m_demo))
    {
        CString msg = na ? L"해당 없음 (N/A)" : error ? L"촬영 / 검사 오류" : pending ? L"검사 대기" :
            !m_imageNotice.IsEmpty() ? m_imageNotice : L"이미지 수신 대기";
        Hmi::Label(dc, msg, CRect(5, h/3, w-5, h*2/3), title, RGB(193,209,220), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    else if (!m_image.IsNull())
    {
        const double scale = (std::min)((w - 12.0) / m_image.GetWidth(), (h - 56.0) / m_image.GetHeight());
        const int iw = static_cast<int>(m_image.GetWidth() * scale), ih = static_cast<int>(m_image.GetHeight() * scale);
        const int x = (w - iw) / 2, y = 31 + (h - 56 - ih) / 2;
        const int oldMode = dc.SetStretchBltMode(HALFTONE);
        m_image.Draw(dc, x, y, iw, ih); dc.SetStretchBltMode(oldMode);
        CPen pen(PS_SOLID, 2, Hmi::Red); auto oldPen = dc.SelectObject(&pen);
        auto oldBrush = dc.SelectStockObject(NULL_BRUSH);
        for (const auto& box : m_regions)
        {
            CRect clipped; CRect bounds(0, 0, m_image.GetWidth(), m_image.GetHeight());
            if (clipped.IntersectRect(box, bounds))
                dc.Rectangle(x + static_cast<int>(clipped.left * scale), y + static_cast<int>(clipped.top * scale),
                    x + static_cast<int>(clipped.right * scale), y + static_cast<int>(clipped.bottom * scale));
        }
        dc.SelectObject(oldBrush); dc.SelectObject(oldPen);
    }
    else
    {
        CPen grid(PS_SOLID, 1, RGB(46,67,79)); auto oldPen = dc.SelectObject(&grid);
        for (int x=0; x<w; x+=24) { dc.MoveTo(x,0); dc.LineTo(x,h); }
        for (int y=0; y<h; y+=24) { dc.MoveTo(0,y); dc.LineTo(w,y); }
        dc.SelectObject(oldPen);
        const bool camera = product.Find(L"카메라") >= 0 || product.Find(L"CAMERA") >= 0;
        if (view == L"TOP")
        {
            CRect pcb(w*28/100,h*19/100,w*72/100,h*83/100);
            dc.FillSolidRect(pcb, RGB(62,113,100)); dc.Draw3dRect(pcb, RGB(139,183,169), RGB(139,183,169));
            CRect chip(w*39/100,h*28/100,w*61/100,h*76/100); dc.FillSolidRect(chip, RGB(24,35,46));
            if (camera)
            {
                const int side=(std::min)(chip.Width(),chip.Height()); CRect lens(w/2-side/2,h/2-side/2,w/2+side/2,h/2+side/2);
                CBrush lensBrush(RGB(23,34,48)); CPen lensPen(PS_SOLID,4,RGB(145,170,182));
                auto b=dc.SelectObject(&lensBrush); auto p=dc.SelectObject(&lensPen); dc.Ellipse(lens); lens.DeflateRect(side/4,side/4); dc.Ellipse(lens);
                dc.SelectObject(b); dc.SelectObject(p);
            }
            else
            {
                for (int i=0;i<8;++i) { int y=chip.top+(i+1)*chip.Height()/9; dc.FillSolidRect(chip.left-9,y,9,4,RGB(207,221,225)); dc.FillSolidRect(chip.right,y,9,4,RGB(207,221,225)); }
                Hmi::Label(dc,L"MCP3008",chip,smallFont,RGB(205,219,226),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            }
        }
        else
        {
            dc.FillSolidRect(w/8,h*54/100,w*3/4,h/5,RGB(105,133,144));
            for(int i=0;i<8;++i) if (!(status==L"DEFECT" && i==3)) dc.FillSolidRect(w/6+i*w/12,h*43/100,(std::max)(4,w/30),h/9,RGB(213,228,230));
            if(status==L"DEFECT") { CRect defect(w*39/100,h*33/100,w*51/100,h*65/100); dc.Draw3dRect(defect,Hmi::Red,Hmi::Red); defect.InflateRect(1,1); dc.Draw3dRect(defect,Hmi::Red,Hmi::Red); }
        }
    }
    CString viewName=view==L"TOP"?L"상부 · YOLO":view==L"LEFT"?L"좌측 · OpenCV":L"우측 · OpenCV";
    Hmi::Label(dc,viewName,CRect(9,4,w*65/100,26),smallFont,RGB(220,233,242));
    CString result=na?L"N/A":error?L"오류":pending?L"대기":status==L"PASS"?L"정상":L"불량";
    Hmi::Label(dc,result,CRect(w*65/100,4,w-8,26),title,status==L"DEFECT"||error?RGB(255,153,160):na||pending?RGB(183,198,214):RGB(112,229,174),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
    const CString note = !m_image.IsNull() ? L"검사 정지 이미지" : m_demo && !pending && !na && !error ? L"시연 도식 · 실제 촬영 이미지 아님" : L"";
    Hmi::Label(dc,note,CRect(5,h-22,w-5,h-2),smallFont,RGB(158,182,197),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    target.BitBlt(0,0,w,h,&dc,0,0,SRCCOPY); dc.SelectObject(oldBitmap);
}

BEGIN_MESSAGE_MAP(CHmiApiImage, CStatic)
    ON_WM_PAINT()
    ON_MESSAGE(WM_PRINTCLIENT, &CHmiApiImage::OnPrintClient)
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()
BOOL CHmiApiImage::OnEraseBkgnd(CDC*) { return TRUE; }
void CHmiApiImage::OnPaint() { CPaintDC dc(this); DrawCanvas(dc); }
LRESULT CHmiApiImage::OnPrintClient(WPARAM w, LPARAM)
{
    CDC dc; dc.Attach(reinterpret_cast<HDC>(w)); DrawCanvas(dc); dc.Detach(); return 0;
}
namespace
{
bool DecodeApiPhotograph(const std::vector<BYTE>& bytes, CImage& replacement, CString& error)
{
    error = L"이미지 디코딩 실패";
    if (bytes.empty() || bytes.size() > 24u * 1024u * 1024u)
    { error = L"이미지 크기 초과 또는 빈 이미지"; return false; }
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    struct ScopedApartment
    {
        HRESULT result;
        ~ScopedApartment() { if (SUCCEEDED(result)) CoUninitialize(); }
    } scoped{apartment};
    if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE) return false;
    CComPtr<IWICImagingFactory> factory;
    if (FAILED(factory.CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER))) return false;
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes.size());
    if (!memory) { error = L"이미지 메모리 부족"; return false; }
    void* target = GlobalLock(memory);
    if (!target) { GlobalFree(memory); error = L"이미지 메모리 처리 실패"; return false; }
    memcpy(target, bytes.data(), bytes.size()); GlobalUnlock(memory);
    CComPtr<IStream> stream;
    if (FAILED(CreateStreamOnHGlobal(memory, TRUE, &stream)))
    { GlobalFree(memory); error = L"이미지 스트림 생성 실패"; return false; }
    UINT width = 0, height = 0;
    {
        // Validate dimensions before CImage allocates its decoded bitmap. The
        // HTTP worker has already validated normal incoming photographs too.
        CComPtr<IWICBitmapDecoder> decoder;
        if (FAILED(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder))) return false;
        GUID format{};
        if (FAILED(decoder->GetContainerFormat(&format)) ||
            (format != GUID_ContainerFormatBmp && format != GUID_ContainerFormatJpeg && format != GUID_ContainerFormatPng))
        { error = L"지원하지 않는 이미지 형식"; return false; }
        CComPtr<IWICBitmapFrameDecode> frame;
        if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) ||
            !width || !height || width > 8192 || height > 8192 ||
            static_cast<std::uint64_t>(width) * height > 16u * 1024u * 1024u)
        { error = L"이미지 크기 초과 또는 잘못된 크기"; return false; }
    }
    LARGE_INTEGER start{};
    if (FAILED(stream->Seek(start, STREAM_SEEK_SET, nullptr)) || FAILED(replacement.Load(stream)) ||
        replacement.IsNull() || replacement.GetWidth() != static_cast<int>(width) ||
        replacement.GetHeight() != static_cast<int>(height)) return false;
    error.Empty(); return true;
}
}
void CHmiApiImage::SetInspection(const ApiInspectionSnapshot* snapshot, const ApiCameraResult* camera,
    std::uint64_t sequence, bool stale)
{
    const bool valid = snapshot && !snapshot->inspectionId.IsEmpty() && camera && camera->role == channel;
    const bool sameBinding = valid && m_dataSource == snapshot->dataSource && m_inspectionId == snapshot->inspectionId
        && m_passageId == snapshot->passageId && m_componentType == snapshot->componentType
        && m_role == camera->role && m_status == camera->status && m_imageUrl == camera->imageUrl
        && m_inspectedAt == camera->inspectedAt && m_reason == camera->reason
        && m_missingPins == camera->missingPins && m_defectCodes == camera->defectCodes;
    const CString status = valid ? camera->status : CString();
    const CString imageState = valid ? camera->imageState : CString();
    const CString url = valid ? camera->imageUrl : CString();
    // A live inspection owns its encoded bytes before it has a DB URL. STOP or
    // an invalidated request must hide these pixels; DB history can retain its
    // explicitly labelled last successful image for the same exact binding.
    const bool local = valid && snapshot->dataSource == L"LOCAL_INSPECTION";
    const bool permitted = valid && (status == L"PASS" || status == L"DEFECT" || status == L"HOLD")
        && (local || !url.IsEmpty()) && (!local || !stale)
        && imageState != L"NONE" && imageState != L"NOT_REQUIRED";
    const bool demo = valid && snapshot->dataSource == L"DEMO";
    const auto bytes = permitted ? camera->imageBytes : nullptr;
    bool changed = !sameBinding || m_imageState != imageState || m_demo != demo || m_stale != stale;
    if (!sameBinding || !permitted)
    {
        // An unchanged URL cannot identify a product. Every part of the product
        // and channel metadata must match before a previous bitmap can survive.
        changed = changed || !m_image.IsNull();
        m_image.Destroy(); m_bytes.reset(); m_attemptedBytes.reset(); m_decodeError.Empty();
    }
    if (permitted && bytes && !bytes->empty())
    {
        if (m_bytes == bytes && !m_image.IsNull())
        {
            // Sequence, revalidation, transport failure and stale flags only
            // change the badge; matching pixels are never blanked or redecoded.
            changed = changed || !m_decodeError.IsEmpty();
            m_attemptedBytes = bytes; m_decodeError.Empty();
        }
        else if (m_attemptedBytes != bytes)
        {
            CImage replacement;
            m_attemptedBytes = bytes;
            if (DecodeApiPhotograph(*bytes, replacement, m_decodeError))
            {
                // Decode completely before swapping. A failed replacement keeps
                // only the prior bitmap for this exact same binding.
                m_image.Destroy(); m_image.Attach(replacement.Detach()); m_bytes = bytes;
            }
            changed = true;
        }
    }

    m_dataSource = valid ? snapshot->dataSource : CString();
    m_inspectionId = valid ? snapshot->inspectionId : CString();
    m_passageId = valid ? snapshot->passageId : std::optional<std::int64_t>();
    m_componentType = valid ? snapshot->componentType : CString();
    m_role = valid ? camera->role : CString();
    m_status = status; m_imageUrl = url; m_imageState = imageState;
    m_inspectedAt = valid ? camera->inspectedAt : CString(); m_reason = valid ? camera->reason : CString();
    m_missingPins = valid ? camera->missingPins : std::vector<int>();
    m_defectCodes = valid ? camera->defectCodes : std::vector<CString>();
    m_requestSequence = sequence; m_demo = demo; m_stale = stale;
    m_lastImage = !m_image.IsNull() && (stale || imageState != L"READY" || !bytes || m_bytes != bytes || !m_decodeError.IsEmpty());

    CString notice, badge;
    if (!valid) notice = L"이미지 대기";
    else if (local && stale) notice = L"현재 검사 무효화 · 이전 이미지 숨김";
    else if (status == L"NOT_REQUIRED" || status == L"NOT_APPLICABLE") notice = L"해당 없음 (N/A)";
    else if (status == L"PENDING") notice = L"검사 대기";
    else if (status == L"ERROR") notice = L"검사 오류";
    else if (!m_decodeError.IsEmpty()) notice = m_decodeError;
    else if ((!local && url.IsEmpty()) || imageState == L"NONE" || imageState == L"MISSING") notice = L"이미지 없음";
    else if (imageState == L"ERROR") notice = L"이미지 수신 실패";
    else if (m_image.IsNull()) notice = stale ? L"이미지 확인 불가" : L"이미지 수신 중";
    if (m_lastImage)
    {
        badge = stale ? L"마지막 이미지 · 최신 확인 불가" : !m_decodeError.IsEmpty() ? L"마지막 이미지 · 디코딩 오류" :
            imageState == L"MISSING" ? L"마지막 이미지 · 이미지 없음" : imageState == L"ERROR" ?
            L"마지막 이미지 · 수신 오류" : L"마지막 이미지 · 갱신 대기";
    }
    changed = changed || m_notice != notice || m_badge != badge;
    m_notice = notice; m_badge = badge;
    if (changed) Invalidate(FALSE);
}
void CHmiApiImage::DrawCanvas(CDC& target)
{
    CRect bounds; GetClientRect(bounds); if (bounds.IsRectEmpty()) return;
    CDC dc; dc.CreateCompatibleDC(&target); CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&target, bounds.Width(), bounds.Height()); auto old = dc.SelectObject(&bitmap);
    dc.FillSolidRect(bounds, Hmi::Video);
    CFont smallFont, normal; Hmi::Font(smallFont, 8); Hmi::Font(normal, 10, true);
    if (!m_image.IsNull())
    {
        const double scale = (std::max)(0.01, (std::min)(bounds.Width() / static_cast<double>(m_image.GetWidth()),
            bounds.Height() / static_cast<double>(m_image.GetHeight())));
        const int width = static_cast<int>(m_image.GetWidth() * scale), height = static_cast<int>(m_image.GetHeight() * scale);
        const int x = (bounds.Width() - width) / 2, y = (bounds.Height() - height) / 2;
        const int mode = dc.SetStretchBltMode(HALFTONE); m_image.Draw(dc, x, y, width, height); dc.SetStretchBltMode(mode);
    }
    if (m_image.IsNull() && !m_notice.IsEmpty())
        Hmi::Label(dc, m_notice, CRect(12, bounds.Height() / 3, bounds.right - 12, bounds.Height() * 2 / 3),
            normal, RGB(201, 214, 228), DT_CENTER | DT_VCENTER | DT_WORDBREAK);
    if (m_demo)
        Hmi::Label(dc, L"시험", CRect(8, 7, bounds.right - 8, 29),
            smallFont, RGB(242, 202, 125), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    if (!m_badge.IsEmpty())
    {
        CRect badge(0, (std::max)(0L, bounds.bottom - 28L), bounds.right, bounds.bottom);
        dc.FillSolidRect(badge, RGB(91, 34, 43));
        Hmi::Label(dc, m_badge, badge, smallFont, RGB(255, 229, 232), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    target.BitBlt(0, 0, bounds.Width(), bounds.Height(), &dc, 0, 0, SRCCOPY); dc.SelectObject(old);
}

CHmiPage::CHmiPage(UINT id,CDataManager& d,CCommandManager& c,CWnd* p)
    : CDialogEx(id,p),m_data(d),m_commands(c),m_white(Hmi::Panel),m_background(Hmi::Bg) {}
BEGIN_MESSAGE_MAP(CHmiPage,CDialogEx)
    ON_WM_PAINT()
    ON_MESSAGE(WM_PRINTCLIENT, &CHmiPage::OnPrintClient)
    ON_WM_SIZE()
    ON_WM_VSCROLL()
    ON_WM_MOUSEWHEEL()
    ON_WM_ERASEBKGND()
    ON_WM_CTLCOLOR()
END_MESSAGE_MAP()
BOOL CHmiPage::OnInitDialog()
{
    CDialogEx::OnInitDialog(); ModifyStyle(0,WS_CLIPCHILDREN|WS_CLIPSIBLINGS);
    Build(); Arrange(); Refresh(); return TRUE;
}
CHmiPage::Widget& CHmiPage::Register(std::unique_ptr<CWnd> w,CRect r,int points,bool bold)
{
    auto meta=std::make_unique<Widget>(); meta->window=std::move(w); meta->rect=r;
    meta->points=points; meta->bold=bold; meta->font=std::make_unique<CFont>();
    Hmi::Font(*meta->font,points,bold); meta->window->SetFont(meta->font.get());
    m_widgets.push_back(std::move(meta)); return *m_widgets.back();
}
CStatic& CHmiPage::Text(UINT id,const CString& s,CRect r,int pt,COLORREF color,bool bold)
{
    auto w=std::make_unique<CStatic>(); w->Create(s,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|SS_LEFT|SS_NOPREFIX|SS_CENTERIMAGE|SS_ENDELLIPSIS,r,this,id);
    auto& meta=Register(std::move(w),r,pt,bold); meta.color=color; return *static_cast<CStatic*>(meta.window.get());
}
CHmiButton& CHmiPage::Button(UINT id,const CString& s,CRect r,Hmi::Tone tone)
{
    auto w=std::make_unique<CHmiButton>(); w->tone=tone; w->Create(s,WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,r,this,id);
    auto& meta=Register(std::move(w),r,10,true); return *static_cast<CHmiButton*>(meta.window.get());
}
CListCtrl& CHmiPage::List(UINT id,CRect r,const std::vector<std::pair<CString,int>>& columns)
{
    auto w=std::make_unique<CListCtrl>(); w->Create(WS_CHILD|WS_VISIBLE|WS_TABSTOP|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS,r,this,id);
    w->SetExtendedStyle(LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER); w->SetBkColor(Hmi::Panel); w->SetTextBkColor(Hmi::Panel); w->SetTextColor(Hmi::Ink);
    for(size_t i=0;i<columns.size();++i) w->InsertColumn(static_cast<int>(i),columns[i].first,LVCFMT_LEFT,columns[i].second);
    auto& meta=Register(std::move(w),r,9); for(const auto& col:columns) meta.columns.push_back(col.second);
    return *static_cast<CListCtrl*>(meta.window.get());
}
CEdit& CHmiPage::Edit(UINT id,CRect r,bool multiline,bool verticallyCentered)
{
    std::unique_ptr<CStatic> frame;
    if (verticallyCentered && !multiline)
    {
        frame = std::make_unique<CHmiEditFrame>();
        // Draw the thin surround in the client area, so native paint and print
        // have the same white field and border without stock frame artifacts.
        frame->Create(L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | SS_LEFT,
            r, this, static_cast<UINT>(-1));
    }
    auto w=std::make_unique<CEdit>(); DWORD style=WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_CLIPSIBLINGS;
    if (!frame) style |= WS_BORDER;
    style|=multiline?ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN|WS_VSCROLL:ES_AUTOHSCROLL;
    w->Create(style,r,this,id); auto& meta=Register(std::move(w),r);
    meta.editFrame = std::move(frame);
    return *static_cast<CEdit*>(meta.window.get());
}
CComboBox& CHmiPage::Combo(UINT id,CRect r)
{
    auto w=std::make_unique<CComboBox>(); w->Create(WS_CHILD|WS_VISIBLE|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,r,this,id);
    auto& meta=Register(std::move(w),r); return *static_cast<CComboBox*>(meta.window.get());
}
CHmiInspectionView& CHmiPage::Image(UINT id,CRect r,const CString& v)
{
    auto w=std::make_unique<CHmiInspectionView>(); w->view=v;
    w->Create(L"",WS_CHILD|WS_VISIBLE|SS_NOTIFY,r,this,id);
    auto& meta=Register(std::move(w),r); return *static_cast<CHmiInspectionView*>(meta.window.get());
}
CHmiLiveView& CHmiPage::LiveImage(UINT id, CRect r, const CString& channel)
{
    auto window = std::make_unique<CHmiLiveView>(); window->channel = channel;
    window->Create(L"", WS_CHILD | WS_VISIBLE | SS_NOTIFY, r, this, id);
    auto& widget = Register(std::move(window), r);
    return *static_cast<CHmiLiveView*>(widget.window.get());
}
CHmiApiImage& CHmiPage::ApiImage(UINT id, CRect r, const CString& channel)
{
    auto window = std::make_unique<CHmiApiImage>(); window->channel = channel;
    window->Create(L"", WS_CHILD | WS_VISIBLE | SS_NOTIFY, r, this, id);
    auto& widget = Register(std::move(window), r);
    return *static_cast<CHmiApiImage*>(widget.window.get());
}
void CHmiPage::Panel(CRect r,const CString& title,const CString& source) { m_decorations.push_back({r,title,source,Hmi::Tone::Neutral,false}); }
void CHmiPage::Note(CRect r,const CString& text,Hmi::Tone t) { m_decorations.push_back({r,text,L"",t,true}); }
CWnd* CHmiPage::Control(UINT id) { return GetDlgItem(id); }
void CHmiPage::SetText(UINT id,const CString& s) { auto w=Control(id); if(w) { CString old; w->GetWindowText(old); if(old!=s) w->SetWindowText(s); } }
void CHmiPage::Enable(UINT id,bool value) { auto w=Control(id); if(w && !!w->IsWindowEnabled()!=value) w->EnableWindow(value); }
void CHmiPage::SetTone(UINT id,Hmi::Tone tone)
{
    for(auto& w:m_widgets) if(w->window->GetDlgCtrlID()==static_cast<int>(id))
    {
        if(auto button=dynamic_cast<CHmiButton*>(w->window.get())) { if(button->tone!=tone){button->tone=tone;button->Invalidate(FALSE);} }
        else if(!w->tinted||w->tone!=tone) { w->tinted=true;w->tone=tone;w->color=Hmi::Foreground(tone);w->brush.DeleteObject();w->brush.CreateSolidBrush(Hmi::Background(tone));w->window->Invalidate(); }
        break;
    }
}
void CHmiPage::Repaint() { Invalidate(FALSE); }
CSize CHmiPage::CanvasSize() const
{
    CRect client; GetClientRect(client);
    return {client.Width(), (std::max)(client.Height(), MinimumContentHeight())};
}
CRect CHmiPage::MapLayoutRect(CRect rect) const
{
    const CSize canvas = CanvasSize(), logical = LayoutSize();
    CRect result(MulDiv(rect.left, canvas.cx, logical.cx), MulDiv(rect.top, canvas.cy, logical.cy),
        MulDiv(rect.right, canvas.cx, logical.cx), MulDiv(rect.bottom, canvas.cy, logical.cy));
    result.OffsetRect(0, -m_scrollOffset);
    return result;
}
void CHmiPage::Arrange()
{
    if (m_arranging) return;
    m_arranging = true;
    struct Guard { bool& flag; ~Guard() { flag = false; } } guard{m_arranging};
    CRect r; GetClientRect(r); if(r.Width()<1||r.Height()<1) return;
    SCROLLINFO scroll{sizeof(scroll), SIF_RANGE | SIF_PAGE | SIF_POS};
    scroll.nMin = 0; scroll.nMax = (std::max)(r.Height(), ScrollContentHeight()) - 1;
    scroll.nPage = static_cast<UINT>(r.Height());
    m_scrollOffset = (std::max)(0, (std::min)(m_scrollOffset, scroll.nMax + 1 - r.Height()));
    scroll.nPos = m_scrollOffset; SetScrollInfo(SB_VERT, &scroll, TRUE);
    GetClientRect(r); const CSize canvas = CanvasSize();
    const CSize layout = LayoutSize();
    const double sx=canvas.cx/static_cast<double>(layout.cx),sy=canvas.cy/static_cast<double>(layout.cy);
    const double scale=(std::max)(0.9,(std::min)(1.0,(std::min)(sx,sy)));
    for(auto& w:m_widgets)
    {
        CRect target = MapLayoutRect(w->rect);
        Hmi::Font(*w->font,(std::max)(7.5,w->points*scale),w->bold); w->window->SetFont(w->font.get(),FALSE);
        if (w->editFrame)
        {
            w->editFrame->SetWindowPos(&CWnd::wndBottom, target.left, target.top,
                target.Width(), target.Height(), SWP_NOACTIVATE);
            CClientDC dc(w->window.get()); auto previous = dc.SelectObject(w->font.get());
            TEXTMETRIC metrics{}; dc.GetTextMetrics(&metrics); dc.SelectObject(previous);
            // Keep the native edit exactly one text line high, centered in its field.
            // This preserves selection, scrolling, IME and EN_CHANGE on the original ID.
            const int height = (std::max)(1, (std::min)(target.Height() - 2,
                static_cast<int>(metrics.tmHeight) + 2));
            target.DeflateRect((std::max)(3, static_cast<int>(5 * sx)), 0);
            target.top += (target.Height() - height) / 2;
            target.bottom = target.top + height;
        }
        if (auto* combo = dynamic_cast<CComboBox*>(w->window.get()))
        {
            combo->SetItemHeight(-1, 24); combo->SetItemHeight(0, 24);
        }
        w->window->MoveWindow(target,FALSE);
        if (w->editFrame)
        {
            // The input is a sibling of its visual field, above that field.
            // Explicit order also keeps native WM_PRINT and resize redraw clean.
            w->window->SetWindowPos(&CWnd::wndTop, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            w->editFrame->Invalidate(FALSE);
        }
        if(!w->columns.empty()) for(size_t i=0;i<w->columns.size();++i) static_cast<CListCtrl*>(w->window.get())->SetColumnWidth(static_cast<int>(i),static_cast<int>(w->columns[i]*sx));
    }
    ArrangeContent();
    RedrawWindow(nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
void CHmiPage::OnSize(UINT t,int x,int y) { CDialogEx::OnSize(t,x,y); if(GetSafeHwnd()) Arrange(); }
void CHmiPage::OnVScroll(UINT code, UINT position, CScrollBar* bar)
{
    if (bar) { CDialogEx::OnVScroll(code, position, bar); return; }
    CRect client; GetClientRect(client);
    int next = m_scrollOffset;
    switch (code)
    {
    case SB_LINEUP: next -= 40; break;
    case SB_LINEDOWN: next += 40; break;
    case SB_PAGEUP: next -= client.Height() - 40; break;
    case SB_PAGEDOWN: next += client.Height() - 40; break;
    case SB_TOP: next = 0; break;
    case SB_BOTTOM: next = ScrollContentHeight() - client.Height(); break;
    case SB_THUMBTRACK: case SB_THUMBPOSITION:
    { SCROLLINFO info{sizeof(info), SIF_TRACKPOS}; GetScrollInfo(SB_VERT, &info); next = info.nTrackPos; break; }
    default: return;
    }
    m_scrollOffset = (std::max)(0, (std::min)(next, ScrollContentHeight() - client.Height()));
    Arrange();
}
BOOL CHmiPage::OnMouseWheel(UINT flags, short delta, CPoint point)
{
    CRect client; GetClientRect(client);
    if (ScrollContentHeight() <= client.Height()) return CDialogEx::OnMouseWheel(flags, delta, point);
    // Native combo/list/editor wheel behavior belongs to the focused control.
    CWnd* focus = GetFocus();
    if (focus && (focus->IsKindOf(RUNTIME_CLASS(CComboBox)) || focus->IsKindOf(RUNTIME_CLASS(CListCtrl))))
        return CDialogEx::OnMouseWheel(flags, delta, point);
    m_scrollOffset += delta > 0 ? -80 : 80;
    Arrange(); return TRUE;
}
BOOL CHmiPage::OnEraseBkgnd(CDC*) { return TRUE; }
HBRUSH CHmiPage::OnCtlColor(CDC* dc,CWnd* wnd,UINT type)
{
    CDialogEx::OnCtlColor(dc,wnd,type); dc->SetTextColor(Hmi::Ink); dc->SetBkColor(Hmi::Panel);
    for(auto& w:m_widgets) if(w->window->GetSafeHwnd()==wnd->GetSafeHwnd())
    {
        if (!w->tinted && type == CTLCOLOR_STATIC)
        {
            bool insidePanel = false;
            for (const auto& decoration : m_decorations)
                if (decoration.rect.PtInRect(w->rect.CenterPoint())) { insidePanel = true; break; }
            if (!insidePanel)
            {
                dc->SetTextColor(w->color); dc->SetBkColor(Hmi::Bg);
                return static_cast<HBRUSH>(m_background.GetSafeHandle());
            }
        }
        dc->SetTextColor(w->color); dc->SetBkColor(w->tinted?Hmi::Background(w->tone):Hmi::Panel);
        return w->tinted?static_cast<HBRUSH>(w->brush.GetSafeHandle()):static_cast<HBRUSH>(m_white.GetSafeHandle());
    }
    return static_cast<HBRUSH>(m_white.GetSafeHandle());
}
void CHmiPage::OnPaint() { CPaintDC dc(this); DrawCanvas(dc); }
LRESULT CHmiPage::OnPrintClient(WPARAM w, LPARAM) { CDC dc; dc.Attach(reinterpret_cast<HDC>(w)); DrawCanvas(dc); dc.Detach(); return 0; }
void CHmiPage::DrawCanvas(CDC& target)
{ CRect rc;GetClientRect(rc);if(rc.IsRectEmpty())return;
    CDC dc;dc.CreateCompatibleDC(&target);CBitmap bitmap;bitmap.CreateCompatibleBitmap(&target,rc.Width(),rc.Height());auto old=dc.SelectObject(&bitmap);
    const CSize layout=LayoutSize(), canvas=CanvasSize();
    dc.FillSolidRect(rc,Hmi::Bg); double sx=canvas.cx/static_cast<double>(layout.cx),sy=canvas.cy/static_cast<double>(layout.cy);
    const double scale=(std::max)(0.9,(std::min)(1.0,(std::min)(sx,sy)));
    CFont title,smallFont;Hmi::Font(title,9.5*scale,true);Hmi::Font(smallFont,8.5*scale);
    for(const auto& panel:m_decorations)
    {
        CRect r = MapLayoutRect(panel.rect);
        dc.FillSolidRect(r,panel.note?Hmi::Background(panel.tone):Hmi::Panel);dc.Draw3dRect(r,Hmi::Line,Hmi::Line);
        if(panel.note) { r.DeflateRect(static_cast<int>(10*sx),static_cast<int>(6*sy));Hmi::Label(dc,panel.title,r,smallFont,Hmi::Foreground(panel.tone),DT_LEFT|DT_TOP|DT_WORDBREAK); }
        else
        {
            CRect header=r;header.bottom=header.top+static_cast<int>(38*sy);dc.FillSolidRect(header,RGB(248,250,252));
            dc.FillSolidRect(header.left,header.bottom-1,header.Width(),1,Hmi::Line);header.DeflateRect(static_cast<int>(12*sx),0);
            CRect left=header;left.right=left.left+static_cast<int>(header.Width()*.65);Hmi::Label(dc,panel.title,left,title,Hmi::Ink);
            CRect right=header;right.left=left.right;Hmi::Label(dc,panel.source,right,smallFont,Hmi::Muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        }
    }
    target.BitBlt(0,0,rc.Width(),rc.Height(),&dc,0,0,SRCCOPY);dc.SelectObject(old);
}



