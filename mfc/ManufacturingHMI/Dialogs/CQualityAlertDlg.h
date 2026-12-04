#pragma once
#include "afxdialogex.h"
#include "../Core/CQualityMonitor.h"
#include "../resource.h"
#include <functional>
#include <vector>

// Modeless quality notices never disable the main STOP or change equipment.
class CQualityAlertDlg final : public CDialogEx
{
public:
    CQualityAlertDlg(CQualityMonitor& quality, CWnd* owner);
    void Open(bool activate = true);
    void ShowNotice(const QualityNotice&, bool activate = true);
    void Refresh();
    void SetAcknowledgeHandler(std::function<bool(const CString&)> handler);
protected:
    BOOL OnInitDialog() override;
    void OnOK() override {}
    void OnCancel() override;
    afx_msg void OnClose();
    afx_msg void OnAcknowledge();
    afx_msg void OnSelection(NMHDR*, LRESULT*);
    afx_msg BOOL OnEraseBkgnd(CDC*);
    afx_msg LRESULT OnPrintClient(WPARAM, LPARAM);
    afx_msg HBRUSH OnCtlColor(CDC*, CWnd*, UINT);
    DECLARE_MESSAGE_MAP()
private:
    CQualityMonitor& m_quality;
    CWnd* m_owner;
    CListCtrl m_list;
    CString m_selected;
    std::vector<CString> m_rowIds;
    std::function<bool(const CString&)> m_acknowledge;
    bool m_rebuilding = false;
    CBrush m_background{RGB(241,244,248)};
};
