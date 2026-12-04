#pragma once
#include "afxdialogex.h"
#include "../Core/CDataManager.h"

// A local draft editor. All physical/server-changing actions stay disabled
// until job/recipe contracts and application receipts are supplied.
class CJobRecipeDlg : public CDialogEx
{
public:
    enum { IDD = 135 };
    enum ControlId : UINT
    {
        JobId = 2600, Product = 2601, Recipe = 2602, Inspection = 2603,
        Current = 2604, Save = 2605, Start = 2606, Finish = 2607,
        Apply = 2608, Reason = 2609, DraftState = 2610, Close = 2611
    };
    CJobRecipeDlg(CDataManager&, CWnd* parent = nullptr);
    void Open(bool activate = true);
    void Refresh();
protected:
    BOOL OnInitDialog() override;
    void OnOK() override {} // Enter must not imply applying a recipe.
    void OnCancel() override;
    afx_msg void OnSave();
    afx_msg void OnServerStart();
    afx_msg void OnServerFinish();
    afx_msg void OnServerRefresh();
    afx_msg void OnProductChanged();
    afx_msg void OnProductAccepted();
    afx_msg void OnProductCancelled();
    afx_msg void OnRecipeChanged();
    afx_msg void OnRecipeAccepted();
    afx_msg void OnRecipeCancelled();
    afx_msg void OnTimer(UINT_PTR);
    afx_msg void OnDestroy();
    afx_msg void OnCloseButton();
    afx_msg void OnClose();
    DECLARE_MESSAGE_MAP()
private:
    CDataManager& m_data;
    CWnd* m_owner = nullptr;
    int m_selectedProduct = 2, m_selectedRecipe = -1;
    CString m_feedback;
    CString m_selectedRecipeId, m_selectedRecipeVersion;
    std::uint64_t m_catalogRevision = 0;
    bool DraftLocked() const;
    CString ProductCode() const;
    void RebuildRecipes();
};
