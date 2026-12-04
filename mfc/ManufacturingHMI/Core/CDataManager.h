#pragma once
#include "../Models/MachineStatus.h"
#include "../Communication/CRecentInspectionReader.h"
#include "../Models/InspectionResult.h"
#include "../Models/QualityAlert.h"
#include "../Models/JobRecipe.h"
#include "../Models/CameraFrame.h"
#include "../Models/ApiInspection.h"
#include "../Models/CurrentInspection.h"
#include "COperatorManagement.h"
#include "../Models/ServerWorkOrder.h"
#include "../EnvironmentMonitoring/CEnvironmentData.h"
#include "CQualityMonitor.h"
#include <functional>
#include <array>
#include <deque>
#include <vector>

CString RouteLabel(const CString&);
CString ResultLabel(const CString&);
CString ProcessLabel(const CString&);
CString NowText();
bool InspectionComplete(const InspectionResult&);
CString InspectionDisplayResult(const InspectionResult&);

// UI-thread-owned snapshot store. Real HTTP/serial workers must post validated
// messages to the UI thread rather than mutate this object concurrently.
class CDataManager
{
public:
    explicit CDataManager(bool demoFixture = false);

    bool ApplyEnvironmentLine(const std::string&, ULONGLONG now);
    CString EnvironmentSettingsBlockedReason() const;
    CString EnvironmentAppliedThresholdsText() const;
    void InvalidateEnvironmentThresholds(const CString& reason);
    CString EstopBlockedReason(bool allowRecoveryLatch=false) const;
    bool environmentProtocol=false, environmentApplyUncertain=false;
    Environment::History environmentHistory{300};
    ULONGLONG environmentLastReceivedTick=0;
    CString environmentLastEvent;
    std::deque<CString> environmentEvents;
    // Last explicitly submitted editor values, separate from ACK-confirmed MCU values.
    double environmentPreviewWarnTemp=28.0, environmentPreviewWarnHumidity=65.0;
    double environmentPreviewCriticalTemp=35.0, environmentPreviewCriticalHumidity=80.0;
    struct EnvironmentAuditEntry {
        CString time, category, message;
        double temperature=0.0, humidity=0.0;
        bool hasMeasurement=false;
    };
    std::deque<EnvironmentAuditEntry> environmentAudit;
    void AddEnvironmentAudit(const CString& category, const CString& message,
        bool hasMeasurement=false, double temperature=0.0, double humidity=0.0);

    // UI thread only: one in-flight Arduino environment threshold transaction.
    CString environmentPendingCommand;
    CString environmentApplyNotice=L"MCU 설정 미전송";
    bool environmentAwaitingAck=false;
    ULONGLONG environmentSentTick=0;
    double environmentRequested[4]={28.0,65.0,35.0,80.0};
    double environmentConfirmed[4]={0.0,0.0,0.0,0.0};
    bool environmentThresholdsConfirmed=false;
    unsigned environmentConfirmedEpoch=0;
    std::uint64_t environmentConfirmedGeneration=0;
    CQualityMonitor quality;
    CString productionScope;
    bool apiEverConnected=false;
    int apiReadHttpStatus=0;
    CString apiResultState=L"WAITING";
    CString apiResultPath=L"/api/v1/mfc/inspections/latest";
    MachineStatus machine;
    std::vector<InspectionResult> inspections;
    std::vector<QualityAlert> alerts;
    JobRecipe job;
    COperatorManagement operations;
    WorkBinding work;
    CString visionModelVersion, visionCriteriaVersion;
    bool storagePending=false;
    bool uploadRetryAvailable=false,uploadRetryRequested=false,uploadRecoveryBusy=false;
    CString uploadOutboxStatus;
    std::size_t uploadOutboxPending=0,uploadOutboxReview=0;
    std::deque<WorkStorageRecord> workStorage;
    std::function<bool(const CString&,const CString&,const CString&,int)> workRequest;
    CurrentInspectionState currentInspection;
    // UI-thread ownership switch. The PC adapter and callback worker are exclusive.
    bool pcInspectionOwner = false;
    ProductionSummary production;
    std::deque<CString> events;
    bool apiConnected = false;
    bool simulation = false;
    bool productionReceived = false;
    bool qualityReceived = false;
    int selectedInspection = 0;
    int selectedAlert = 0;
    CString draftRecipeId;
    CString serverBaseUrl; // Loaded from the operator's saved connection setting.
    CString userWebBaseUrl; // Flask user web is a separate, currently unconfigured address.
    std::shared_ptr<const ApiInspectionSnapshot> apiInspection;
    // Local inspection evidence remains separate from DB query snapshots.
    std::shared_ptr<const ApiInspectionSnapshot> liveVision;
    bool liveVisionStale=false;
    std::uint64_t liveVisionSequence=0;
    CString liveStorageText;
    std::shared_ptr<const RecentInspectionList> recentInspections;
    CString recentListStatus=L"목록 연결 대기",recentLastSuccess;
    bool recentMode=false,recentLatest=true,recentFailed=false,recentBusy=false;
    std::uint64_t recentRevision=0;
    std::int64_t recentSelectedPassage=0;
    bool apiPolling = false, apiRequestBusy = false, apiInspectionStale = false;
    CString apiConnectionError;
    CString apiHealthText = L"미연결", apiReadError, apiResultText, apiLastResultAt;
    std::uint64_t apiGeneration = 0, apiRequestSequence = 0, apiInspectionSequence = 0;
    CString previewProductType = L"MCP3008"; // UI preview, never an applied recipe.

    void Log(const CString&);
    const InspectionResult* SelectedInspection() const;
    // Inspections are newest first. Only validated final server dispositions
    // PASS/DEFECT/HOLD qualify; the MCU's in-progress inspectionId is unrelated.
    const InspectionResult* LastConfirmedInspection() const;
    CString DisplayProductType() const;
    CString StartBlockedReason(bool commandPending = false) const;
    bool LoadLocalWorkRecipes(const CString& path);
    void ConnectWorkOrders(const CString& base, std::uint64_t generation);
    void ApplyWorkOrderEvent(const WorkOrderEvent&,ULONGLONG now);
    void ExpireWorkOrder(ULONGLONG now);
    CString WorkBlockedReason() const;
    CString AutomaticRecipesBlockedReason() const;
    std::vector<OperatorRecipe> AutomaticProductRecipes() const;
    CString WorkMutationBlockedReason() const;
    InspectionWorkBinding CaptureInspectionWork() const;
    // UI-thread-only handoff seams. A frame has no production/DB/MCU side effects.
    bool PublishCameraFrame(const CameraFrameSnapshot& frame);
    const CameraFrameSnapshot* Camera(const CString& channel) const;
    // A demo frame must never make physical camera health look connected.
    bool CameraFresh(const CString& channel, ULONGLONG nowTick,
        ULONGLONG maxAgeMs = 2000) const;
    void DisconnectCamera(const CString& channel);
    const QualityAlert* SelectedAlert() const;
    bool CanChangeJob() const;
    bool HasPendingCommand() const { return m_commandPending || m_operatorSequencePending; }
    bool StartDemoJob();
    bool FinishDemoJob();
    bool ApplyDemoRecipe(const CString&);
    bool AcknowledgeDemoAlert(int);
    bool SaveDemoAction(int, const CString&);
    void SetMcuConnected(bool); // Existing demo-only path.
    void SetSerialLink(bool connected, std::uint64_t generation);
    void ApplyMegaMessage(const MegaMessage&, std::uint64_t generation, ULONGLONG now);
    void ExpireSerialStatus(ULONGLONG now);
    void MarkSerialStopRequested();
    void MarkSerialStopWritten();
    void ExpectMegaSession(const CString&);
    void ResetMegaPreparation();
    CString MegaPreparationBlockedReason(const CString& command, const CString& argument = L"") const;
    bool MegaOutputsOff() const;
    CString ManualBlockedReason() const;
    void ReleaseAfterMegaClear();
    bool ContinuousRunFresh(ULONGLONG now) const;
    void InvalidateContinuousRun(bool resetSupport=false);
    bool CanRequestStop() const { return machine.connected; }
    void SetApiConnected(bool);
    // UI requests spanning either connection can cancel on a link bounce.
    // Pending MCU commands continue to use their separate MCU-only epoch.
    unsigned ConnectivityGeneration() const { return m_connectivityGeneration; }

private:
    friend class CCommandManager;
    bool m_commandPending = false, m_operatorSequencePending=false;
    unsigned m_connectionEpoch = 0;
    unsigned m_connectivityGeneration = 0;
    unsigned m_jobSequence = 1;
    std::array<CameraFrameSnapshot, 3> m_cameras;
    // Incoming multi-line STATUS is private until complete. Never replace the
    // public MachineStatus wholesale: STOP/request ownership is independent.
    struct PreparationReport {
        MachineStatus values;
        std::array<std::uint32_t, 3> timingMs{};
        bool active=false, header=false;
    } m_preparationReport;
    std::array<std::uint32_t, 3> m_preparationTimingMs{};
    void InvalidateMegaPreparation();
    void ApplyPreparationReport(const MegaMessage&, ULONGLONG now);
    bool CheckDemoApi(const CString& operation);
};
