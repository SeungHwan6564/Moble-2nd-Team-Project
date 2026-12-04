#pragma once
#include "afxdialogex.h"
#include "../Core/CCommandManager.h"
class CManualDlg;
class CAdvancedMcuDlg : public CDialogEx {
public:
    CAdvancedMcuDlg(CDataManager&,CCommandManager&,CWnd*);
    ~CAdvancedMcuDlg() override;
    void Open(bool activate=true);
    void Refresh();
    void OpenManual(UINT action);
    bool ManualConfirmed() const;
protected:
    BOOL OnInitDialog() override;
    BOOL OnCommand(WPARAM,LPARAM) override;
    void OnOK() override {}
    void OnCancel() override {ShowWindow(SW_HIDE);}
private:
    CDataManager& m_data; CCommandManager& m_commands;
    std::array<CButton,8> m_buttons;
    CEdit m_report; CFont m_font;
    std::unique_ptr<CManualDlg> m_manual;
};
