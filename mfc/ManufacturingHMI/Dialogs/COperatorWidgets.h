#pragma once
#include "HmiTheme.h"
#include "../Models/QualityStatus.h"

// Display-only controls. Process highlights require a fresh MCU report;
// quality values require an accepted aggregate, never per-frame inference.
class COperatorProcessFlow : public CStatic
{
public:
    void SetState(const MachineStatus& machine);
    int ActiveStep() const { return m_active; }
    CString StateText() const { return m_state; }
private:
    int m_active = -1;
    CString m_state = L"상태 확인 불가";
    void DrawCanvas(CDC& target);
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    DECLARE_MESSAGE_MAP()
};

class COperatorQualityCard : public CStatic
{
public:
    void SetCard(const QualityCard& card);
    const QualityCard& Card() const { return m_card; }
private:
    QualityCard m_card;
    void DrawCanvas(CDC& target);
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    DECLARE_MESSAGE_MAP()
};
