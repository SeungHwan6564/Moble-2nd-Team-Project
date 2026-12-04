#pragma once
#include "HmiTheme.h"
#include "COperatorWidgets.h"
#include <array>

class CMonitoringDlg : public CHmiPage
{
public:
    CMonitoringDlg(CDataManager&, CCommandManager&, CWnd* parent = nullptr);
    CSize LayoutSize() const override { return CSize(1660, 1060); }
    int MinimumContentHeight() const override { return 900; }
    int ScrollContentHeight() const override { return MapLayoutRect({0,1060,0,1060}).bottom + ScrollOffset(); }
    CString RequestedInspectionPath() const { return m_requestedInspectionPath; }
    static bool PassagePath(const CString& input, CString& path, CString& error);
    void Build() override;
    void Refresh() override;
    BOOL PreTranslateMessage(MSG* message) override;
private:
    friend class CHmiUiSmokeApp;
    friend class COperatorUiTestApp;
    enum : UINT
    {
        InspectionTitle = 2007, InspectionNote = 2008, FinalResult = 2009,
        TopImage = 2011, LeftImage = 2012, RightImage = 2013,
        CountTotal = 2017, CountPass = 2018, CountDefect = 2019,
        CountHold = 2020, Detail = 2021, MachineTitle = 2070,
        RouteStatus = 2072, CounterSource = 2074,
        CameraStateFirst = 2090, CameraProcessFirst = 2093,
        Product = 2096, MissingPins = 2097, Discharge = 2098,
        ReadinessReason = 2100, OutputStates = 2101, SideEstimate = 2102,
        SaveLocal = 2103, SendServer = 2104, SaveDatabase = 2105,
        StorageReceipt = 2106, FlowStatus = 2130,
        CountSummary = 2131, QualityStatus = 2132,
        PreviewCamera = 2140, QualityDetails = 2141,
        ResultLabelFirst = 2160,
        PassageInput = 2690, PassageQuery = 2691, LatestQuery = 2692,
        BrowseNotice = 2693, PassageLabel = 2694, CurrentInspection = 2698
    };
    COperatorProcessFlow m_flow;
    CBrush m_flowHeaderBackground{RGB(248, 250, 252)};
    std::array<COperatorQualityCard, 3> m_qualityCards;
    CToolTipCtrl m_resultTips;
    CString m_requestedInspectionPath = L"/api/v1/mfc/inspections/latest";
    CString m_historyNotice;
    // Display selection only. HTTP list connection and MCU/inspection ownership
    // are independent; opening a DB connection never hides current evidence.
    bool m_showCurrentInspection = true;
    MegaRequestContext m_seenCurrentPassage; // 화면 표시용 기억값. MCU 명령/검사 소유권과 무관하다.
    void SetResultValue(UINT id, const CString& value);
    CRect MapLayoutRect(CRect rect) const override;
    afx_msg void OnOperatorAction(UINT);
    afx_msg void OnRetryUploads();
    bool m_updatingRecent=false;
    std::uint64_t m_recentRenderedRevision=~std::uint64_t(0);
    void RefreshRecentList();
    afx_msg void OnRecentSelection(NMHDR*,LRESULT*);
    afx_msg void OnRecentRefresh();
    afx_msg void OnRecentInfoTip(NMHDR*,LRESULT*);
    void ArrangeWidgets();
    void ArrangeContent() override { ArrangeWidgets(); }
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg HBRUSH OnCtlColor(CDC*, CWnd*, UINT);
    afx_msg void OnPreviewCamera();
    afx_msg void OnQualityDetails();
    afx_msg void OnBrowsePassage();
    afx_msg void OnBrowseLatest();
    afx_msg void OnShowCurrentInspection();
    afx_msg void OnPassageChanged();
    DECLARE_MESSAGE_MAP()
};
