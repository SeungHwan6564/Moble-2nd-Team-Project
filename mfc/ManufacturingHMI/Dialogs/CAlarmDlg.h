#pragma once
#include "afxdialogex.h"
#include "../Core/CDataManager.h"

class CAlarmDlg : public CDialogEx
{
public:
    enum { IDD = 133 };
    enum ControlId : UINT
    {
        Fault = 2630, Code = 2631, Alerts = 2632, Acknowledge = 2633,
        Note = 2634, Record = 2635, Detail = 2636, Availability = 2637,
        Reason = 2638, Close = 2639
    };
    CAlarmDlg(CDataManager&, CWnd* parent = nullptr);
    void Open(bool activate = true);
    void Refresh();
protected:
    BOOL OnInitDialog() override;
    void OnOK() override {}
    void OnCancel() override;
    afx_msg void OnAcknowledge();
    afx_msg void OnRecord();
    afx_msg void OnSelection(NMHDR*, LRESULT*);
    afx_msg void OnTimer(UINT_PTR);
    afx_msg void OnDestroy();
    afx_msg void OnCloseButton();
    afx_msg void OnClose();
    DECLARE_MESSAGE_MAP()
private:
    CDataManager& m_data;
    CWnd* m_owner = nullptr;
    CListCtrl m_list;
    bool m_rebuilding = false;
    CString m_selectedId, m_selectedCreatedAt, m_selectedInspection;
    CString m_feedback;
    const QualityAlert* Selected() const;
    bool SourceAvailable() const;
    void RefreshSelection();
};
