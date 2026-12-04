#pragma once
#include "resource.h"
#include "Dialogs/HmiTheme.h"
#include "Communication/CInspectionReader.h"
#include "Communication/CQualityReader.h"
#include "Communication/CCameraFrameInbox.h"
#include "Dialogs/CCameraPreviewDlg.h"
#include "Dialogs/CQualityAlertDlg.h"
#include <array>
#include "Core/CInspectionWorker.h"

class CManufacturingHMIDlg : public CDialogEx
{
public:
    CManufacturingHMIDlg(CWnd* parent = nullptr, bool preview = false);
    enum { IDD = IDD_MANUFACTURINGHMI_DIALOG };
    std::shared_ptr<CCameraFrameInbox> GetCameraFrameInbox() const { return m_liveFrames; }
    std::shared_ptr<CCameraFrameInbox> LiveFrameInbox() const { return m_liveFrames; }
    void SetInspectionHandler(CInspectionWorker::Handler handler, unsigned timeoutMs=5000);
protected:
    BOOL OnInitDialog() override;
    void OnOK() override {}
    void OnCancel() override;
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    afx_msg HBRUSH OnCtlColor(CDC*, CWnd*, UINT);
    afx_msg void OnSize(UINT, int, int);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO*);
    afx_msg void OnTimer(UINT_PTR);
    afx_msg void OnDestroy();
    afx_msg void OnNavigate(UINT);
    afx_msg LRESULT OnOperatorAction(WPARAM,LPARAM);
    afx_msg void OnStart();
    afx_msg void OnStop();
    afx_msg LRESULT OnDataChanged(WPARAM, LPARAM);
    afx_msg LRESULT OnApiReadRequested(WPARAM, LPARAM);
    afx_msg LRESULT OnApiReadStopped(WPARAM, LPARAM);
    afx_msg LRESULT OnCameraPreviewRequested(WPARAM, LPARAM);
    afx_msg LRESULT OnQualityDetailsRequested(WPARAM, LPARAM);
    afx_msg LRESULT OnRecentRefreshRequested(WPARAM,LPARAM);
    afx_msg LRESULT OnInspectionBrowseRequested(WPARAM, LPARAM);
    DECLARE_MESSAGE_MAP()
private:
    friend class CHmiUiSmokeApp;
    bool m_preview = false, m_ready = false;
    int m_page = 0;
    CDataManager m_data;
    CCommandManager m_commands;
    std::unique_ptr<CInspectionReader> m_apiReader;
    std::unique_ptr<CInspectionWorker> m_inspectionWorker;
    CInspectionWorker::Handler m_inspectionHandler;
    unsigned m_inspectionTimeoutMs=5000;
    void PumpInspection();
    std::unique_ptr<CQualityReader> m_qualityReader;
    std::uint64_t m_qualityGeneration = 0;
    CString m_qualitySourceUrl;
    std::shared_ptr<CCameraFrameInbox> m_liveFrames = std::make_shared<CCameraFrameInbox>();
    std::unique_ptr<CCameraPreviewDlg> m_cameraPreview;
    std::unique_ptr<CQualityAlertDlg> m_qualityDialog;
    // Alarm/Job/Recipe classes and resources remain in the project.
    // The normal operator interface creates only these two pages.
    std::array<std::unique_ptr<CHmiPage>, 3> m_pages;
    std::array<CHmiButton, 3> m_navigation;
    CHmiButton m_start, m_stop;
    CStatic m_mark, m_title, m_subtitle, m_jobLabel, m_jobValue;
    CStatic m_recipeLabel, m_recipeValue, m_demo, m_pageTitle, m_pageDescription;
    CStatic m_sideState, m_sideNotice, m_footer, m_clock, m_clockLabel;
    std::array<CStatic, 6> m_statusLabels, m_statusValues;
    std::array<Hmi::Tone, 6> m_statusTones{};
    CFont m_titleFont, m_font, m_boldFont, m_captionFont;
    CBrush m_navyBrush, m_headerBrush, m_whiteBrush, m_toolbarBrush, m_backgroundBrush;
    HICON m_icon = nullptr;
    void Arrange();
    void Refresh();
    void SwitchPage(int);
    void DrawCanvas(CDC&);
    void DrainApiEvents();
    CRecentInspectionReader m_recentReader;
    std::uint64_t m_recentGeneration=1;
    ULONGLONG m_recentLastPoll=0;
    bool m_recentForce=false,m_recentWantLatest=false;
    unsigned m_recentTimeoutMs=3000;
    void PumpRecentInspections();
    void PrepareRecentConnection(const CString&);
    void ApplyRecentEvent(const RecentInspectionEvent&);
    void OnRecentRefresh();
    void StartInspectionLookup(const CString& url, const CString& path, bool keepServerState = false);
    void DrainQualityEvents();
    bool RequestQualityAck(const CString& alertId);
    void PumpQualityNotifications();
};
