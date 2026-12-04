#include "pch.h"
#include "COperatorManagement.h"

namespace
{
    CString LocalTimeText()
    {
        SYSTEMTIME now{}; GetLocalTime(&now);
        CString text;
        text.Format(L"%04u-%02u-%02u %02u:%02u:%02u", now.wYear, now.wMonth,
            now.wDay, now.wHour, now.wMinute, now.wSecond);
        return text;
    }
    bool SupportedProduct(const CString& value)
    {
        return value == L"MCP3008" || value == L"CAMERA_MODULE" || value == L"MIXED";
    }
    bool ValidText(const CString& value, int maxLength, bool required = true)
    {
        if ((required && value.IsEmpty()) || value.GetLength() > maxLength) return false;
        for (int i = 0; i < value.GetLength(); ++i)
            if (value[i] < 32 || value[i] == 127) return false;
        return true;
    }
    bool SameAlert(const LocalAlertRecord& record, const QualityAlert& alert)
    {
        return record.alertId == alert.id && record.createdAt == alert.createdAt
            && record.inspectionId == alert.inspectionId;
    }
    bool StrictIdentifier(const CString& value, int maxLength)
    {
        CString trimmed(value); trimmed.Trim();
        return trimmed == value && ValidText(trimmed, maxLength);
    }
}

bool COperatorManagement::SaveDraft(const OperatorJobDraft& input, bool locked, CString& reason)
{
    if (locked)
    {
        reason = L"운전·검사 또는 명령 처리 중에는 작업 초안을 변경할 수 없습니다.";
        return false;
    }
    OperatorJobDraft draft(input);
    draft.jobId.Trim(); draft.productType.Trim();
    draft.recipeId.Trim(); draft.recipeVersion.Trim();
    if (!ValidText(draft.jobId, 80) || !SupportedProduct(draft.productType))
    {
        reason = L"작업 이름은 1~80자, 작업 범위는 혼합 자동 인식/MCP3008/카메라 모듈이어야 합니다.";
        return false;
    }
    if (draft.recipeId.IsEmpty() != draft.recipeVersion.IsEmpty())
    {
        reason = L"레시피 ID와 버전은 함께 선택해야 합니다.";
        return false;
    }
    if (!draft.recipeId.IsEmpty())
    {
        bool found = false;
        for (const auto& recipe : m_recipes)
            if (recipe.id == draft.recipeId && recipe.version == draft.recipeVersion
                && recipe.productType == draft.productType) found = true;
        if (!m_catalogReceived || !found)
        {
            reason = L"수신한 레시피 목록에서 해당 제품의 레시피를 선택해야 합니다.";
            return false;
        }
    }
    draft.savedAt = LocalTimeText();
    m_draft = draft; m_hasDraft = true;
    reason = L"로컬 초안을 보관했습니다. 서버 저장·작업 시작·장비 적용은 수행하지 않았습니다.";
    return true;
}

bool COperatorManagement::SetRecipes(const std::vector<OperatorRecipe>& recipes,
    const CString& source, CString& reason)
{
    CString trimmedSource(source); trimmedSource.Trim();
    if (!ValidText(trimmedSource, 200) || recipes.size() > 1000)
    {
        reason = L"레시피 출처 또는 목록 크기가 올바르지 않습니다.";
        return false;
    }
    for (size_t index = 0; index < recipes.size(); ++index)
    {
        const auto& recipe = recipes[index];
        if (!StrictIdentifier(recipe.id, 80) || !StrictIdentifier(recipe.version, 40)
            || !ValidText(recipe.label, 120, false) || !SupportedProduct(recipe.productType))
        {
            reason = L"레시피 ID·버전·제품 종류가 올바르지 않습니다.";
            return false;
        }
        for (size_t previous = 0; previous < index; ++previous)
            if (recipes[previous].id == recipe.id && recipes[previous].version == recipe.version)
            {
                reason = L"레시피 목록에 동일한 ID·버전이 중복되었습니다.";
                return false;
            }
    }
    m_recipes = recipes; m_catalogSource = trimmedSource; m_catalogReceived = true;
    ++m_catalogRevision;
    reason = L"레시피 목록을 수신했습니다. 장비 적용 상태와는 별개입니다.";
    return true;
}

bool COperatorManagement::ValidateAlert(const QualityAlert& alert, bool sourceAvailable,
    bool simulation, CString& reason) const
{
    CString lower(alert.id); lower.MakeLower();
    if (!sourceAvailable || simulation || lower.Find(L"demo") >= 0
        || !ValidText(alert.id, 120) || !ValidText(alert.createdAt, 80))
    {
        reason = L"실제 품질 알림의 최신 수신을 확인한 뒤 로컬 기록을 남길 수 있습니다.";
        return false;
    }
    return true;
}

const LocalAlertRecord* COperatorManagement::AlertRecord(const QualityAlert& alert) const
{
    for (const auto& record : m_alertRecords)
        if (SameAlert(record, alert)) return &record;
    return nullptr;
}

LocalAlertRecord& COperatorManagement::EnsureAlertRecord(const QualityAlert& alert)
{
    for (auto& record : m_alertRecords)
        if (SameAlert(record, alert)) return record;
    // Bounded session-only notes; no persistence/API contract has been agreed.
    if (m_alertRecords.size() >= 200) m_alertRecords.erase(m_alertRecords.begin());
    LocalAlertRecord record;
    record.alertId = alert.id; record.createdAt = alert.createdAt;
    record.inspectionId = alert.inspectionId;
    m_alertRecords.push_back(record);
    return m_alertRecords.back();
}

bool COperatorManagement::AcknowledgeAlert(const QualityAlert& alert,
    bool sourceAvailable, bool simulation, CString& reason)
{
    if (!ValidateAlert(alert, sourceAvailable, simulation, reason)) return false;
    auto& record = EnsureAlertRecord(alert);
    if (record.acknowledgedAt.IsEmpty()) record.acknowledgedAt = LocalTimeText();
    reason = L"로컬 확인을 기록했습니다. 서버 확인·알림 해결·FAULT 해제는 수행하지 않았습니다.";
    return true;
}

bool COperatorManagement::RecordAlertAction(const QualityAlert& alert,
    bool sourceAvailable, bool simulation, const CString& input, CString& reason)
{
    if (!ValidateAlert(alert, sourceAvailable, simulation, reason)) return false;
    CString note(input); note.Trim();
    // Notes may contain line breaks but reject other control characters.
    if (note.IsEmpty() || note.GetLength() > 1000)
    {
        reason = L"조치 메모를 1~1000자로 입력해 주세요.";
        return false;
    }
    for (int i = 0; i < note.GetLength(); ++i)
        if ((note[i] < 32 && note[i] != L'\r' && note[i] != L'\n' && note[i] != L'\t')
            || note[i] == 127)
        {
            reason = L"조치 메모에 올바르지 않은 문자가 포함되어 있습니다.";
            return false;
        }
    auto& record = EnsureAlertRecord(alert);
    if (record.actions.size() >= 20) record.actions.erase(record.actions.begin());
    record.actions.push_back({LocalTimeText(), note});
    reason = L"로컬 조치 메모를 기록했습니다. 서버 저장·품질 회복 판정과는 별개입니다.";
    return true;
}
