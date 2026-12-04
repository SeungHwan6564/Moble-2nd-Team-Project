#pragma once
#include "HmiTheme.h"

// MCU owns the process sequence, outputs, and final interlock decision.
class CManualDlg : public CHmiPage
{
public:
    CManualDlg(CDataManager& data, CCommandManager& commands, CWnd* parent = nullptr);
    CSize LayoutSize() const override { return {1660, m_compact?224:348}; }
    void UseCompactLayout(){m_compact=true;}
    void SetCompactConfirmation(bool value){m_compactConfirmed=value;}
    bool ManualConfirmed() const {return m_manualConfirmed;}
    void Build() override;
    void Refresh() override;

protected:
    bool m_compact=false,m_compactConfirmed=false;
    void BuildCompact();void RefreshCompact();void OnCompactAction(UINT);bool CompactEnabled(UINT) const;
    enum : UINT
    {
        IdMode = 2100,
        IdModeHint = 2101,
        IdMainState = 2108,
        IdAuxState = 2109,
        IdServoState = 2110,
        IdPhase = 2117,
        IdAck = 2118,
        IdReportedStatus = 2119,
        IdReason = 2120,
        IdNotice = 2122,
        IdRequestManual = 2160,
        IdRequestAuto,
        IdMainRun,
        IdMainStop,
        IdAuxForward,
        IdAuxReverse,
        IdAuxStop,
        IdServo1,
        IdServo2,
        IdServo3
    };
    enum : UINT { MainPwm=2170, MainMs, AuxPwm, AuxMs, Angle1, Angle2, Angle3, StepFirst=2180 };
    bool m_manualConfirmed=false;
    std::uint64_t m_manualGeneration=0;
    bool ReadNumber(UINT id,int low,int high,int& value) const;
    void SubmitManual(const CString& payload,int firstAxis=-1);

    afx_msg void OnManualAction(UINT id);
    DECLARE_MESSAGE_MAP()
};
