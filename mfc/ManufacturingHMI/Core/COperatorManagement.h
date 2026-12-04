#pragma once
#include "../Models/QualityAlert.h"
#include <vector>
#include <cstdint>

// UI-thread-owned local operator records. None of these values is an applied
// machine recipe, an active server job or a server acknowledgement receipt.
struct OperatorRecipe
{
    CString id, version, productType, label;
    CString modelVersion, criteriaVersion; // Explicit local catalog; not server recipe fields.
    CString cameraRecipeToken, mcpRecipeToken; // MIXED work scope, not a YOLO product.
};

struct OperatorJobDraft
{
    CString jobId, productType, recipeId, recipeVersion, savedAt;
};

struct OperatorAlertAction
{
    CString at, note;
};

struct LocalAlertRecord
{
    CString alertId, createdAt, inspectionId, acknowledgedAt;
    std::vector<OperatorAlertAction> actions;
};

class COperatorManagement
{
public:
    bool HasDraft() const { return m_hasDraft; }
    const OperatorJobDraft& Draft() const { return m_draft; }
    bool SaveDraft(const OperatorJobDraft&, bool locked, CString& reason);

    // The future agreed recipe provider supplies this catalog. Empty on normal
    // startup; never manufacture sample recipe IDs or infer them from product.
    bool SetRecipes(const std::vector<OperatorRecipe>& recipes,
        const CString& source, CString& reason);
    bool CatalogReceived() const { return m_catalogReceived; }
    std::uint64_t CatalogRevision() const { return m_catalogRevision; }
    const CString& CatalogSource() const { return m_catalogSource; }
    const std::vector<OperatorRecipe>& Recipes() const { return m_recipes; }

    bool AcknowledgeAlert(const QualityAlert&, bool sourceAvailable,
        bool simulation, CString& reason);
    bool RecordAlertAction(const QualityAlert&, bool sourceAvailable,
        bool simulation, const CString& note, CString& reason);
    const LocalAlertRecord* AlertRecord(const QualityAlert&) const;

private:
    bool m_hasDraft = false, m_catalogReceived = false;
    std::uint64_t m_catalogRevision = 0;
    OperatorJobDraft m_draft;
    CString m_catalogSource;
    std::vector<OperatorRecipe> m_recipes;
    std::vector<LocalAlertRecord> m_alertRecords;
    LocalAlertRecord& EnsureAlertRecord(const QualityAlert&);
    bool ValidateAlert(const QualityAlert&, bool, bool, CString&) const;
};
