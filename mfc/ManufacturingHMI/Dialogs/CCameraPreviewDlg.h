#pragma once
#include "afxdialogex.h"
#include "../Core/CDataManager.h"
#include "HmiTheme.h"
#include "../Communication/CCameraFrameInbox.h"

// Single-camera or three-camera split preview of shared immutable capture frames.
// Each canvas is 4:3; API inspection still images are never reused here.
class CCameraPreviewDlg : public CDialogEx
{
public:
    CCameraPreviewDlg(CDataManager& data, CWnd* parent = nullptr);
    void Open(bool activate = true);
    void SetFrameInbox(std::shared_ptr<CCameraFrameInbox> inbox) { m_frameInbox = std::move(inbox); }
    void RefreshState();
    CString SelectedCamera() const;
    bool SplitView() const { return m_splitView; }
protected:
    BOOL OnInitDialog() override;
    void DoDataExchange(CDataExchange*) override;
    void OnOK() override {}
    void OnCancel() override;
    afx_msg void OnClose();
    afx_msg void OnTimer(UINT_PTR);
    afx_msg void OnShowWindow(BOOL, UINT);
    afx_msg void OnCameraChanged();
    afx_msg void OnCameraAccepted();
    afx_msg void OnCameraCancelled();
    afx_msg void OnViewChanged();
    afx_msg void OnViewAccepted();
    afx_msg void OnViewCancelled();
    afx_msg void OnSize(UINT, int, int);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO*);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    afx_msg void OnCloseButton();
    afx_msg HBRUSH OnCtlColor(CDC*, CWnd*, UINT);
    DECLARE_MESSAGE_MAP()
private:
    CWnd* m_owner = nullptr;
    CDataManager& m_data;
    std::shared_ptr<CCameraFrameInbox> m_frameInbox;
    CComboBox m_camera, m_viewMode;
    CHmiLiveView m_video, m_videoLeft, m_videoRight;
    CStatic m_connection, m_reception;
    CStatic m_connectionLeft, m_receptionLeft, m_connectionRight, m_receptionRight;
    CStatic m_titles[3];
    CFont m_font, m_titleFont;
    CBrush m_background, m_videoBackground;
    COLORREF m_connectionColors[3] = { Hmi::Red, Hmi::Red, Hmi::Red };
    int m_selectedCamera = 0;
    bool m_timerActive = false, m_splitView = false;
    void Arrange();
    void FitWorkArea();
    void ReleaseFrames();
};

