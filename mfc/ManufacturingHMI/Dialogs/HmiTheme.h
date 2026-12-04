#pragma once
#include "afxdialogex.h"
#include "../Core/CDataManager.h"
#include "../Core/CCommandManager.h"
#include "../Models/CameraFrame.h"
#include "../Models/ApiInspection.h"
#include <memory>
#include <vector>
#include <atlimage.h>

namespace Hmi
{
inline constexpr COLORREF Bg = RGB(241, 244, 248), Panel = RGB(255, 255, 255);
inline constexpr COLORREF Ink = RGB(36, 51, 72), Muted = RGB(110, 128, 148);
inline constexpr COLORREF Navy = RGB(24, 46, 73), Blue = RGB(41, 110, 167);
inline constexpr COLORREF Header = RGB(27, 56, 88), NavSelected = RGB(45, 85, 129);
inline constexpr COLORREF Toolbar = RGB(232, 240, 249), Video = RGB(11, 19, 31);
inline constexpr COLORREF Green = RGB(22, 132, 92), Red = RGB(191, 65, 74);
inline constexpr COLORREF Amber = RGB(159, 111, 28), Line = RGB(217, 226, 236);
enum class Tone { Neutral, Blue, Green, Red, Amber };
COLORREF Foreground(Tone tone);
COLORREF Background(Tone tone);
void Font(CFont& font, double points, bool bold = false);
void Label(CDC& dc, const CString& text, CRect rect, CFont& font, COLORREF color,
    UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

class CHmiButton : public CButton
{
public:
    Hmi::Tone tone = Hmi::Tone::Neutral;
    bool selected = false;
    bool navigation = false;
    bool outlined = false;
    bool retainSelectionWhenDisabled = false;
    void SetNotificationCount(unsigned count, bool atLimit = false);
    unsigned NotificationCount() const { return m_notificationCount; }
    bool NotificationCountAtLimit() const { return m_notificationCountAtLimit; }
    void DrawItem(LPDRAWITEMSTRUCT item) override;
private:
    unsigned m_notificationCount = 0;
    bool m_notificationCountAtLimit = false;
};

// A painted field surround only; the input remains a native single-line CEdit.
class CHmiEditFrame final : public CStatic
{
    void DrawCanvas(CDC&);
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    DECLARE_MESSAGE_MAP()
};

// Display-only consumer of the capture module's immutable encoded frames.
// It never opens a camera, finalizes an inspection, counts, saves or sends commands.
class CHmiLiveView : public CStatic
{
public:
    CString channel;
    void SetFrame(const CameraFrameSnapshot* frame, bool applicable, ULONGLONG nowTick);
    bool HasLoadedFrame() const { return !m_image.IsNull(); }
    bool IsFrameFresh() const { return m_fresh; }
    unsigned long long Sequence() const { return m_sequence; }
private:
    CImage m_image;
    std::shared_ptr<const std::vector<BYTE>> m_bytes;
    std::vector<CRect> m_overlays;
    unsigned long long m_sequence = 0;
    bool m_fresh = false, m_demo = false, m_applicable = true;
    CString m_notice;
    void DrawCanvas(CDC&);
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    DECLARE_MESSAGE_MAP()
};

class CHmiInspectionView : public CStatic
{
public:
    CString view, product, status;
    void SetResult(const CString& productType, const CString& result);
    void SetFrame(const CString& inspectionId, const CString& productType,
        const CString& result, const CString& localPath, const CString& imageInspectionId,
        bool allowDemo = false);
    void SetDefectRegions(const std::vector<CRect>& regions);
    bool HasLoadedImage() const { return !m_image.IsNull(); }
    CString BoundInspectionId() const { return m_inspectionId; }
private:
    CImage m_image;
    CString m_inspectionId, m_path, m_imageInspectionId, m_imageNotice;
    bool m_demo = false;
    std::vector<CRect> m_regions;
protected:
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    void DrawCanvas(CDC&);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    DECLARE_MESSAGE_MAP()
};

// Downloaded still image for one channel in one API inspection bundle.
// This display never opens a camera or affects equipment/counting/storage.
class CHmiApiImage : public CStatic
{
public:
    CString channel;
    void SetInspection(const ApiInspectionSnapshot* snapshot, const ApiCameraResult* camera,
        std::uint64_t requestSequence, bool stale);
    bool HasLoadedImage() const { return !m_image.IsNull(); }
    CString BoundInspectionId() const { return m_inspectionId; }
    CString DecodeError() const { return m_decodeError; }
    bool IsLastImage() const { return !m_image.IsNull() && m_lastImage; }
    HBITMAP LoadedBitmap() const { return m_image.IsNull() ? nullptr : static_cast<HBITMAP>(m_image); }
private:
    CImage m_image;
    std::shared_ptr<const std::vector<BYTE>> m_bytes, m_attemptedBytes;
    CString m_dataSource, m_inspectionId, m_componentType, m_role;
    std::optional<std::int64_t> m_passageId;
    CString m_status, m_imageState, m_imageUrl, m_inspectedAt, m_reason;
    std::vector<int> m_missingPins;
    std::vector<CString> m_defectCodes;
    CString m_notice, m_decodeError, m_badge;
    std::uint64_t m_requestSequence = 0;
    bool m_demo = false, m_stale = false, m_lastImage = false;
    void DrawCanvas(CDC&);
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    DECLARE_MESSAGE_MAP()
};

// Child Dialogs keep their native CButton/CListCtrl/CEdit controls. Logical rectangles
// are scaled on resize, so the layout remains readable across landscape monitors.
class CHmiPage : public CDialogEx
{
public:
    CHmiPage(UINT templateId, CDataManager& data, CCommandManager& commands, CWnd* parent = nullptr);
    virtual void Build() {}
    virtual void Refresh() {}
    virtual CSize LayoutSize() const { return CSize(1420, 640); }
    virtual int MinimumContentHeight() const { return 0; }
    CSize CanvasSize() const;
    virtual int ScrollContentHeight() const { return static_cast<int>(CanvasSize().cy); }
    virtual CRect MapLayoutRect(CRect rect) const;
    int ScrollOffset() const { return m_scrollOffset; }
protected:
    virtual void ArrangeContent() {}
    CDataManager& m_data;
    CCommandManager& m_commands;
    CStatic& Text(UINT id, const CString&, CRect, int points = 10,
        COLORREF color = Hmi::Ink, bool bold = false);
    CHmiButton& Button(UINT id, const CString&, CRect, Hmi::Tone tone = Hmi::Tone::Neutral);
    CListCtrl& List(UINT id, CRect, const std::vector<std::pair<CString, int>>& columns);
    CEdit& Edit(UINT id, CRect, bool multiline = false, bool verticallyCentered = false);
    CComboBox& Combo(UINT id, CRect);
    CHmiInspectionView& Image(UINT id, CRect, const CString& view);
    CHmiLiveView& LiveImage(UINT id, CRect, const CString& channel);
    CHmiApiImage& ApiImage(UINT id, CRect, const CString& channel);
    void Panel(CRect, const CString& title, const CString& source = L"");
    void Note(CRect, const CString&, Hmi::Tone tone = Hmi::Tone::Neutral);
    void SetText(UINT id, const CString&);
    void Enable(UINT id, bool);
    CWnd* Control(UINT id);
    void SetTone(UINT id, Hmi::Tone);
    void Repaint();
    BOOL OnInitDialog() override;
    void OnOK() override {}
    void OnCancel() override {}
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    void DrawCanvas(CDC&);
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnVScroll(UINT, UINT, CScrollBar*);
    afx_msg BOOL OnMouseWheel(UINT, short, CPoint);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    afx_msg HBRUSH OnCtlColor(CDC*, CWnd*, UINT);
    DECLARE_MESSAGE_MAP()
private:
    struct Widget
    {
        std::unique_ptr<CWnd> window;
        CRect rect;
        std::unique_ptr<CFont> font;
        int points = 10;
        bool bold = false;
        COLORREF color = Hmi::Ink;
        Hmi::Tone tone = Hmi::Tone::Neutral;
        bool tinted = false;
        CBrush brush;
        std::vector<int> columns;
        // Single-line editing remains native; only its surrounding field is taller.
        std::unique_ptr<CStatic> editFrame;
    };
    struct Decoration { CRect rect; CString title, source; Hmi::Tone tone; bool note; };
    std::vector<std::unique_ptr<Widget>> m_widgets;
    std::vector<Decoration> m_decorations;
    CBrush m_white, m_background;
    int m_scrollOffset = 0;
    bool m_arranging = false;
    Widget& Register(std::unique_ptr<CWnd>, CRect, int points = 10, bool bold = false);
    void Arrange();
};


