#include "pch.h"
#include "CJobRecipeDlg.h"
#include <algorithm>

BEGIN_MESSAGE_MAP(CJobRecipeDlg, CDialogEx)
    ON_BN_CLICKED(Save, &CJobRecipeDlg::OnSave)
    ON_BN_CLICKED(Start, &CJobRecipeDlg::OnServerStart)
    ON_BN_CLICKED(Finish, &CJobRecipeDlg::OnServerFinish)
    ON_BN_CLICKED(Apply, &CJobRecipeDlg::OnServerRefresh)
    ON_BN_CLICKED(Close, &CJobRecipeDlg::OnCloseButton)
    ON_CBN_SELCHANGE(Product, &CJobRecipeDlg::OnProductChanged)
    ON_CBN_SELENDOK(Product, &CJobRecipeDlg::OnProductAccepted)
    ON_CBN_SELENDCANCEL(Product, &CJobRecipeDlg::OnProductCancelled)
    ON_CBN_SELCHANGE(Recipe, &CJobRecipeDlg::OnRecipeChanged)
    ON_CBN_SELENDOK(Recipe, &CJobRecipeDlg::OnRecipeAccepted)
    ON_CBN_SELENDCANCEL(Recipe, &CJobRecipeDlg::OnRecipeCancelled)
    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_WM_CLOSE()
END_MESSAGE_MAP()

CJobRecipeDlg::CJobRecipeDlg(CDataManager& data, CWnd* parent)
    : CDialogEx(IDD, parent), m_data(data), m_owner(parent) {}

void CJobRecipeDlg::Open(bool activate)
{
    if (!GetSafeHwnd() && !Create(IDD, m_owner)) return;
    Refresh();
    if (activate) { CenterWindow(m_owner); ShowWindow(SW_SHOW); SetForegroundWindow(); }
}

BOOL CJobRecipeDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    // Preserve the ZIP two-column layout while fitting the owning MFC window.
    CRect original;GetClientRect(original);CRect owner(0,0,1280,800);if(m_owner&&m_owner->GetSafeHwnd())m_owner->GetWindowRect(owner);
    const int width=(std::min)(1460,(std::max)(1000,owner.Width()-40));
    const double scale=width/static_cast<double>(original.Width());
    for(CWnd* child=GetWindow(GW_CHILD);child;child=child->GetNextWindow()){
        CRect rect;child->GetWindowRect(rect);ScreenToClient(rect);
        child->MoveWindow(int(rect.left*scale),int(rect.top*scale),int(rect.Width()*scale),int(rect.Height()*scale),FALSE);
    }
    CRect outer;GetWindowRect(outer);SetWindowPos(nullptr,0,0,width+outer.Width()-original.Width(),int(original.Height()*scale)+outer.Height()-original.Height(),SWP_NOMOVE|SWP_NOZORDER);

    auto* product = static_cast<CComboBox*>(GetDlgItem(Product));
    product->AddString(L"MCP3008"); product->AddString(L"카메라 모듈");
    product->AddString(L"혼합 자동 인식 (카메라 + MCP)");
    static_cast<CEdit*>(GetDlgItem(JobId))->SetLimitText(80);
    if (m_data.operations.HasDraft())
    {
        const auto& draft = m_data.operations.Draft();
        SetDlgItemText(JobId, draft.jobId);
        m_selectedProduct = draft.productType == L"MIXED" ? 2 : draft.productType == L"CAMERA_MODULE" ? 1 : 0;
        m_selectedRecipeId = draft.recipeId; m_selectedRecipeVersion = draft.recipeVersion;
        const auto& recipes = m_data.operations.Recipes();
        for (size_t index = 0; index < recipes.size(); ++index)
            if (recipes[index].id == draft.recipeId && recipes[index].version == draft.recipeVersion
                && recipes[index].productType == draft.productType)
                m_selectedRecipe = static_cast<int>(index);
    }
    product->SetCurSel(m_selectedProduct);
    RebuildRecipes(); Refresh();
    SetTimer(1, 300, nullptr);
    return TRUE;
}

CString CJobRecipeDlg::ProductCode() const
{
    return m_selectedProduct == 2 ? CString(L"MIXED") : m_selectedProduct == 1 ? CString(L"CAMERA_MODULE") : CString(L"MCP3008");
}

bool CJobRecipeDlg::DraftLocked() const
{
    const auto& machine = m_data.machine;
    if (m_data.job.active || machine.inspectionBusy || m_data.HasPendingCommand()) return true;
    if (!machine.connected || !machine.fresh) return false;
    const bool idle = machine.state == L"STOPPED" || machine.state == L"IDLE";
    const bool noKnownMotion = (machine.mainConveyor == L"STOP" || machine.mainConveyor == L"UNKNOWN")
        && (machine.subConveyor == L"STOP" || machine.subConveyor == L"UNKNOWN");
    return !idle || !noKnownMotion;
}

void CJobRecipeDlg::RebuildRecipes()
{
    auto* combo = static_cast<CComboBox*>(GetDlgItem(Recipe));
    if (!combo || combo->GetDroppedState()) return;
    combo->ResetContent();
    const auto& catalog = m_data.operations.Recipes();
    m_catalogRevision = m_data.operations.CatalogRevision();
    combo->AddString(m_data.operations.CatalogReceived()
        ? L"레시피 미선택" : L"레시피 목록 미수신");
    combo->SetItemData(0, 0);
    int selected = 0;
    for (size_t index = 0; index < catalog.size(); ++index)
    {
        const auto& recipe = catalog[index];
        if (recipe.productType != ProductCode()) continue;
        CString label;
        label.Format(L"%s · v%s%s%s", recipe.id.GetString(), recipe.version.GetString(),
            recipe.label.IsEmpty() ? L"" : L" · ", recipe.label.GetString());
        const int row = combo->AddString(label);
        combo->SetItemData(row, static_cast<DWORD_PTR>(index + 1));
        if ((recipe.id == m_selectedRecipeId && recipe.version == m_selectedRecipeVersion) ||
            (ProductCode()==L"MIXED"&&m_selectedRecipeId.IsEmpty()))
        {
            selected = row; m_selectedRecipe = static_cast<int>(index);
            m_selectedRecipeId=recipe.id;m_selectedRecipeVersion=recipe.version;
        }
    }
    if (!selected)
    {
        m_selectedRecipe = -1; m_selectedRecipeId.Empty(); m_selectedRecipeVersion.Empty();
    }
    combo->SetCurSel(selected);
    combo->EnableWindow(!DraftLocked() && combo->GetCount() > 1);
}

void CJobRecipeDlg::Refresh()
{
    if (!GetSafeHwnd()) return;
    const bool locked = DraftLocked();
    GetDlgItem(JobId)->EnableWindow(!locked); GetDlgItem(Product)->EnableWindow(!locked);
    GetDlgItem(Save)->EnableWindow(!locked);
    auto* combo = static_cast<CComboBox*>(GetDlgItem(Recipe));
    if (m_catalogRevision != m_data.operations.CatalogRevision() && !combo->GetDroppedState())
        RebuildRecipes();
    combo->EnableWindow(!locked && combo->GetCount() > 1);
    // A local choice alone is not a server work receipt or an MCU command.
    const bool available=!m_data.simulation&&m_data.workRequest&&m_data.WorkMutationBlockedReason().IsEmpty();
    GetDlgItem(Start)->EnableWindow(available&&m_data.work.fresh&&m_data.work.server.id==0&&m_selectedRecipe>=0);
    GetDlgItem(Finish)->EnableWindow(available&&m_data.work.fresh&&m_data.work.server.id>0&&m_data.work.server.status==L"RUNNING");
    GetDlgItem(Apply)->SetWindowText(L"작업 조회");
    GetDlgItem(Apply)->EnableWindow(!m_data.simulation&&m_data.workRequest&&!m_data.work.pending);
    SetDlgItemText(Inspection, ProductCode()==L"MIXED"
        ? L"TOP에서 품종 자동 인식 → 카메라: TOP / MCP: TOP + LEFT·RIGHT"
        : ProductCode() == L"MCP3008"
        ? L"TOP: YOLO  /  LEFT: OpenCV (핀 1~8)  /  RIGHT: OpenCV (핀 9~16)"
        : L"TOP: YOLO  /  LEFT: 해당 없음 (N/A)  /  RIGHT: 해당 없음 (N/A)");
    CString current;
    if (m_data.job.jobId.IsEmpty()) current = L"현재 작업: 미수신\r\n적용 레시피: 확인 불가";
    else current.Format(L"%s작업: %s  /  상태: %s\r\n제품: %s  /  레시피: %s  /  버전: %s",
        m_data.simulation ? L"[시연] " : L"현재 수신 ", m_data.job.jobId.GetString(),
        m_data.job.active ? L"활성 보고" : L"비활성 보고", m_data.job.productType.GetString(),
        m_data.job.recipeId.IsEmpty() ? L"미수신" : m_data.job.recipeId.GetString(),
        m_data.job.recipeVersion.IsEmpty() ? L"미수신" : m_data.job.recipeVersion.GetString());
    SetDlgItemText(Current, current);
    if(!m_data.simulation){
        const auto& w=m_data.work;
        current.Format(L"서버 작업 ID: %d / 상태: %s%s / 이름: %s\r\nrecipe_version: %s / 작업 범위: %s",
            w.server.id,w.server.status.IsEmpty()?L"미수신":w.server.status.GetString(),w.fresh?L"":L" (최신 확인 필요)",w.server.name.GetString(),
            w.server.recipeToken.IsEmpty()?L"미설정":w.server.recipeToken.GetString(),m_data.job.productType==L"MIXED"?L"혼합 자동 인식":m_data.job.productType.IsEmpty()?L"대응 없음":m_data.job.productType.GetString());
        SetDlgItemText(Current,current);
    }
    CString draftState = L"보관된 로컬 초안 없음";
    if (m_data.operations.HasDraft())
    {
        const auto& draft = m_data.operations.Draft();
        draftState.Format(L"보관된 초안: %s  /  %s  /  %s\r\n세션 내 보관: %s · 서버 미저장 / 장비 미적용",
            draft.jobId.GetString(), draft.productType.GetString(),
            draft.recipeId.IsEmpty() ? L"레시피 미선택" : draft.recipeId.GetString(), draft.savedAt.GetString());
    }
    SetDlgItemText(DraftState, draftState);
    CString actualReason;
    if(!m_data.simulation){
        const auto blocked=m_data.WorkBlockedReason();
        actualReason=m_data.work.pending?L"현재: 서버 응답 대기":!m_data.work.fresh?L"현재: 최신 서버 작업 확인 필요 · "+m_data.work.error:
            blocked.IsEmpty()?CString(L"현재: 서버 작업·로컬 레시피 대응 확인 / MCU 운전 준비는 별도"):L"현재: "+blocked;
        if(!m_feedback.IsEmpty())actualReason+=L"\r\n최근 요청/초안 기록: "+m_feedback;
    }
    SetDlgItemText(Reason, !m_data.simulation ? actualReason : locked
        ? L"현재 작업 활성·운전·검사·명령 상태로 초안 편집이 제한됩니다. 시작·종료·적용 규약은 미연결입니다."
        : m_feedback.IsEmpty()
            ? L"로컬 초안만 편집할 수 있습니다. 실제 작업 생성·종료, 레시피 적용은 서버/MCU 규약 및 응답 연결 후 지원합니다."
            : m_feedback.GetString());
}

void CJobRecipeDlg::OnServerRefresh(){
    if(m_data.workRequest&&m_data.workRequest(L"CURRENT",L"",L"",0))m_feedback=L"기존 WorkOrders current 조회 중 · 서버 작업 ID와 로컬 레시피를 구분합니다.";
    else m_feedback=L"작업 API 연결/변경 조건 확인 필요";Refresh();
}
void CJobRecipeDlg::OnServerStart(){
    if(!m_data.WorkMutationBlockedReason().IsEmpty()||!m_data.work.fresh||m_data.work.server.id>0)return;
    CString name;GetDlgItemText(JobId,name);name.Trim();
    const auto& catalog=m_data.operations.Recipes();
    if(m_selectedRecipe<0||static_cast<size_t>(m_selectedRecipe)>=catalog.size()||name.IsEmpty()){m_feedback=L"작업 이름과 로컬 레시피 선택 필요";Refresh();return;}
    const auto& r=catalog[static_cast<size_t>(m_selectedRecipe)];
    if(r.productType!=ProductCode()||r.id!=m_selectedRecipeId||r.version!=m_selectedRecipeVersion)return;
    if(m_data.workRequest&&m_data.workRequest(L"START",name,r.id+L"@"+r.version,0))m_feedback=L"서버 작업 생성·시작 요청 중 · MCU START는 별도";
    else m_feedback=L"작업 시작 요청 차단/미전송";Refresh();
}
void CJobRecipeDlg::OnServerFinish(){
    if(!m_data.WorkMutationBlockedReason().IsEmpty()||!m_data.work.fresh||m_data.work.server.status!=L"RUNNING")return;
    if(AfxMessageBox(L"이 서버 작업을 종료합니까? 장비 운전 정지와 별개의 작업 종료입니다.",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    if(m_data.workRequest&&m_data.workRequest(L"FINISH",L"",L"",m_data.work.server.id))m_feedback=L"서버 작업 종료 응답 대기";
    Refresh();
}

void CJobRecipeDlg::OnSave()
{
    OperatorJobDraft draft;
    GetDlgItemText(JobId, draft.jobId); draft.productType = ProductCode();
    draft.recipeId = m_selectedRecipeId; draft.recipeVersion = m_selectedRecipeVersion;
    const bool saved = m_data.operations.SaveDraft(draft, DraftLocked(), m_feedback);
    Refresh();
    if (saved) m_data.Log(L"[로컬 초안] " + draft.jobId + L" 보관 · 서버 저장/장비 적용 없음");
}

void CJobRecipeDlg::OnProductChanged()
{
    if (!static_cast<CComboBox*>(GetDlgItem(Product))->GetDroppedState()) OnProductAccepted();
}
void CJobRecipeDlg::OnProductAccepted()
{
    auto* combo = static_cast<CComboBox*>(GetDlgItem(Product));
    const int choice = combo->GetCurSel();
    if (DraftLocked() || choice < 0 || choice > 2) { OnProductCancelled(); return; }
    if (choice != m_selectedProduct)
    {
        m_selectedProduct = choice; m_selectedRecipe = -1;
        m_selectedRecipeId.Empty(); m_selectedRecipeVersion.Empty(); RebuildRecipes();
    }
    Refresh();
}
void CJobRecipeDlg::OnProductCancelled()
{
    static_cast<CComboBox*>(GetDlgItem(Product))->SetCurSel(m_selectedProduct);
}
void CJobRecipeDlg::OnRecipeChanged()
{
    if (!static_cast<CComboBox*>(GetDlgItem(Recipe))->GetDroppedState()) OnRecipeAccepted();
}
void CJobRecipeDlg::OnRecipeAccepted()
{
    auto* combo = static_cast<CComboBox*>(GetDlgItem(Recipe));
    const int choice = combo->GetCurSel();
    if (DraftLocked() || choice < 0) { OnRecipeCancelled(); return; }
    const DWORD_PTR data = combo->GetItemData(choice);
    m_selectedRecipe = data && data != static_cast<DWORD_PTR>(CB_ERR)
        ? static_cast<int>(data - 1) : -1;
    const auto& recipes = m_data.operations.Recipes();
    if (m_catalogRevision != m_data.operations.CatalogRevision())
    {
        RebuildRecipes(); return;
    }
    if (m_selectedRecipe >= 0 && static_cast<size_t>(m_selectedRecipe) < recipes.size())
    {
        m_selectedRecipeId = recipes[static_cast<size_t>(m_selectedRecipe)].id;
        m_selectedRecipeVersion = recipes[static_cast<size_t>(m_selectedRecipe)].version;
    }
    else { m_selectedRecipeId.Empty(); m_selectedRecipeVersion.Empty(); }
}
void CJobRecipeDlg::OnRecipeCancelled()
{
    auto* combo = static_cast<CComboBox*>(GetDlgItem(Recipe));
    int selected = 0;
    for (int row = 1; row < combo->GetCount(); ++row)
        if (combo->GetItemData(row) == static_cast<DWORD_PTR>(m_selectedRecipe + 1)) selected = row;
    combo->SetCurSel(selected);
}
void CJobRecipeDlg::OnTimer(UINT_PTR id) { if (id == 1 && IsWindowVisible()) Refresh(); CDialogEx::OnTimer(id); }
void CJobRecipeDlg::OnDestroy() { KillTimer(1); CDialogEx::OnDestroy(); }
void CJobRecipeDlg::OnCancel() { ShowWindow(SW_HIDE); }
void CJobRecipeDlg::OnCloseButton() { OnCancel(); }
void CJobRecipeDlg::OnClose() { OnCancel(); }
