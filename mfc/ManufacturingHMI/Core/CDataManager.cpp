#include "pch.h"
#include "CDataManager.h"
#include "../Models/ManualControlProtocol.h"
#include <utility>

namespace
{
    enum class InspectionReadiness { Waiting, Complete, CaptureError, Invalid };

    bool IsCameraProduct(const CString& product)
    {
        return product == L"카메라 모듈" || product == L"CAMERA_MODULE";
    }

    // Do not infer a final judgement from a subset of one product's views.
    // Camera side views must explicitly be N/A; PASS is never a substitute.
    InspectionReadiness Readiness(const InspectionResult& result)
    {
        if (result.id.IsEmpty() || result.productType.IsEmpty()) return InspectionReadiness::Waiting;
        const bool camera = IsCameraProduct(result.productType);
        if (!camera && result.productType != L"MCP3008") return InspectionReadiness::Invalid;
        bool waiting = false;
        bool error = false;
        const CString* views[] = { &result.topStatus, &result.leftStatus, &result.rightStatus };
        for (int view = 0; view < 3; ++view)
        {
            const auto& status = *views[view];
            if (status.IsEmpty() || status == L"PENDING") { waiting = true; continue; }
            if (camera && view != 0)
            {
                if (status != L"NOT_APPLICABLE") return InspectionReadiness::Invalid;
            }
            else if (status == L"ERROR") error = true;
            else if (status != L"PASS" && status != L"DEFECT") return InspectionReadiness::Invalid;
        }
        if (error) return InspectionReadiness::CaptureError;
        return waiting ? InspectionReadiness::Waiting : InspectionReadiness::Complete;
    }
}

bool InspectionComplete(const InspectionResult& result)
{
    return Readiness(result) == InspectionReadiness::Complete;
}

CString InspectionDisplayResult(const InspectionResult& result)
{
    const auto readiness = Readiness(result);
    if (readiness == InspectionReadiness::Invalid) return L"ERROR";
    // Explicit server HOLD is a safe disposition for a failed required view;
    // it is not a completed inspection or evidence of successful discharge.
    if (readiness == InspectionReadiness::CaptureError)
        return result.finalResult == L"HOLD" ? CString(L"HOLD") : CString(L"ERROR");
    if (readiness == InspectionReadiness::Waiting) return L"PENDING";
    if (result.finalResult == L"PASS")
    {
        if (result.topStatus == L"DEFECT" || result.leftStatus == L"DEFECT"
            || result.rightStatus == L"DEFECT") return L"ERROR";
        return L"PASS";
    }
    if (result.finalResult == L"DEFECT" || result.finalResult == L"HOLD"
        || result.finalResult == L"ERROR") return result.finalResult;
    if (result.finalResult.IsEmpty() || result.finalResult == L"PENDING") return L"PENDING";
    return L"ERROR";
}

CString NowText()
{
    SYSTEMTIME now{};
    GetLocalTime(&now);
    CString text;
    text.Format(L"%04u-%02u-%02u %02u:%02u:%02u", now.wYear, now.wMonth,
        now.wDay, now.wHour, now.wMinute, now.wSecond);
    return text;
}

CString RouteLabel(const CString& code)
{
    if (code == L"MCP_OK") return L"MCP3008 정상";
    if (code == L"MCP_LABEL_MISSING") return L"MCP3008 라벨 누락";
    if (code == L"MCP_PIN_MISSING") return L"MCP3008 핀 누락";
    if (code == L"CAMERA_OK") return L"카메라 모듈 정상";
    if (code == L"CAMERA_LENS_MISSING") return L"카메라 모듈 렌즈 누락";
    if (code == L"HOLD") return L"보류";
    if (code.IsEmpty()) return L"미정";
    return code;
}

CString ResultLabel(const CString& code)
{
    if (code == L"PASS") return L"정상 (PASS)";
    if (code == L"DEFECT") return L"불량 (DEFECT)";
    if (code == L"HOLD") return L"보류 (HOLD)";
    if (code == L"PENDING") return L"검사 대기";
    if (code == L"ERROR") return L"검사 오류";
    if (code == L"NOT_APPLICABLE") return L"검사 대상 아님";
    if (code == L"UNCONFIRMED") return L"미확인";
    if (code.IsEmpty()) return L"정보 없음";
    return code;
}

CString ProcessLabel(const CString& code)
{
    if (code == L"WAIT_PRODUCT") return L"TOP 센서 제품 감지 대기";
    if (code == L"RESTART_WAIT") return L"재출력 대기";
    if (code == L"TOP_DELAY") return L"TOP 감지 후 보정 이송";
    if (code == L"TOP_SETTLE") return L"TOP 촬영 전 안정화";
    if (code == L"WAIT_TOP_RESULT") return L"TOP 검사 결과 대기";
    if (code == L"SEEK_SIDE") return L"SIDE 센서 위치로 이송";
    if (code == L"SIDE_DELAY") return L"SIDE 감지 후 보정 이송";
    if (code == L"SIDE_SETTLE") return L"SIDE 촬영 전 안정화";
    if (code == L"WAIT_SIDE_RESULT") return L"좌·우 검사 결과 대기";
    if (code == L"MOVE_SERVO2") return L"서보모터2 위치로 추가 이송";
    if (code == L"SERVO2_SETTLE") return L"서보모터2 앞 안정화";
    if (code == L"EJECT_OUT") return L"배출 출력 진행";
    if (code == L"EJECT_HOLD") return L"배출 출력 유지";
    if (code == L"EJECT_HOME") return L"배출 서보 복귀 출력";
    if (code == L"EJECT_SETTLE") return L"배출 후 안정화 대기";
    if (code == L"WAIT_LABEL_POLICY") return L"라벨 불량 처리 정책 대기";
    if (code == L"WAIT_ROUTE_CHOICE") return L"분류 목표 선택 대기";
    if (code == L"WAIT_AUX_READY") return L"보조 장치 준비 보고 대기";
    if (code == L"TRANSFER_AUX") return L"보조 컨베이어로 전달 출력";
    if (code == L"WAIT_CLEAR") return L"제품 비움 확인 대기";
    if (code == L"STOP_PENDING") return L"정지 요청 · 보고 대기";
    if (code == L"FAULT") return L"설비 FAULT";
    if (code == L"IDLE") return L"대기";
    if (code == L"WAIT_TOP_IR") return L"상부 위치 IR 대기";
    if (code == L"TOP_INSPECTION") return L"상부 YOLO 검사";
    if (code == L"MOVE_SIDE" || code == L"SEEK_SIDE") return L"SIDE 센서 위치로 이송";
    if (code == L"WAIT_PRODUCT") return L"TOP 센서 제품 감지 대기";
    if (code == L"TOP_STOP_DELAY" || code == L"TOP_DELAY") return L"TOP 센서 감지 후 보정 이송";
    if (code == L"SIDE_STOP_DELAY" || code == L"SIDE_DELAY") return L"SIDE 센서 감지 후 보정 이송";
    if (code == L"TOP_SETTLE") return L"TOP 검사 전 안정화";
    if (code == L"SIDE_SETTLE") return L"측면 검사 전 안정화";
    if (code == L"WAIT_TOP_RESULT") return L"상부 검사 결과 대기";
    if (code == L"WAIT_SIDE_RESULT") return L"좌·우 검사 결과 대기";
    if (code == L"SIDE_INSPECTION") return L"좌·우 OpenCV 검사";
    if (code == L"CLASSIFICATION") return L"최종 판정 · 분류";
    if (code == L"DISCHARGE") return L"배출 요청";
    if (code == L"STOPPED") return L"공정 정지";
    if (code == L"UNKNOWN") return L"상태 확인 불가";
    return code;
}

CDataManager::CDataManager(bool demoFixture)
{
    const wchar_t* channels[] = { L"TOP", L"LEFT", L"RIGHT" };
    for (size_t index = 0; index < m_cameras.size(); ++index)
        m_cameras[index].channel = channels[index];
    if (!demoFixture)
    {
        Log(L"장비 미연결 · Serial / HTTP / 카메라 수신 어댑터 연결 대기");
        return;
    }
    // Explicit fixture for regression tests only; normal application startup
    // never presents a simulated connection or historic count as live data.
    simulation = true;
    apiConnected = true;
    productionReceived = true;
    qualityReceived = true;
    machine.connected = true;
    machine.fresh = true;
    machine.mode = L"AUTO";
    machine.state = L"STOPPED";
    machine.processStep = L"IDLE";
    machine.mainConveyor = L"STOP";
    machine.subConveyor = L"STOP";
    machine.servoState = L"IDLE";
    machine.lastReceived = NowText();
    job.jobId = L"JOB-DEMO-001";
    job.productType = L"MCP3008";
    job.recipeId = L"MCP3008-V1";
    job.recipeVersion = L"1.0";
    job.startedAt = NowText();
    job.active = true;
    draftRecipeId = job.recipeId;
    production = { 128, 109, 16, 3 }; // Simulated Flask snapshot, never locally incremented.

    auto add = [this](const wchar_t* id, const wchar_t* product, const wchar_t* top,
        const wchar_t* left, const wchar_t* right, const wchar_t* result,
        const wchar_t* route, const wchar_t* text, std::vector<CString> types)
    {
        InspectionResult value;
        value.id = id;
        value.jobId = CString(product) == L"MCP3008" ? job.jobId : CString(L"JOB-DEMO-PREV-CAM");
        value.productType = product;
        value.recipeId = value.productType == L"MCP3008" ? L"MCP3008-V1" : L"CAMERA-V1";
        value.recipeVersion = L"1.0";
        value.topStatus = top; value.leftStatus = left; value.rightStatus = right;
        value.finalResult = result; value.routeCode = route; value.defectText = text;
        value.defectTypes = std::move(types);
        inspections.push_back(std::move(value));
    };
    add(L"INSP-DEMO-0128", L"MCP3008", L"PASS", L"DEFECT", L"PASS",
        L"DEFECT", L"MCP_PIN_MISSING", L"좌측 핀 누락", { L"PIN_MISSING" });
    add(L"INSP-DEMO-0127", L"MCP3008", L"PASS", L"PASS", L"PASS",
        L"PASS", L"MCP_OK", L"검출 결함 없음", {});
    add(L"INSP-DEMO-0126", L"MCP3008", L"DEFECT", L"PASS", L"PASS",
        L"DEFECT", L"MCP_LABEL_MISSING", L"라벨 누락", { L"LABEL_MISSING" });
    add(L"INSP-DEMO-0125", L"카메라 모듈", L"PASS", L"NOT_APPLICABLE", L"NOT_APPLICABLE",
        L"PASS", L"CAMERA_OK", L"검출 결함 없음", {});
    add(L"INSP-DEMO-0124", L"카메라 모듈", L"DEFECT", L"NOT_APPLICABLE", L"NOT_APPLICABLE",
        L"DEFECT", L"CAMERA_LENS_MISSING", L"렌즈 누락", { L"LENS_MISSING" });
    add(L"INSP-DEMO-0123", L"MCP3008", L"PASS", L"ERROR", L"PENDING",
        L"HOLD", L"HOLD", L"측면 검사 오류 · 판정 미완료", { L"INSPECTION_ERROR" });
    // These are historical samples. No record is silently promoted to current MCU inspection.
    QualityAlert alert;
    alert.id = L"QA-DEMO-007"; alert.productType = L"MCP3008";
    alert.defectType = L"핀 누락"; alert.relatedProcess = L"측면 핀 검사 · 점검 대상 추정";
    alert.createdAt = NowText(); alert.inspectionId = L"INSP-DEMO-0128";
    alert.validCount = 20; alert.defectCount = 6; alert.excludedCount = 2;
    alert.rate = 30.0; alert.threshold = 25.0;
    alert.timeline.push_back(alert.createdAt + L"  [가상] 기준 초과 · 점검 요청");
    alerts.push_back(alert);
    alert.id = L"QA-DEMO-006"; alert.productType = L"카메라 모듈";
    alert.defectType = L"렌즈 누락"; alert.relatedProcess = L"상부 외관 검사 · 점검 대상 추정";
    alert.inspectionId = L"INSP-DEMO-0124"; alert.status = L"ACKNOWLEDGED";
    alert.validCount = 20; alert.defectCount = 5; alert.excludedCount = 1;
    alert.rate = 25.0; alert.threshold = 20.0;
    alert.timeline.clear();
    alert.timeline.push_back(alert.createdAt + L"  [가상] 점검 요청");
    alert.timeline.push_back(alert.createdAt + L"  [가상] 관리자 확인 · 품질 회복 아님");
    alerts.push_back(alert);
    Log(L"[가상 시연] MCU/Flask 스냅샷 로드 · 실제 장비 통신 없음");
    Log(L"물리 서보 매핑·검사 결과 MCU 전달 경로·배출 센서 구성 미확정");
}

void CDataManager::Log(const CString& message)
{
    events.push_front(NowText() + L"  " + message);
    while (events.size() > 200) events.pop_back();
}

const InspectionResult* CDataManager::SelectedInspection() const
{
    return selectedInspection >= 0 && selectedInspection < static_cast<int>(inspections.size())
        ? &inspections[static_cast<size_t>(selectedInspection)] : nullptr;
}

const InspectionResult* CDataManager::LastConfirmedInspection() const
{
    for (const auto& inspection : inspections)
    {
        const auto readiness = Readiness(inspection);
        const CString result = InspectionDisplayResult(inspection);
        if (readiness == InspectionReadiness::Invalid
            || readiness == InspectionReadiness::Waiting) continue;
        if (inspection.finalResult == result
            && (result == L"PASS" || result == L"DEFECT" || result == L"HOLD"))
            return &inspection;
    }
    return nullptr;
}

CString CDataManager::DisplayProductType() const
{
    if (apiInspection)
        return apiInspection->componentType == L"CAMERA_MODULE" ? CString(L"카메라 모듈") : apiInspection->componentType;
    return job.active && !job.productType.IsEmpty() ? job.productType : previewProductType;
}

CString CDataManager::StartBlockedReason(bool commandPending) const
{
    if (!machine.connected || !machine.fresh) return L"Arduino 미연결 · 최신 상태 확인 필요";
    if (commandPending || m_commandPending || m_operatorSequencePending) return simulation ?
        CString(L"이전 명령의 ACK / 상태 보고 대기 중") : CString(L"이전 요청의 송신 / MCU 보고 대기 중");
    if (machine.state == L"FAULT" || machine.faultCode != 0) return L"설비 FAULT 확인 필요";
    if (!simulation) {
        const auto blocked=MegaPreparationBlockedReason(L"START");
        if(!blocked.IsEmpty())return blocked;
        const auto workBlocked=WorkBlockedReason();
        if(!workBlocked.IsEmpty())return workBlocked;
        if(job.productType!=L"MIXED")return L"혼합 자동 운전용 작업 필요 · 기존 단일 품종 작업을 다른 품종에 사용하지 않음";
        const auto recipesBlocked=AutomaticRecipesBlockedReason();
        if(!recipesBlocked.IsEmpty())return recipesBlocked;
    }
    if (simulation && machine.mode != L"AUTO") return L"AUTO 모드 상태 보고 필요";
    if (simulation && (machine.state != L"STOPPED" || machine.inspectionBusy))
        return L"운전 정지 및 검사 종료 상태 보고 필요";
    if (machine.mainConveyor != L"STOP" || machine.subConveyor != L"STOP")
        return L"두 컨베이어 정지 상태 보고 필요";
    if (!apiConnected) return L"API 서버 미연결 · 작업 상태 확인 필요";
    if (!job.active) return L"서버의 활성 작업 확인 필요";
    if (job.productType != L"MIXED" && job.productType != L"MCP3008" && !IsCameraProduct(job.productType))
        return L"서버의 제품 종류 확인 필요";
    if (job.recipeId.IsEmpty()) return L"적용 레시피 확인 필요";
    const ULONGLONG now = GetTickCount64();
    if (!CameraFresh(L"TOP", now)) return L"TOP 카메라 미연결 또는 영상 수신 지연";
    if (!IsCameraProduct(job.productType)
        && (!CameraFresh(L"LEFT", now) || !CameraFresh(L"RIGHT", now)))
        return L"측면 카메라 미연결 또는 영상 수신 지연";
    if (!simulation && !pcInspectionOwner) return L"PC 검사 연결이 활성화되지 않음";
    return CString();
}

const CameraFrameSnapshot* CDataManager::Camera(const CString& channel) const
{
    for (const auto& frame : m_cameras)
        if (frame.channel == channel) return &frame;
    return nullptr;
}

bool CDataManager::PublishCameraFrame(const CameraFrameSnapshot& frame)
{
    // Reject malformed, stale/reordered, or fake live frames at the seam.
    // This method intentionally does not touch inspections, production,
    // storage receipts, events or any command queue.
    if (!frame.connected || frame.sequence == 0 || frame.receivedTick == 0
        || !frame.encodedImage || frame.encodedImage->empty()
        || (frame.demo && !simulation)) return false;
    for (auto& current : m_cameras)
    {
        if (current.channel != frame.channel) continue;
        if (frame.sequence <= current.sequence
            || (current.receivedTick != 0 && frame.receivedTick < current.receivedTick)) return false;
        current = frame;
        return true;
    }
    return false;
}

bool CDataManager::CameraFresh(const CString& channel, ULONGLONG nowTick, ULONGLONG maxAgeMs) const
{
    const auto* frame = Camera(channel);
    return frame && frame->connected && !frame->demo && frame->receivedTick != 0
        && frame->encodedImage && !frame->encodedImage->empty()
        && nowTick >= frame->receivedTick && nowTick - frame->receivedTick <= maxAgeMs;
}

void CDataManager::DisconnectCamera(const CString& channel)
{
    for (auto& frame : m_cameras)
    {
        if (frame.channel != channel) continue;
        // Keep the sequence watermark so queued older frames cannot restore
        // the old view after disconnect. The capture module owns a per-channel
        // monotonic sequence for the entire application session.
        frame.connected = false;
        frame.demo = false;
        frame.processingState = L"DISCONNECTED";
        frame.encodedImage.reset();
        frame.overlays.clear();
        return;
    }
}

const QualityAlert* CDataManager::SelectedAlert() const
{
    return selectedAlert >= 0 && selectedAlert < static_cast<int>(alerts.size())
        ? &alerts[static_cast<size_t>(selectedAlert)] : nullptr;
}

bool CDataManager::CanChangeJob() const
{
    return simulation && apiConnected && machine.connected && machine.fresh && !m_commandPending
        && !machine.inspectionBusy && machine.state == L"STOPPED"
        && machine.mainConveyor == L"STOP" && machine.subConveyor == L"STOP";
}

bool CDataManager::CheckDemoApi(const CString& operation)
{
    if (simulation && apiConnected) return true;
    Log(operation + L" 거부: 가상 Flask 연결 상태 확인 필요");
    return false;
}

bool CDataManager::StartDemoJob()
{
    if (!CheckDemoApi(L"작업 시작")) return false;
    if (!CanChangeJob() || job.active)
    {
        Log(L"작업 시작 거부: 작업 종료·최신 정지 상태·명령 완료 확인 필요");
        return false;
    }
    job.jobId.Format(L"JOB-DEMO-%03u", ++m_jobSequence);
    job.active = true;
    job.startedAt = NowText();
    production = {};
    Log(L"[가상 Flask 응답] 작업 시작: " + job.jobId + L" · AUTO 시작과 별개");
    return true;
}

bool CDataManager::FinishDemoJob()
{
    if (!CheckDemoApi(L"작업 종료")) return false;
    if (!CanChangeJob() || !job.active)
    {
        Log(L"작업 종료 거부: 진행 중 검사·출력·상태 유효성·명령 대기 확인 필요");
        return false;
    }
    job.active = false;
    Log(L"[가상 Flask 응답] 작업 종료: " + job.jobId);
    return true;
}

bool CDataManager::ApplyDemoRecipe(const CString& id)
{
    if (!CheckDemoApi(L"레시피 선택")) return false;
    if (!CanChangeJob() || job.active)
    {
        Log(L"레시피 변경 거부: 작업 종료와 최신 정지 상태 확인 필요");
        return false;
    }
    if (id != L"MCP3008-V1" && id != L"CAMERA-V1")
    {
        Log(L"레시피 선택 거부: 가상 시연에 등록되지 않은 ID");
        return false;
    }
    draftRecipeId = id;
    job.recipeId = id;
    job.recipeVersion = L"1.0";
    job.productType = id == L"MCP3008-V1" ? L"MCP3008" : L"카메라 모듈";
    Log(L"[가상 시연 전용] 레시피 스냅샷 적용: " + id
        + L" · 실제 MCU/AI 적용 절차는 팀 협의 필요");
    return true;
}

bool CDataManager::AcknowledgeDemoAlert(int index)
{
    if (!CheckDemoApi(L"품질 알림 확인")) return false;
    if (index < 0 || index >= static_cast<int>(alerts.size())) return false;
    auto& alert = alerts[static_cast<size_t>(index)];
    if (alert.status != L"REQUESTED")
    {
        Log(L"품질 알림 확인 생략: 이미 확인 또는 조치 기록된 알림");
        return false;
    }
    alert.status = L"ACKNOWLEDGED";
    alert.timeline.push_back(NowText() + L"  [가상] 관리자 확인 · 품질 회복 아님");
    Log(L"[가상 Flask 응답] " + alert.id + L" 알림 확인 · 설비 운전 상태 유지");
    return true;
}

bool CDataManager::SaveDemoAction(int index, const CString& note)
{
    if (!CheckDemoApi(L"조치 기록 저장")) return false;
    if (index < 0 || index >= static_cast<int>(alerts.size())) return false;
    CString trimmed(note);
    trimmed.Trim();
    if (trimmed.IsEmpty() || trimmed.GetLength() > 2000)
    {
        Log(L"조치 기록 거부: 메모를 1~2000자로 입력 필요");
        return false;
    }
    auto& alert = alerts[static_cast<size_t>(index)];
    alert.note = trimmed;
    alert.status = L"ACTION_RECORDED";
    alert.timeline.push_back(NowText() + L"  [가상] 조치 기록 저장 · 해결 판정 아님");
    Log(L"[가상 Flask 응답] " + alert.id + L" 조치 기록 저장 · 불량률 자동 초기화 없음");
    return true;
}

void CDataManager::SetMcuConnected(bool connected)
{
    if (!simulation)
    {
        Log(L"실제 MCU 연결 구현 전에는 가상 연결 조작 불가");
        return;
    }
    if (machine.connected == connected) return;
    ++m_connectionEpoch;
    ++m_connectivityGeneration;
    machine.connected = connected;
    machine.fresh = connected;
    machine.topIrKnown = machine.sideIrKnown = false;
    machine.lastTopSensorTick = machine.lastSideSensorTick = 0;
    // Last reported outputs/state remain unchanged on disconnect. UI must gate
    // them with connected/fresh and show unknown, never infer a stopped machine.
    if (connected)
    {
        machine.lastReceived = NowText();
        Log(L"[가상 MCU] 재연결 및 시연 상태 수신 · 실제 연결 아님");
    }
    else
        Log(L"[가상 MCU] 연결 해제 · 실제 설비 상태/미완료 명령 결과 확인 불가");
}

void CDataManager::SetApiConnected(bool connected)
{
    if (!simulation) return;
    if (apiConnected == connected) return;
    ++m_connectivityGeneration;
    apiConnected = connected;
    Log(connected ? L"[가상 Flask] 연결 복구 · 표시 데이터는 시연 스냅샷"
        : L"[가상 Flask] 연결 해제 · 마지막 이력 보존 / 변경 요청 제한");
}



// All methods below are UI-thread-only. Serial worker never mutates this store.
void CDataManager::InvalidateMegaPreparation()
{
    machine.preparationComplete=false;
    m_preparationReport={};
}
void CDataManager::ResetMegaPreparation()
{
    InvalidateContinuousRun(true);
    machine.manualProtocol=machine.manualActive=false;machine.manualTick=machine.manualToken=0;
    machine.manualSession.Empty();machine.manualKind.Empty();machine.manualResult.Empty();
    for(auto& angle:machine.manualTarget)angle=-1;
    InvalidateMegaPreparation();m_preparationTimingMs={};
    machine.requestedSession.Empty();machine.sessionWritten=machine.sessionEcho=machine.externalSessionConfirmed=false;
    machine.lastPongTick=machine.preparationTick=machine.statusBeginTick=machine.auxTick=0;
    machine.preparationParts=0;machine.preparationComplete=false;
    machine.mainPwmKnown=machine.auxKnown=machine.auxReady=false;
    machine.operatorEmptyConfirmed=machine.resumeConfirmed=machine.clearEcho=false;
    for(int i=0;i<2;++i){machine.homeReady[i]=false;machine.axisMoving[i]=false;machine.homeAngle[i]=-1;}
    machine.topClear=machine.sideClear=false;
}
void CDataManager::ExpectMegaSession(const CString& name)
{
    InvalidateContinuousRun();
    InvalidateMegaPreparation();
    machine.requestedSession=name;machine.sessionWritten=machine.sessionEcho=machine.externalSessionConfirmed=false;
    machine.lastPongTick=0;machine.requestContext={};machine.lastInspectionRequest=0;
}
bool CDataManager::MegaOutputsOff() const
{
    return !machine.manualActive && machine.preparationComplete && machine.mainPwmKnown && machine.mainPwm==0 &&
        machine.auxKnown && machine.auxPwm==0 && machine.auxPending==0 &&
        !machine.axisMoving[0]&&!machine.axisMoving[1];
}
CString CDataManager::EstopBlockedReason(bool allowRecoveryLatch) const {
    const auto& s=machine;const auto now=GetTickCount64();
    if(!s.estopSupported)return {}; // Old firmware remains compatible; UI says unverified.
    if(!s.estopKnown||!s.estopTick||now<s.estopTick||now-s.estopTick>3000)
        return L"비상정지 NC 입력 최신 보고 미확인 · 입력 정상/래치 해제 추정 금지";
    if(s.estopOpen)return L"비상정지 NC 접점 OPEN · 물리 버튼 해제·배선 확인 후 복구 필요";
    if(s.estopLatched&&!allowRecoveryLatch)return L"비상정지 래치 유지 · 비움 확인 → 복구 승인 → 회차 정리 필요";
    return {};
}
CString CDataManager::ManualBlockedReason() const
{
    const auto& s=machine;const auto now=GetTickCount64();
    if(!s.connected||!s.fresh)return L"MCU 최신 상태 확인 필요";
    if(s.continuousEnabled)return L"연속 자동 운전 중 · 운전 정지 후 수동 점검 가능";
    const auto estop=EstopBlockedReason();if(!estop.IsEmpty())return estop;
    if(s.stopRequested||s.auxStopLatch||s.reportedMcuState==L"STOPPED"||s.reportedMcuState==L"FAULT")return L"정지 원인 확인 후 기존 오류 복구 필요";
    if(!s.externalSessionConfirmed||s.requestedSession!=s.mcuSession)return L"외부 SESSION 접수 확인 필요";
    if(s.mode!=L"BENCH")return L"점검 모드(BENCH)로 전환 필요";
    if(!s.manualProtocol)return L"실제 수동 제어 지원 펌웨어(v0.4) 보고 필요";
    if(s.manualSession!=s.mcuSession||!s.manualTick||now<s.manualTick||now-s.manualTick>3000)return L"수동 제어 상태 보고 만료";
    if(s.manualActive)return L"수동 명령 처리 중 · STOP 또는 종료 대기";
    if(s.reportedMcuState!=L"IDLE"||s.mcuPassage||s.mcuRequest||s.inspectionBusy||s.linkPhase!=L"NONE")return L"회차 종료·비움 확인·CLEAR 후 수동 점검 가능";
    if(!MegaOutputsOff()||!s.auxReady)return L"메인·보조·예약·서보 명령 종료 보고 필요";
    if((s.topIrKnown&&s.topIr)||(s.sideIrKnown&&s.sideIr))return L"TOP/SIDE 센서 감지 중 · 비움 확인 후 수동 구동 가능";
    return {};
}
CString CDataManager::MegaPreparationBlockedReason(const CString& cmd,const CString& arg) const
{
    const auto& s=machine;
    if(!s.connected||!s.fresh)return L"MCU 최신 상태 확인 필요";
    if(cmd==L"PING")return s.externalSessionConfirmed&&s.mode==L"LIVE"?CString():CString(L"외부 세션과 LIVE 보고 필요");
    if(s.continuousEnabled&&cmd!=L"BENCH")return cmd==L"START"?
        CString(L"연속 자동 운전 유지 중 · START 추가 요청 불필요"):CString(L"연속 자동 운전 중 · 운전 정지 후 준비·수동 명령 가능");
    if(cmd==L"HOME1"||cmd==L"HOME2"||cmd==L"START"||(cmd==L"MODE"&&arg==L"LIVE")||cmd==L"CLEAR"||cmd==L"RESUME"){
        const auto estop=EstopBlockedReason(cmd==L"RESUME");if(!estop.IsEmpty())return estop;
    }
    if(!s.preparationComplete)return L"STATUS 준비 정보 전체 수신 대기";
    if(!MegaOutputsOff())return L"메인·보조 출력/예약·서보 명령 정지 보고 필요";
    const bool idle=s.reportedMcuState==L"IDLE";
    const bool cancelled=s.reportedMcuState==L"STOPPED"||s.reportedMcuState==L"FAULT";
    if(cmd==L"BENCH")return idle||cancelled?CString():CString(L"먼저 운전 정지 후 BENCH 전환");
    if(cmd==L"VERIFYEMPTY")return (!cancelled||s.mode==L"BENCH")&&(cancelled||s.reportedMcuState==L"WAIT_CLEAR")&&(s.auxPhase==6||s.auxPhase==7)?
        CString():CString(L"보조 완료/취소 후 실제 비움 확인 필요; 정상 메인 경로는 CLEAR로 확인");
    if(cmd==L"RESUME")return cancelled&&s.mode==L"BENCH"&&s.operatorEmptyConfirmed&&s.auxPhase==0?
        CString():CString(L"BENCH → VERIFYEMPTY 보고 후 RESUME 필요");
    if(cmd==L"CLEAR") {
        if(!(idle||cancelled||s.reportedMcuState==L"WAIT_CLEAR")||!s.auxReady||
            (s.linkPhase!=L"NONE"&&s.linkPhase!=L"EMPTY_CONFIRMED")||!s.topClear||!s.sideClear)
            return L"보조 준비·비움과 두 센서 CLEAR 보고 필요";
        if(cancelled&&!s.resumeConfirmed)return L"취소 회차는 VERIFYEMPTY → RESUME → CLEAR 순서 필요";
        return {};
    }
    if(!idle||s.stopRequested)return L"IDLE 및 명시적 CLEAR 복구 확인 필요";
    if(!s.auxReady||(s.linkPhase!=L"NONE"&&s.linkPhase!=L"EMPTY_CONFIRMED"))return L"보조 준비/비움 보고 필요";
    // v0.3 MODE BENCH accepts stopped IDLE even before external SESSION.
    if(cmd==L"MODE"&&arg==L"BENCH")return {};
    if(cmd==L"SESSION")return s.mode==L"BENCH"&&ValidMegaSession(CStringA(arg).GetString())?CString():CString(L"SESSION: 정지 BENCH, 1~16자 A-Z/0-9/_/-; BENCH_LOCAL 금지");
    if(!s.externalSessionConfirmed||s.requestedSession!=s.mcuSession)return L"외부 SESSION 송신·접수·STATUS 일치 확인 필요";
    if(cmd==L"MODE")return arg==L"LIVE"||arg==L"BENCH"?CString():CString(L"MODE BENCH/LIVE만 지원");
    if(cmd==L"HOME1"||cmd==L"HOME2"){
        if(s.mode!=L"BENCH")return L"HOME은 정지된 BENCH에서 명시 요청";
        if((s.topIrKnown&&s.topIr)||(s.sideIrKnown&&s.sideIr))return L"TOP/SIDE 센서 감지 중 · 비움 확인 후 HOME 가능";
        return {};
    }
    if(cmd!=L"START")return L"이번 단계에서 지원하지 않는 장비 명령";
    if(!s.auxReady||(s.linkPhase!=L"NONE"&&s.linkPhase!=L"EMPTY_CONFIRMED"))return L"보조 준비/비움 미확인";
    if(!s.homeReady[0]||!s.homeReady[1])return L"S1/S2 HOME_READY 보고 필요 (물리 위치 미계측)";
    if(!s.timingReady[0]||!s.timingReady[1]||!s.timingReady[2]||!s.topClear||!s.sideClear)return L"시간 설정과 TOP/SIDE CLEAR 보고 필요";
    if(s.mode!=L"LIVE")return L"AI 운전은 MODE LIVE 보고 필요";
    const auto now=GetTickCount64();
    if(!s.lastPongTick||now<s.lastPongTick||now-s.lastPongTick>=2500)return L"LIVE PONG 신선도 확인 필요";
    return {};
}
void CDataManager::ReleaseAfterMegaClear()
{
    InvalidateContinuousRun();
    machine.stopRequested=machine.stopWritten=false;machine.state=machine.reportedMcuState;
    machine.processStep=machine.state;machine.faultCode=0;machine.faultMessage.Empty();machine.requestContext={};
    Log(L"[명시 복구] CLEAR 후 MCU IDLE/출력 보고 확인 · 자동 HOME/START 없음");
}
void CDataManager::SetSerialLink(bool connected, std::uint64_t generation)
{
    if (simulation) return;
    ++m_connectionEpoch; ++m_connectivityGeneration;
    ResetMegaPreparation();
    machine.estopSupported=machine.estopKnown=machine.estopOpen=machine.estopLatched=false;machine.estopTick=0;
    environmentLastReceivedTick=0;
    environmentProtocol=false;environmentApplyUncertain=false;
    InvalidateEnvironmentThresholds(L"COM 연결 변경 · 현재 MCU 적용값 미확인");
    machine.connected=connected; machine.fresh=false;
    machine.topIrKnown=machine.sideIrKnown=false;
    machine.lastTopSensorTick=machine.lastSideSensorTick=0;
    machine.serialGeneration=generation; machine.lastSerialTick=0;
    machine.requestContext={};machine.mcuSession.Empty();machine.mcuView.Empty();
    machine.mcuPassage=machine.mcuRequest=machine.lastInspectionRequest=0;
    machine.reportedMcuState.Empty();machine.stopWritten=false;
    machine.state=machine.stopRequested?L"STOP_PENDING":L"UNKNOWN";
    machine.processStep=machine.state;machine.inspectionBusy=false;
    machine.mainConveyor=machine.subConveyor=machine.servoState=L"UNKNOWN";
    Log(connected?L"[Serial] 포트 연결 · MCU 상태/외부 SESSION 준비 대기":
        L"[Serial] 연결 해제 · 물리 정지 미확인 · 자동 재개 없음");
}
void CDataManager::MarkSerialStopRequested()
{
    InvalidateContinuousRun();
    machine.manualActive=false;
    machine.stopRequested=true;machine.stopWritten=false;machine.requestContext={};
    machine.operatorEmptyConfirmed=machine.resumeConfirmed=machine.clearEcho=false;
    InvalidateMegaPreparation();
    machine.inspectionBusy=false;
    if(machine.state!=L"FAULT" && machine.faultCode==0)machine.state=L"STOP_PENDING";
    machine.processStep=machine.state;
    Log(L"[Serial] 정지 요청 잠금 · 이전 검사 요청 무효 · 물리 정지 미확인");
}
void CDataManager::MarkSerialStopWritten(){machine.stopWritten=true;}
void CDataManager::ExpireSerialStatus(ULONGLONG now)
{
    if (simulation) return;
    if(machine.continuousKnown&&(now<machine.continuousTick||now-machine.continuousTick>3000))InvalidateContinuousRun();
    if(machine.estopKnown&&(now<machine.estopTick||now-machine.estopTick>3000))machine.estopKnown=false;
    if(machine.preparationComplete&&now>=machine.preparationTick&&now-machine.preparationTick>3000)InvalidateMegaPreparation();
    if(m_preparationReport.active && now>=m_preparationReport.values.statusBeginTick &&
        now-m_preparationReport.values.statusBeginTick>=2000)m_preparationReport={};
    // STATUS freshness cannot make an old edge report current again. Each
    // sensor needs its own explicit value within the same bounded lifetime.
    if (machine.topIrKnown && now>=machine.lastTopSensorTick &&
        now-machine.lastTopSensorTick>3000) machine.topIrKnown=false;
    if (machine.sideIrKnown && now>=machine.lastSideSensorTick &&
        now-machine.lastSideSensorTick>3000) machine.sideIrKnown=false;
    if (!simulation && machine.connected && machine.fresh &&
        now>=machine.lastSerialTick && now-machine.lastSerialTick>3000)
    {
        machine.fresh=false;machine.requestContext={};
        InvalidateContinuousRun();
        machine.externalSessionConfirmed=false;InvalidateMegaPreparation();machine.lastPongTick=0;
        machine.topIrKnown=machine.sideIrKnown=false;
        Log(L"[Serial] MCU 상태 3초 만료 · 출력/위치 확인 불가");
    }
}
void CDataManager::ApplyMegaMessage(const MegaMessage& message,std::uint64_t generation,ULONGLONG now)
{
    if (simulation || !machine.connected || generation!=machine.serialGeneration) return;
    const auto wide=[](const std::string& text){return CString(CStringA(text.c_str()));};
    Log(L"[Mega RX] "+wide(message.raw));
    if(message.raw.rfind("ESTOP_PIN=",0)==0||message.fields.count("NC_OPEN")||message.fields.count("LATCH")){
        machine.estopSupported=true;
        std::uint32_t open=0,latch=0;
        if(!message.valid||!message.UInt("NC_OPEN",open)||!message.UInt("LATCH",latch)){
            machine.estopKnown=false;InvalidateMegaPreparation();Log(L"[ESTOP] 입력 보고 해석 실패 · 동작 요청 제한");return;
        }
        machine.estopKnown=true;machine.estopOpen=open!=0;machine.estopLatched=latch!=0;machine.estopTick=now;
        if(open||latch){machine.requestContext={};InvalidateContinuousRun();}
        return; // Never refresh process STATUS, preparation, or PONG freshness.
    }
    if (!message.valid) {
        if(message.kind==MegaMessageKind::RunStatus||message.raw.rfind("RUN_STATUS ",0)==0)InvalidateContinuousRun();
        InvalidateMegaPreparation();Log(L"[Mega 해석 오류] "+wide(message.error));return;
    }
    if(message.kind==MegaMessageKind::RunStatus){
        std::uint32_t enabled=0,input=0,passage=0;
        message.UInt("ENABLED",enabled);message.UInt("INPUT_ALLOWED",input);message.UInt("PASSAGE",passage);
        machine.continuousSupported=true;
        const auto phase=message.Get("PHASE");
        const bool phaseMatches=!enabled||
            (phase=="WAIT_PRODUCT"&&machine.reportedMcuState==L"WAIT_PRODUCT"&&passage==0)||
            (phase=="AUX_FINISH_WAIT"&&machine.reportedMcuState==L"RUN_AUX_FINISH_WAIT")||
            (phase=="SENSOR_CLEAR_WAIT"&&machine.reportedMcuState==L"RUN_SENSOR_CLEAR_WAIT")||
            (phase=="PROCESSING"&&machine.reportedMcuState!=L"IDLE"&&machine.reportedMcuState!=L"WAIT_PRODUCT"&&
                machine.reportedMcuState!=L"RUN_AUX_FINISH_WAIT"&&machine.reportedMcuState!=L"RUN_SENSOR_CLEAR_WAIT");
        if(!machine.fresh||now<machine.lastSerialTick||now-machine.lastSerialTick>3000||
            wide(message.Get("SESSION"))!=machine.mcuSession||passage!=machine.mcuPassage||!phaseMatches||
            (enabled&&(!machine.externalSessionConfirmed||machine.requestedSession!=machine.mcuSession||machine.mode!=L"LIVE"||
                machine.stopRequested||machine.reportedMcuState==L"STOPPED"||machine.reportedMcuState==L"FAULT"||
                machine.estopOpen||machine.estopLatched))){
            Log(L"[RUN_STATUS 기록만] 세션·회차·최신 상태·정지 조건 불일치");return;
        }
        machine.continuousKnown=true;machine.continuousEnabled=enabled!=0;machine.inputAllowed=input!=0;
        machine.continuousTick=now;machine.continuousGeneration=generation;machine.continuousPassage=passage;
        machine.continuousSession=wide(message.Get("SESSION"));machine.continuousPhase=wide(message.Get("PHASE"));
        return; // RUN_STATUS never renews STATUS, preparation, PONG, or output evidence.
    }
    if(message.raw.rfind("MANUAL_STATUS ",0)==0) {
        std::uint32_t version=0,active=0,token=0,limit=0;
        const auto kind=message.Get("KIND"), result=message.Get("RESULT");
        bool valid=message.UInt("V",version)&&version==1&&message.UInt("ACTIVE",active)&&active<=1&&
            message.UInt("TOKEN",token)&&message.UInt("MAX_MS",limit)&&limit==5000&&
            machine.externalSessionConfirmed&&wide(message.Get("SESSION"))==machine.requestedSession&&
            machine.requestedSession==machine.mcuSession&&
            (kind=="IDLE"||kind=="MAIN"||kind=="AUX"||kind=="SERVO")&&
            (result=="READY"||result=="ACCEPTED"||result=="DONE"||result=="CANCELLED");
        int angles[3]{};
        const char* fields[]={"S1","S2","S3"};
        for(unsigned i=0;i<3;++i){std::uint32_t angle=0;const auto value=message.Get(fields[i]);
            if(value=="-1")angles[i]=-1;else if(message.UInt(fields[i],angle)&&angle<=180)angles[i]=static_cast<int>(angle);else valid=false;}
        if(machine.stopRequested&&active)return; // A late pre-STOP packet cannot restore an active command.
        if(valid){machine.manualProtocol=true;machine.manualActive=active!=0;machine.manualTick=now;
            machine.manualToken=token;machine.manualSession=wide(message.Get("SESSION"));
            machine.manualKind=wide(kind);machine.manualResult=wide(result);
            for(unsigned i=0;i<3;++i)machine.manualTarget[i]=angles[i];
        } else {machine.manualProtocol=false;machine.manualTick=0;}
        return; // Manual packets never renew the authoritative MCU STATUS freshness.
    }
    // Freshness is not extended by a partial report, even if RX is continuous.
    if(machine.preparationComplete && (now<machine.preparationTick || now-machine.preparationTick>3000))
        InvalidateMegaPreparation();
    const auto sensorValue=[&](const char* field,bool& value,bool& known,ULONGLONG& tick) {
        if (!message.fields.count(field)) return;
        std::uint32_t low=0;
        if (!message.UInt(field,low) || low>1) {known=false;InvalidateMegaPreparation();return;}
        const bool changed=known && value!=(low!=0);
        const bool snapshotSensor=message.kind==MegaMessageKind::Other &&
            message.raw.rfind("TOP_LOW=",0)==0 && m_preparationReport.active && m_preparationReport.header;
        if(snapshotSensor){
            // LOW is valid diagnostic state. Keep this complete STATUS assembly;
            // START/CLEAR and movement gates still reject occupied sensors.
            if(changed)machine.preparationComplete=false;
        }else if(low || changed)InvalidateMegaPreparation(); // asynchronous edges still cancel assembly
        value=low!=0;known=true;tick=now;
    };
    if (message.kind==MegaMessageKind::Boot)
    {
        machine.estopSupported=machine.estopKnown=machine.estopOpen=machine.estopLatched=false;machine.estopTick=0;
        environmentProtocol=false;environmentLastReceivedTick=0;environmentApplyUncertain=false;
        InvalidateEnvironmentThresholds(L"MCU 재부팅 · 현재 적용값 미확인 · 자동 재적용 없음");
        ++m_connectionEpoch;ResetMegaPreparation();
        machine.requestContext={};machine.mcuSession.Empty();
        machine.mcuPassage=machine.mcuRequest=machine.lastInspectionRequest=0;
        machine.fresh=false;machine.inspectionBusy=false;machine.stopWritten=false;
        machine.topIrKnown=machine.sideIrKnown=false;
        machine.lastTopSensorTick=machine.lastSideSensorTick=0;
        machine.state=machine.stopRequested?L"STOP_PENDING":L"UNKNOWN";
        Log(L"[Mega 재부팅 안내] 회차 무효 · 자동 세션/재개 없음");return;
    }
    if (message.kind==MegaMessageKind::Status || message.kind==MegaMessageKind::State)
    {
        const CString session=wide(message.Get("SESSION"));
        std::uint32_t passage=0,request=machine.mcuRequest;message.UInt("PASSAGE",passage);
        if(message.kind==MegaMessageKind::Status)message.UInt("REQUEST",request);
        const bool runContextChanged=machine.mcuSession!=session||machine.mcuPassage!=passage;
        const bool contextChanged=machine.mcuSession!=session || machine.mcuPassage!=passage ||
            machine.reportedMcuState!=wide(message.Get("STATE")) ||
            (message.kind==MegaMessageKind::Status && (machine.mode!=wide(message.Get("MODE")) || machine.mcuRequest!=request));
        if(contextChanged) {
            if(runContextChanged){machine.continuousKnown=false;machine.inputAllowed=false;}
            machine.preparationComplete=false;
            // A STATUS header defines the incoming context; an asynchronous
            // STATE change invalidates a report already being assembled.
            if(message.kind==MegaMessageKind::State)m_preparationReport={};
        }
        if(machine.externalSessionConfirmed&&machine.requestedSession!=session){++m_connectionEpoch;ResetMegaPreparation();}
        if (machine.mcuSession!=session) {
            machine.requestContext={};machine.lastInspectionRequest=0;
            machine.topIrKnown=machine.sideIrKnown=false;
            machine.lastTopSensorTick=machine.lastSideSensorTick=0;
        }
        machine.mcuSession=session;message.UInt("PASSAGE",machine.mcuPassage);
        machine.reportedMcuState=wide(message.Get("STATE"));
        if(machine.reportedMcuState==L"STOPPED"||machine.reportedMcuState==L"FAULT"||
            (message.kind==MegaMessageKind::Status&&message.Get("MODE")=="BENCH"))InvalidateContinuousRun();
        machine.lastSerialTick=now;machine.fresh=true;machine.lastReceived=NowText();
        if (message.kind==MegaMessageKind::Status) {
            machine.mode=wide(message.Get("MODE"));message.UInt("REQUEST",machine.mcuRequest);
            if(machine.sessionWritten&&machine.sessionEcho&&session==machine.requestedSession)
                machine.externalSessionConfirmed=true;
        }
        if (!machine.stopRequested) {
            machine.state=machine.reportedMcuState;machine.processStep=machine.state;
            machine.inspectionBusy=machine.state==L"WAIT_TOP_RESULT" || machine.state==L"WAIT_SIDE_RESULT";
        }
        if (machine.reportedMcuState==L"FAULT") {machine.state=L"FAULT";machine.processStep=L"FAULT";}
        if (machine.requestContext.valid && (machine.requestContext.session!=message.Get("SESSION") ||
            machine.requestContext.passage!=machine.mcuPassage || !machine.inspectionBusy ||
            (message.kind==MegaMessageKind::Status && machine.requestContext.request!=machine.mcuRequest)))
            machine.requestContext={};
        std::uint32_t pwm;
        if (message.UInt("MOTOR_PWM",pwm) && (!machine.stopRequested || pwm==0)) {
            if(!machine.mainPwmKnown || pwm!=machine.mainPwm)InvalidateMegaPreparation();
            CString value;value.Format(L"PWM %u (MCU 출력)",pwm);machine.mainConveyor=pwm?value:CString(L"STOP");
        }
        sensorValue("TOP_LOW",machine.topIr,machine.topIrKnown,machine.lastTopSensorTick);
        sensorValue("SIDE_LOW",machine.sideIr,machine.sideIrKnown,machine.lastSideSensorTick);
    }
    else if (message.kind==MegaMessageKind::Sensor) {
        if(message.Get("SENSOR")=="TOP")
            sensorValue("LOW",machine.topIr,machine.topIrKnown,machine.lastTopSensorTick);
        else sensorValue("LOW",machine.sideIr,machine.sideIrKnown,machine.lastSideSensorTick);
    }
    else if (message.kind==MegaMessageKind::Other &&
        (message.fields.count("TOP_LOW") || message.fields.count("SIDE_LOW"))) {
        sensorValue("TOP_LOW",machine.topIr,machine.topIrKnown,machine.lastTopSensorTick);
        sensorValue("SIDE_LOW",machine.sideIr,machine.sideIrKnown,machine.lastSideSensorTick);
    }
    else if (message.kind==MegaMessageKind::Output) {
        std::uint32_t pwm=0;message.UInt("MAIN_PWM",pwm);
        if(!machine.stopRequested || pwm==0) {
            CString value;value.Format(L"PWM %u (MCU 출력)",pwm);machine.mainConveyor=pwm?value:CString(L"STOP");
        }
    }
    else if (message.kind==MegaMessageKind::Inspect) {
        std::uint32_t passage=0,request=0;message.UInt("PASSAGE",passage);message.UInt("REQUEST",request);
        const auto expected=message.Get("VIEW")=="TOP"?L"WAIT_TOP_RESULT":L"WAIT_SIDE_RESULT";
        if(machine.stopRequested || !machine.externalSessionConfirmed || !machine.fresh || machine.mcuSession!=wide(message.Get("SESSION")) ||
            machine.mcuPassage!=passage || machine.reportedMcuState!=expected ||
            request<=machine.lastInspectionRequest)
        {Log(L"[INSPECT 기록만] 정지/중복/회차·상태 불일치 · 검사 실행 없음");return;}
        InvalidateMegaPreparation();
        machine.lastInspectionRequest=request;machine.mcuRequest=request;machine.mcuView=wide(message.Get("VIEW"));
        machine.requestContext={generation,message.Get("SESSION"),message.Get("VIEW"),passage,request,true};
        Log(L"[INSPECT 수신] 요청 문맥 보존 · 실행/송신은 검사 연결부에서 확인");
    }
    else if (message.kind==MegaMessageKind::Halt) {
        InvalidateContinuousRun();
        machine.requestContext={};machine.inspectionBusy=false;
        InvalidateMegaPreparation();
        machine.faultMessage=wide(message.Get("REASON"));
        if(machine.stopRequested && machine.stopWritten &&
            (message.Get("REASON")=="USER_BANG" || message.Get("REASON")=="USER_STOP")) {
            if(machine.state!=L"FAULT")machine.state=L"STOPPED";
            machine.processStep=machine.state;
        }
        Log(L"[HALT 보고] 물리 정지/배출 확인과 별개 · 정지 잠금 유지");
    }
    if(message.kind==MegaMessageKind::Error)InvalidateMegaPreparation();
    // Echo/PONG and live state remain immediate; preparation is atomic.
    if(message.raw.rfind("SESSION=",0)==0&&machine.sessionWritten&&wide(message.Get("SESSION"))==machine.requestedSession)
        machine.sessionEcho=true;
    if(message.raw.rfind("PONG SESSION=",0)==0&&machine.externalSessionConfirmed&&wide(message.Get("SESSION"))==machine.requestedSession)
        machine.lastPongTick=now;
    ApplyPreparationReport(message,now);
}

void CDataManager::InvalidateContinuousRun(bool resetSupport){
    if(resetSupport)machine.continuousSupported=false;
    machine.continuousKnown=machine.continuousEnabled=machine.inputAllowed=false;machine.continuousTick=0;
    machine.continuousGeneration=0;machine.continuousPassage=0;machine.continuousSession.Empty();machine.continuousPhase.Empty();
}

bool CDataManager::ContinuousRunFresh(ULONGLONG now) const {
    const auto& s=machine;
    return s.connected&&s.fresh&&s.continuousSupported&&s.continuousKnown&&s.continuousTick&&
        now>=s.continuousTick&&now-s.continuousTick<=3000&&now>=s.lastSerialTick&&now-s.lastSerialTick<=3000&&
        s.continuousGeneration==s.serialGeneration&&s.continuousSession==s.mcuSession&&s.continuousPassage==s.mcuPassage&&
        (!s.continuousEnabled||(!s.stopRequested&&s.externalSessionConfirmed&&s.requestedSession==s.mcuSession&&s.mode==L"LIVE"));
}

void CDataManager::ApplyPreparationReport(const MegaMessage& message,ULONGLONG now)
{
    const auto wide=[](const std::string& text){return CString(CStringA(text.c_str()));};
    auto& report=m_preparationReport;
    if(report.active && (now<report.values.statusBeginTick || now-report.values.statusBeginTick>=2000))report={};
    if(message.raw.rfind("LINK_STATUS ",0)==0) {
        report={};report.active=true;report.values.statusBeginTick=now;
        report.values.linkPhase=wide(message.Get("PHASE"));
        if(report.values.linkPhase.IsEmpty()){InvalidateMegaPreparation();return;}
        if(machine.linkPhase!=report.values.linkPhase)machine.preparationComplete=false;
    }
    auto& next=report.values;
    const auto changed=[&](bool different){if(different)machine.preparationComplete=false;};
    if(message.raw.rfind("LINK_AUX ",0)==0) {
        std::uint32_t ready=0,phase=0,latch=0;
        // Preserve signed output for diagnostics; preparation still requires zero output.
        if(!message.UInt("READY",ready)||ready>1||!message.UInt("PHASE",phase)||phase>7||
            !message.UInt("STOP_LATCH",latch)||latch>1||message.Get("PWM").empty()||message.Get("PENDING").empty()) {
            InvalidateMegaPreparation();return;
        }
        const auto signedPwm=[&](const char* key,int& output){
            auto text=message.Get(key);const bool negative=!text.empty()&&text[0]=='-';std::uint32_t value=0;
            if(!manual_control::Number(negative?text.substr(1):text,192,value))return false;
            output=negative?-static_cast<int>(value):static_cast<int>(value);return true;
        };
        int pwm=0,pending=0;
        if(!signedPwm("PWM",pwm)||!signedPwm("PENDING",pending)){InvalidateMegaPreparation();return;}
        changed(!machine.auxKnown||machine.auxPwm!=pwm||machine.auxPending!=pending||
            machine.auxReady!=(ready!=0)||machine.auxPhase!=phase||machine.auxStopLatch!=(latch!=0));
        machine.subConveyor=pwm>0?L"FORWARD":pwm<0?L"REVERSE":pending!=0?L"QUEUED":L"STOP";
        if(report.active && !report.header) {
            next.auxKnown=true;next.auxPwm=pwm;next.auxPending=pending;next.auxReady=ready!=0;
            next.auxPhase=phase;next.auxStopLatch=latch!=0;next.auxTick=now;
        }
    }
    if(message.kind==MegaMessageKind::Status) {
        if(!report.active||report.header){InvalidateMegaPreparation();return;}
        report.header=true;next.serialGeneration=machine.serialGeneration;next.mcuSession=machine.mcuSession;
        next.reportedMcuState=machine.reportedMcuState;next.mode=machine.mode;
        next.mcuPassage=machine.mcuPassage;next.mcuRequest=machine.mcuRequest;
    }
    const bool collecting=report.active&&report.header;
    if(message.kind==MegaMessageKind::Output) {
        std::uint32_t pwm=0;message.UInt("MAIN_PWM",pwm);
        changed(!machine.mainPwmKnown||machine.mainPwm!=pwm);
        if(collecting){next.mainPwm=pwm;next.mainPwmKnown=true;next.preparationParts|=1;}
    }
    const char* times[]={"SET_TOP","SET_SIDE","SET_MOVE2"};
    for(unsigned i=0;i<3;++i)if(message.fields.count(times[i])) {
        std::uint32_t value=0;
        if(!message.UInt(times[i],value)&&message.Get(times[i])!="UNSET"){InvalidateMegaPreparation();return;}
        changed(m_preparationTimingMs[i]!=value);
        if(collecting){report.timingMs[i]=value;next.timingReady[i]=value>0;next.preparationParts|=2u<<i;}
    }
    for(unsigned i=0;i<2;++i)if(message.raw.rfind(i?"S2 ":"S1 ",0)==0) {
        std::uint32_t value=0;
        for(const auto* field:{"MOVING","HOME_READY"})if(message.fields.count(field)) {
            if(!message.UInt(field,value)||value>1){InvalidateMegaPreparation();return;}
            const bool moving=field[0]=='M';
            changed((moving?machine.axisMoving[i]:machine.homeReady[i])!=(value!=0));
            if(collecting) {
                if(moving)next.axisMoving[i]=value!=0;else next.homeReady[i]=value!=0;
                next.preparationParts|=(moving?128u:16u)<<i;
            }
        }
        if(message.fields.count("HOME")) {
            // -1 is the MCU's explicit unconfigured value, not a valid HOME.
            if(message.Get("HOME")=="-1")value=static_cast<std::uint32_t>(-1);
            else if(!message.UInt("HOME",value)||value>180){InvalidateMegaPreparation();return;}
            const int home=message.Get("HOME")=="-1"?-1:static_cast<int>(value);
            changed(machine.homeAngle[i]!=home);if(collecting)next.homeAngle[i]=home;
        }
    }
    if(message.fields.count("TOP_CLEAR")||message.fields.count("SIDE_CLEAR")) {
        std::uint32_t top=0,side=0;
        if(!message.UInt("TOP_CLEAR",top)||top>1||!message.UInt("SIDE_CLEAR",side)||side>1){InvalidateMegaPreparation();return;}
        changed(machine.topClear!=(top!=0)||machine.sideClear!=(side!=0));
        if(collecting){next.topClear=top!=0;next.sideClear=side!=0;next.preparationParts|=64;}
    }
    if(message.raw.rfind("CLEAR_MS=",0)!=0)return;
    if(collecting&&next.preparationParts==511&&next.auxKnown&&machine.fresh&&
        next.serialGeneration==machine.serialGeneration&&next.mcuSession==machine.mcuSession&&
        next.reportedMcuState==machine.reportedMcuState&&next.mode==machine.mode&&
        next.mcuPassage==machine.mcuPassage&&next.mcuRequest==machine.mcuRequest&&
        now>=next.auxTick&&now-next.auxTick<2000) {
        machine.mainPwm=next.mainPwm;machine.mainPwmKnown=next.mainPwmKnown;
        machine.auxKnown=next.auxKnown;machine.auxReady=next.auxReady;machine.auxPhase=next.auxPhase;
        machine.auxStopLatch=next.auxStopLatch;machine.auxPwm=next.auxPwm;machine.auxPending=next.auxPending;
        machine.linkPhase=next.linkPhase;machine.auxTick=next.auxTick;
        for(unsigned i=0;i<2;++i){machine.homeReady[i]=next.homeReady[i];machine.axisMoving[i]=next.axisMoving[i];machine.homeAngle[i]=next.homeAngle[i];}
        for(unsigned i=0;i<3;++i)machine.timingReady[i]=next.timingReady[i];
        machine.topClear=next.topClear;machine.sideClear=next.sideClear;
        machine.statusBeginTick=next.statusBeginTick;machine.preparationParts=next.preparationParts;
        m_preparationTimingMs=report.timingMs;machine.preparationTick=now;machine.preparationComplete=true;
    }
    report={};
}



namespace {
CString Read(const CString& file,const CString& section,const wchar_t* key){
    wchar_t b[1024]{};GetPrivateProfileStringW(section,key,L"",b,1024,file);return CString(b);
}
const OperatorRecipe* Match(const CDataManager& d,const CString& token){
    const OperatorRecipe* selected=nullptr;
    for(const auto& r:d.operations.Recipes())if(r.id+L"@"+r.version==token){if(selected)return nullptr;selected=&r;}
    return selected;
}
}
bool CDataManager::LoadLocalWorkRecipes(const CString& path){
    if(simulation)return false;
    const auto count=GetPrivateProfileIntW(L"Catalog",L"Count",0,path);
    if(count<1||count>100){Log(L"[로컬 레시피] 명시 목록 미설정 · 운전 제한");return false;}
    std::vector<OperatorRecipe> values;
    for(UINT i=1;i<=count;++i){CString section;section.Format(L"Recipe%u",i);OperatorRecipe r;
        r.id=Read(path,section,L"Id");r.version=Read(path,section,L"Version");r.productType=Read(path,section,L"Product");
        r.label=Read(path,section,L"Label");r.modelVersion=Read(path,section,L"ModelVersion");r.criteriaVersion=Read(path,section,L"CriteriaVersion");
        r.cameraRecipeToken=Read(path,section,L"CameraRecipe");r.mcpRecipeToken=Read(path,section,L"McpRecipe");
        if((r.id+L"@"+r.version).GetLength()>64||r.modelVersion.IsEmpty()||r.criteriaVersion.IsEmpty()){Log(L"[로컬 레시피] 키/모델/기준 버전 오류");return false;}
        values.push_back(r);
    }
    CString error;const bool ok=operations.SetRecipes(values,L"LOCAL_FILE: "+path,error);
    Log(ok?L"[로컬 레시피 목록] 로드 · 서버 레시피/MCU 적용 응답 아님":error);return ok;
}
void CDataManager::ConnectWorkOrders(const CString& base,std::uint64_t generation){
    const auto revision=work.revision+1;work={};work.baseUrl=base;work.generation=generation;work.revision=revision;
    if(!simulation)job={};Log(L"[서버 작업] 새 연결 세대 · 이전 작업 유효성 해제");
}
void CDataManager::ApplyWorkOrderEvent(const WorkOrderEvent& e,ULONGLONG now){
    if(simulation||e.generation!=work.generation||e.sequence<=work.sequence)return;
    if(e.receivedTick&&(now<e.receivedTick||now-e.receivedTick>=4000)){
        auto expired=e;expired.receivedTick=0;expired.success=false;expired.error=L"작업 수신 이벤트 만료 · 이전 응답을 최신 작업으로 적용하지 않음";
        ApplyWorkOrderEvent(expired,now);return;
    }
    work.sequence=e.sequence;if(e.mutation)work.pending=false;
    const bool material=work.server.id!=(e.found?e.work.id:0)||work.server.status!=e.work.status||work.server.recipeToken!=e.work.recipeToken;
    if(material||(!e.success&&work.fresh))++work.revision;
    work.fresh=e.success;work.receivedTick=e.receivedTick?e.receivedTick:now;work.error=e.error;
    if(e.success)work.server=e.found?e.work:ServerWorkOrder{};
    job={};
    if(e.success&&e.found){
        job.jobId.Format(L"%d",e.work.id);job.startedAt=e.work.startedAt;
        const auto* r=Match(*this,e.work.recipeToken);
        if(r){job.productType=r->productType;job.recipeId=r->id;job.recipeVersion=r->version;}
        job.active=e.work.status==L"RUNNING"&&r;
        if(!r)work.error=L"서버 recipe_version과 로컬 품종·레시피 대응 없음";
    }else if(e.success)work.error=L"실제 활성 작업 없음";
    if(e.mutation||material||!e.success)Log(L"[서버 작업 "+e.operation+L"] "+(e.success?L"응답 확인 · MCU 시작과 별개":work.error));
}
void CDataManager::ExpireWorkOrder(ULONGLONG now){
    if(!simulation&&work.fresh&&now>=work.receivedTick&&now-work.receivedTick>=4000){
        work.fresh=false;job.active=false;++work.revision;work.error=L"작업 상태 4초 만료 · 다시 조회 필요";Log(work.error);
    }
}
CString CDataManager::WorkBlockedReason() const {
    if(simulation)return {};
    const auto now=GetTickCount64();
    if(work.pending)return L"작업 생성/종료 응답 대기 중";
    if(!work.fresh||!work.receivedTick||now<work.receivedTick||now-work.receivedTick>=4000)return L"실제 서버 작업의 최신 상태 확인 필요";
    if(work.server.id<=0)return L"서버가 반환한 활성 작업 ID 없음";
    if(work.server.status!=L"RUNNING"||!work.server.endedAt.IsEmpty())return L"서버 작업 종료/취소 상태";
    const auto* r=Match(*this,work.server.recipeToken);
    if(!r||!job.active||job.productType!=r->productType||job.recipeId!=r->id||job.recipeVersion!=r->version)return L"서버 작업과 로컬 품종·레시피 불일치";
    if(r->modelVersion!=visionModelVersion||r->criteriaVersion!=visionCriteriaVersion)return L"로컬 레시피와 실제 비전 모델·판정 기준 버전 불일치";
    return {};
}
std::vector<OperatorRecipe> CDataManager::AutomaticProductRecipes() const {
    std::vector<OperatorRecipe> result;
    const auto* group=Match(*this,work.server.recipeToken);
    for(const auto* product:{L"CAMERA_MODULE",L"MCP3008"}) {
        const OperatorRecipe* selected=nullptr;
        const CString token=group&&group->productType==L"MIXED"?
            (CString(product)==L"CAMERA_MODULE"?group->cameraRecipeToken:group->mcpRecipeToken):CString();
        if(group&&group->productType==L"MIXED"&&token.IsEmpty())return {};
        for(const auto& recipe:operations.Recipes())if(recipe.productType==product &&
            (token.IsEmpty()||recipe.id+L"@"+recipe.version==token)) {
            if(selected)return {}; // Ambiguous catalog: never pick the first entry.
            selected=&recipe;
        }
        if(!selected||selected->modelVersion!=visionModelVersion||selected->criteriaVersion!=visionCriteriaVersion)return {};
        result.push_back(*selected);
    }
    return result;
}
CString CDataManager::AutomaticRecipesBlockedReason() const {
    return AutomaticProductRecipes().size()==2?CString():CString(L"두 품종의 검사 기준/모델·버전 대응 확인 필요");
}
CString CDataManager::WorkMutationBlockedReason() const {
    if(simulation||!workRequest||work.baseUrl.IsEmpty())return L"실제 작업 API 연결 필요";
    if(work.pending||HasPendingCommand()||storagePending)return L"작업/장비 명령/검사 저장 응답 대기 중";
    if(machine.inspectionBusy||machine.requestContext.valid)return L"검사 진행 중 작업 변경/종료 금지";
    if(machine.connected&&(!machine.fresh||!MegaOutputsOff()||machine.reportedMcuState!=L"IDLE"||machine.stopRequested))return L"작업 변경 전 MCU 최신 IDLE·출력 정지·복구 완료 확인 필요";
    if(currentInspection.hasContext&&!currentInspection.stale&&!machine.connected)return L"미완료 회차/단절 상태 확인 필요";
    return {};
}
InspectionWorkBinding CDataManager::CaptureInspectionWork() const {
    if(!WorkBlockedReason().IsEmpty())return {};
    const auto* r=Match(*this,work.server.recipeToken);if(!r)return {};
    return {work.server.id,r->productType,work.server.recipeToken,r->modelVersion,r->criteriaVersion,work.baseUrl,work.revision};
}

void CDataManager::AddEnvironmentAudit(const CString& category, const CString& message,
    bool hasMeasurement, double temperature, double humidity)
{
    SYSTEMTIME now{}; GetLocalTime(&now);
    EnvironmentAuditEntry entry;
    entry.time.Format(L"%04u-%02u-%02u %02u:%02u:%02u",
        now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond);
    entry.category=category; entry.message=message;
    entry.hasMeasurement=hasMeasurement; entry.temperature=temperature; entry.humidity=humidity;
    environmentAudit.push_front(entry);
    while(environmentAudit.size()>500)environmentAudit.pop_back();
}

bool CDataManager::ApplyEnvironmentLine(const std::string& line,ULONGLONG now){
    if(line=="ENV_READY,DHT11,MEGA_INTEGRATED,115200"){
        environmentProtocol=true;environmentLastReceivedTick=0;environmentHistory.Clear();
        InvalidateEnvironmentThresholds(L"환경 모듈 부팅 · 현재 적용값 미확인 · 자동 재적용 없음");
        return true;
    }
    Environment::Sample sample;
    if(!Environment::TryParseLine(line,sample))return false;
    const auto& prior=environmentHistory.Samples();
    if(!prior.empty()&&sample.deviceMs<prior.back().deviceMs){
        environmentHistory.Clear();
        InvalidateEnvironmentThresholds(L"환경 모듈 경과시간 초기화 · 현재 적용값 미확인");
    }
    if(!prior.empty()&&sample.sequence<=prior.back().sequence)return true;
    const bool changed=prior.empty()||sample.state!=prior.back().state;
    if(changed){CString text;text.Format(L"환경 상태 변경 · 측정 #%lu",sample.sequence);environmentLastEvent=text;
        AddEnvironmentAudit(L"MCU 환경 상태",text,sample.valid,sample.temperature,sample.humidity);
        environmentEvents.push_front(text);if(environmentEvents.size()>40)environmentEvents.pop_back();}
    environmentProtocol=true;environmentHistory.Add(sample);environmentLastReceivedTick=now;return true;
}

CString CDataManager::EnvironmentSettingsBlockedReason() const {
    const auto now=GetTickCount64();const auto& s=machine;
    if(simulation||!s.connected)return L"Mega USB 연결 필요";
    if(!environmentProtocol||!environmentLastReceivedTick||now<environmentLastReceivedTick||now-environmentLastReceivedTick>6500)
        return L"DHT11 ENV 실제 수신 확인 필요 · 미수신/미지원 상태";
    if(environmentApplyUncertain)return L"이전 설정 적용 여부 미확인 · COM 재연결 후 명시적으로 다시 요청";
    return {};
}

void CDataManager::InvalidateEnvironmentThresholds(const CString& reason){
    environmentThresholdsConfirmed=false;environmentConfirmedEpoch=0;environmentConfirmedGeneration=0;
    environmentApplyNotice=reason;
}

CString CDataManager::EnvironmentAppliedThresholdsText() const {
    if(!environmentThresholdsConfirmed||!machine.connected||!environmentProtocol||
        environmentConfirmedEpoch!=m_connectionEpoch||environmentConfirmedGeneration!=machine.serialGeneration)
        return L"현재 MCU 적용값: 미확인 · 저장 응답으로 확인 · 재부팅 시 기본값 복귀";
    CString text;text.Format(L"적용값: 주의 %.1f°C / %.1f%% · 위험 %.1f°C / %.1f%% · 재부팅 시 기본값 복귀",
        environmentConfirmed[0],environmentConfirmed[1],environmentConfirmed[2],environmentConfirmed[3]);
    return text;
}
