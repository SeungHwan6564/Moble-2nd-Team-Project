#pragma once
#include "HmiTheme.h"
#include "../Communication/CSerialManager.h"
#include "../Communication/CApiClient.h"
#include "../Communication/CWorkOrderClient.h"

class CManualDlg;
#ifdef MOBLE_PC_INTEGRATION
class CVisionIntegration;
#endif
class CJobRecipeDlg;
class CAlarmDlg;
class CAdvancedMcuDlg;

class CConfigDlg : public CHmiPage
{
public:
    CConfigDlg(CDataManager& data, CCommandManager& commands, CWnd* parent = nullptr);
    ~CConfigDlg() override;
    CSize LayoutSize() const override { return {1660, 740}; }
    int MinimumContentHeight() const override {return 740;}
    CString CameraConnectionState(const CString& channel) const;
    void Build() override;
    void Refresh() override;
    void PumpSerial();
    void CloseSerial();
    void RefreshPorts();
    CString ServerUrl() const;
    CString InspectionPath() const { return L"/api/v1/mfc/inspections/latest"; }
    std::int64_t RequestedPassage() const;
private:
    enum ControlId : UINT
    {
        ComPort = 2400, BaudRate = 2401, McuState = 2402,
        McuConnect = 2403, McuDisconnect = 2404, McuFeedback = 2405,
        ApiBase = 2407, ApiState = 2408, ApiTest = 2410, ApiFeedback = 2411,
        QueryNotice = 2413, ApiError=2430, McuResponse=2431,
        CameraTopState = 2420, CameraLeftState = 2421, CameraRightState = 2422,
        CameraTopInfo = 2423, CameraLeftInfo = 2424, CameraRightInfo = 2425,
        ManualHostNotice = 2426,
        OpenJob = 2470, OpenAlarms = 2471, RescanPorts = 2472,
        SessionRegister=2480, HomeOne, HomeTwo, BenchMode, LiveMode, VerifyEmpty, ResumeRun, ClearCycle
    };
    CString m_mcuFeedback;
    CString m_apiFeedback;
    CSerialManager m_serial;
    CWorkOrderClient m_workOrders;
    CString m_workBase;
    void PumpWorkOrders();
#ifdef MOBLE_PC_INTEGRATION
    std::unique_ptr<CVisionIntegration> m_vision;
#endif
    std::unique_ptr<CManualDlg> m_manual;
    std::unique_ptr<CJobRecipeDlg> m_jobDialog;
    std::unique_ptr<CAlarmDlg> m_alarmDialog;
    std::unique_ptr<CAdvancedMcuDlg> m_advanced;
    afx_msg void OnOperatorAction(UINT id);
    afx_msg LRESULT OnCompactManualRequest(WPARAM,LPARAM);
    afx_msg LRESULT OnAdvancedCommand(WPARAM,LPARAM);
    afx_msg void OnQueryAccepted();
    afx_msg void OnQueryCancelled();
    afx_msg void OnApiStop();
    int m_querySelection=0;
    bool m_hasPorts = false;
    ULONGLONG m_lastSerialPoll = 0;
    void ArrangeManual();
    void ArrangeContent() override {ArrangeManual();}
    afx_msg void OnApiUrlChanged();
    void RefreshCameras();
    void NotifyParent();
    afx_msg void OnMcuConnect();
    afx_msg void OnMcuDisconnect();
    afx_msg void OnApiTest();
    afx_msg void OnOpenJob();
    afx_msg void OnOpenAlarms();
    afx_msg void OnRescanPorts();
    afx_msg void OnPrepare(UINT id);
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg LRESULT OnManualChanged(WPARAM, LPARAM);
    DECLARE_MESSAGE_MAP()
};
