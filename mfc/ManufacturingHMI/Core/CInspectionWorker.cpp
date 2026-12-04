#include "pch.h"
#include "CInspectionWorker.h"
#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

namespace
{
bool SamePassage(const MegaRequestContext& a, const MegaRequestContext& b)
{
    return a.connection == b.connection && a.session == b.session && a.passage == b.passage;
}
bool SameRequest(const MegaRequestContext& a, const MegaRequestContext& b)
{
    return a.valid && b.valid && SamePassage(a, b) && a.request == b.request && a.view == b.view;
}
CString Wide(const std::string& text) { return CString(CStringA(text.c_str())); }
ApiInspectionSnapshot EmptyInspection(const MegaRequestContext& context)
{
    ApiInspectionSnapshot snapshot;
    snapshot.dataSource = L"LOCAL_INSPECTION";
    snapshot.inspectionId.Format(L"local:%llu:%s:%u", context.connection,
        Wide(context.session).GetString(), context.passage);
    snapshot.executionStatus = L"PENDING";
    // passageId is a DB identifier. The MCU passage belongs only in context.
    return snapshot;
}
bool Terminal(const CString& status)
{
    return status == L"PASS" || status == L"DEFECT" || status == L"HOLD";
}
void NotRequired(ApiCameraResult& channel)
{
    channel.status = L"NOT_REQUIRED";
    channel.imageState = L"NOT_REQUIRED";
    channel.imageBytes.reset();
    channel.imageUrl.Empty();
    channel.reason = L"카메라 모듈 · 측면 검사 해당 없음";
    channel.missingPins.clear();
    channel.defectCodes.clear();
}
bool RequiredReady(const ApiInspectionSnapshot& snapshot)
{
    if (snapshot.componentType.IsEmpty()) return false;
    const int required = snapshot.componentType == L"CAMERA_MODULE" ? 1 : 3;
    for (int i = 0; i < required; ++i)
        if (!Terminal(snapshot.cameras[i].status)) return false;
    return true;
}
void Finalize(ApiInspectionSnapshot& snapshot, const CString& explicitFinal = CString())
{
    snapshot.finalJudgment.Empty();
    snapshot.executionStatus = L"PENDING";
    // A completed, uncertain TOP inspection has no invented product/side recipe.
    if(snapshot.componentType == L"UNKNOWN" && snapshot.cameras[0].status == L"HOLD"
        && explicitFinal == L"HOLD") {
        snapshot.executionStatus = L"COMPLETED";
        snapshot.finalJudgment = L"HOLD";
        return;
    }
    const int required = snapshot.componentType == L"CAMERA_MODULE" ? 1 : 3;
    bool error = false;
    for (int i = 0; i < required; ++i)
    {
        const CString& status = snapshot.cameras[i].status;
        error = error || status == L"ERROR";
    }
    if (error) snapshot.executionStatus = L"FAULT";
    else if (RequiredReady(snapshot) && !explicitFinal.IsEmpty())
    {
        snapshot.executionStatus = L"COMPLETED";
        // Only the provider decides final quality policy. MFC never invents
        // priorities between HOLD/DEFECT or a disposition from partial views.
        snapshot.finalJudgment = explicitFinal;
    }
}
}

bool InspectionCancellation::IsCancelled() const
{
    return !m_cancelled || m_cancelled->load() || (m_deadline && GetTickCount64() >= m_deadline);
}

struct CInspectionWorker::Shared
{
    struct Task
    {
        std::uint64_t sequence = 0;
        MegaRequestContext context;
        InspectionCancellation token;
        Handler handler;
    };
    struct Result
    {
        std::uint64_t sequence = 0;
        MegaRequestContext context;
        ApiInspectionSnapshot inspection;
        CString error;
    };
    std::mutex mutex;
    std::condition_variable wake;
    bool stopping = false;
    std::optional<Task> pending; // At most one latest request, no backlog.
    std::optional<Result> result;
};

CInspectionWorker::CInspectionWorker() : m_shared(std::make_shared<Shared>())
{
    // The thread captures only shared state, never this/CWnd/CDataManager.
    // Detach makes shutdown bounded even if a future provider violates its
    // cooperative cancellation contract. There is still only one worker.
    const auto state = m_shared;
    std::thread([state] {
        for (;;)
        {
            Shared::Task task;
            {
                std::unique_lock<std::mutex> lock(state->mutex);
                state->wake.wait(lock, [&] { return state->stopping || state->pending.has_value(); });
                if (state->stopping) return;
                task = std::move(*state->pending);
                state->pending.reset();
            }
            Shared::Result result;
            result.sequence = task.sequence;
            result.context = task.context;
            try
            {
                if (!task.token.IsCancelled()) result.inspection = task.handler(task.context, task.token);
            }
            catch (...)
            {
                result.error = L"검사 함수 예외 · 검사 오류";
            }
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                if (state->stopping) return;
                if (!task.token.IsCancelled()) state->result = std::move(result);
            }
        }
    }).detach();
}
CInspectionWorker::~CInspectionWorker()
{
    CancelActive();
    {
        std::lock_guard<std::mutex> lock(m_shared->mutex);
        m_shared->stopping = true;
        m_shared->pending.reset();
        m_shared->result.reset();
    }
    m_shared->wake.notify_one();
}
void CInspectionWorker::CancelActive()
{
    if (m_token.m_cancelled) m_token.m_cancelled->store(true);
    m_active = false;
    ++m_sequence;
    std::lock_guard<std::mutex> lock(m_shared->mutex);
    m_shared->pending.reset();
    m_shared->result.reset();
}
void CInspectionWorker::Cancel(const CString& reason)
{
    CancelActive();
    m_view.phase = L"CANCELLED";
    m_view.stateText = reason;
    m_view.stale = true;
    m_view.hasContext = false;
    // Cancelled/inaccessible passage images must not look current.
    m_view.inspection.reset();
}
void CInspectionWorker::SetHandler(Handler handler, ULONGLONG timeoutMs)
{
    CancelActive();
    m_handler = std::move(handler);
    m_timeoutMs = (std::max)(10ULL, (std::min)(timeoutMs, 60000ULL));
    // Registering the actual function may start the still-current request.
    m_seen = {};
}

void CInspectionWorker::Begin(const MegaRequestContext& context)
{
    CancelActive();
    const bool samePassage = m_view.hasContext && SamePassage(m_view.context, context);
    auto snapshot = samePassage && m_view.inspection
        ? *m_view.inspection : EmptyInspection(context);
    // A new TOP attempt invalidates earlier side data even within a passage.
    if (context.view == "TOP") snapshot = EmptyInspection(context);
    else
    {
        snapshot.cameras[1] = ApiCameraResult(); snapshot.cameras[1].role = L"LEFT";
        snapshot.cameras[2] = ApiCameraResult(); snapshot.cameras[2].role = L"RIGHT";
        if (snapshot.componentType == L"CAMERA_MODULE")
        { NotRequired(snapshot.cameras[1]); NotRequired(snapshot.cameras[2]); }
    }
    const CString preservedFinal = context.view == "SIDE_LEFT_RIGHT" &&
        snapshot.componentType == L"CAMERA_MODULE" ? snapshot.finalJudgment : CString();
    Finalize(snapshot, preservedFinal);
    m_view.hasContext = true; m_view.stale = false; m_view.context = context;
    m_view.inspection = std::make_shared<const ApiInspectionSnapshot>(snapshot);
    m_seen = context;
    if (context.view == "SIDE_LEFT_RIGHT" && snapshot.componentType == L"CAMERA_MODULE")
    {
        m_view.phase = L"NOT_REQUIRED";
        m_view.stateText = L"카메라 모듈 · 측면 검사 해당 없음 · MCU 회신 미연결";
        return;
    }
    if (!m_handler)
    {
        m_view.phase = L"WAITING_PROVIDER";
        m_view.stateText = L"검사 함수 미연결 · 요청 문맥만 보존";
        return;
    }
    m_token.m_cancelled = std::make_shared<std::atomic_bool>(false);
    m_token.m_deadline = GetTickCount64() + m_timeoutMs;
    m_active = true;
    m_view.phase = L"RUNNING";
    m_view.stateText = L"현재 회차 검사 처리 중 · MCU 회신 미연결";
    {
        std::lock_guard<std::mutex> lock(m_shared->mutex);
        m_shared->pending = Shared::Task{ m_sequence, context, m_token, m_handler };
    }
    m_shared->wake.notify_one();
}

void CInspectionWorker::Pump(const MachineStatus& machine)
{
    if (!machine.connected || !machine.fresh || machine.stopRequested ||
        machine.state == L"FAULT" || machine.faultCode != 0 || machine.mcuSession.IsEmpty() || machine.mcuPassage == 0)
    {
        const CString reason = machine.stopRequested ? L"정지 요청 · 검사 취소" :
            !machine.connected ? L"MCU 미연결 · 현재 검사 확인 불가" :
            !machine.fresh ? L"MCU 상태 만료 · 검사 취소" :
            machine.state == L"FAULT" || machine.faultCode != 0 ? L"설비 FAULT · 검사 취소" : L"유효한 검사 회차 대기";
        if (m_active || m_view.hasContext || m_view.phase != L"WAITING_REQUEST") Cancel(reason);
        m_view.phase = L"WAITING_REQUEST";
        m_view.stateText = reason;
        return;
    }
    const auto& context = machine.requestContext;
    MegaRequestContext passage{ machine.serialGeneration, std::string(CStringA(machine.mcuSession)),
        "", machine.mcuPassage, 0, true };
    if (m_view.hasContext && !SamePassage(m_view.context, passage))
    {
        Cancel(L"새 회차 · 이전 결과 초기화");
        m_seen = {};
    }
    const bool valid = context.valid && context.connection == machine.serialGeneration &&
        context.session == passage.session && context.passage == machine.mcuPassage &&
        context.request != 0 && context.request == machine.mcuRequest && machine.inspectionBusy &&
        ((context.view == "TOP" && machine.reportedMcuState == L"WAIT_TOP_RESULT") ||
         (context.view == "SIDE_LEFT_RIGHT" && machine.reportedMcuState == L"WAIT_SIDE_RESULT"));
    if (!valid)
    {
        if (m_active) { CancelActive(); m_view.phase = L"WAITING_REQUEST"; }
        if (m_view.hasContext) m_view.stateText = L"현재 회차 · 다음 유효 검사 요청 대기";
        else { m_view.phase = L"WAITING_REQUEST"; m_view.stateText = L"유효한 검사 요청 대기"; }
        return;
    }
    if (!SameRequest(m_seen, context))
    {
        // Never run an earlier request again after STOP/cancellation/supersede.
        if (m_seen.valid && SamePassage(m_seen, context) && context.request <= m_seen.request) return;
        Begin(context);
    }
    if (!m_active) return;
    std::optional<Shared::Result> result;
    {
        std::lock_guard<std::mutex> lock(m_shared->mutex);
        if (m_shared->result) { result = std::move(m_shared->result); m_shared->result.reset(); }
    }
    // A callback completed inside its deadline remains valid even if the next
    // UI timer runs after the deadline. Completed results are consumed first.
    if (result && result->sequence == m_sequence && SameRequest(result->context, context))
    {
        m_active = false;
        ApplyResult(result->inspection, result->error);
    }
    else if (m_token.IsCancelled())
    {
        CancelActive();
        ApplyResult(ApiInspectionSnapshot(), L"검사 응답 제한 시간 초과 · 검사 오류");
    }
}

void CInspectionWorker::ApplyResult(const ApiInspectionSnapshot& result, const CString& error)
{
    auto snapshot = m_view.inspection ? *m_view.inspection : EmptyInspection(m_view.context);
    CString failure = error;
    if (failure.IsEmpty() && !result.dataSource.IsEmpty() && result.dataSource != L"LOCAL_INSPECTION")
        failure = L"외부 기록을 현재 회차 검사 결과로 사용할 수 없음";
    if (failure.IsEmpty() && result.executionStatus == L"FAULT")
        failure = L"검사 함수 실행 오류";
    if (failure.IsEmpty() && !result.executionStatus.IsEmpty() && result.executionStatus != L"COMPLETED")
        failure = L"검사 함수의 요청 완료 결과 미수신";
    const bool unknownTopHold = m_view.context.view == "TOP" && result.componentType == L"UNKNOWN"
        && result.finalJudgment == L"HOLD";
    if (failure.IsEmpty() && result.componentType != L"MCP3008" && result.componentType != L"CAMERA_MODULE"
        && !unknownTopHold)
        failure = L"검사 함수 제품 종류 미확인 · 검사 오류";
    if (failure.IsEmpty() && !snapshot.componentType.IsEmpty() && snapshot.componentType != result.componentType)
        failure = L"동일 회차 제품 종류 불일치 · 검사 오류";
    const int first = m_view.context.view == "TOP" ? 0 : 1;
    const int last = first == 0 ? 0 : 2;
    std::array<const ApiCameraResult*, 3> channels{};
    const bool sideNotRequired = first == 1 && result.componentType == L"CAMERA_MODULE";
    if (failure.IsEmpty() && !sideNotRequired)
    {
        for (const auto& camera : result.cameras)
        {
            const int index = camera.role == L"TOP" ? 0 : camera.role == L"LEFT" ? 1 : camera.role == L"RIGHT" ? 2 : -1;
            if (index < 0 || channels[index]) { failure = L"검사 채널 누락/중복 · 검사 오류"; break; }
            channels[index] = &camera;
        }
    }
    if (failure.IsEmpty())
    {
        for (int i = first; i <= last && !sideNotRequired; ++i)
        {
            const auto* camera = channels[i];
            if (!camera || (!Terminal(camera->status) && camera->status != L"ERROR"))
            { failure = L"요청한 채널의 완료 결과 없음 · 검사 오류"; break; }
            if (camera->imageBytes && camera->imageBytes->size() > 12 * 1024 * 1024)
            { failure = L"검사 이미지 크기 초과 · 검사 오류"; break; }
            for (const int pin : camera->missingPins)
                if (i == 0 || pin < (i == 1 ? 1 : 9) || pin > (i == 1 ? 8 : 16))
                { failure = L"검사 누락 핀 범위 오류"; break; }
            if (!failure.IsEmpty()) break;
        }
        if(unknownTopHold && (!channels[0] || channels[0]->status != L"HOLD"))
            failure = L"품종 미확정 결과는 TOP HOLD만 허용 · 검사 오류";
    }
    if (failure.IsEmpty())
    {
        snapshot.componentType = result.componentType;
        for (int i = first; i <= last && !sideNotRequired; ++i)
        {
            snapshot.cameras[i] = *channels[i];
            snapshot.cameras[i].imageUrl.Empty(); // Local bytes only, never fetch an arbitrary URL.
            snapshot.cameras[i].imageState = snapshot.cameras[i].imageBytes ? L"READY" : L"NONE";
        }
        if (snapshot.componentType == L"CAMERA_MODULE")
        { NotRequired(snapshot.cameras[1]); NotRequired(snapshot.cameras[2]); }
        CString final = result.finalJudgment;
        if (!final.IsEmpty() && final != L"PASS" && final != L"DEFECT" && final != L"HOLD")
            failure = L"알 수 없는 최종 품질 판정 · 검사 오류";
        if (RequiredReady(snapshot) && !final.IsEmpty())
        {
            bool anyDefect = false;
            const int required = snapshot.componentType == L"CAMERA_MODULE" ? 1 : 3;
            for (int i = 0; i < required; ++i)
            {
                anyDefect = anyDefect || snapshot.cameras[i].status == L"DEFECT";
                if (final == L"PASS" && snapshot.cameras[i].status != L"PASS")
                    failure = L"채널 결과와 최종 정상 판정 불일치 · 검사 오류";
            }
            if (final == L"DEFECT" && !anyDefect)
                failure = L"불량 채널 없는 최종 불량 판정 · 검사 오류";
        }
        Finalize(snapshot, failure.IsEmpty() ? final : CString());
        m_view.phase = snapshot.executionStatus == L"FAULT" ? L"ERROR" : L"COMPLETED";
        m_view.stateText = snapshot.executionStatus == L"FAULT" ? L"검사 실행 오류 · MCU 회신 미연결" :
            snapshot.executionStatus == L"PENDING" ? RequiredReady(snapshot) ?
            L"필수 채널 수신 완료 · 최종 판정 미수신 · MCU 회신 미연결" :
            L"요청 검사 완료 · 나머지 채널 대기 · MCU 회신 미연결" :
            L"현재 회차 검사 결과 수신 · MCU 회신/DB 저장 미연결";
    }
    if (!failure.IsEmpty())
    {
        for (int i = first; i <= last; ++i)
        {
            snapshot.cameras[i] = ApiCameraResult();
            snapshot.cameras[i].role = i == 0 ? L"TOP" : i == 1 ? L"LEFT" : L"RIGHT";
            snapshot.cameras[i].status = L"ERROR";
            snapshot.cameras[i].imageState = L"ERROR";
            snapshot.cameras[i].reason = failure;
        }
        snapshot.executionStatus = L"FAULT"; snapshot.finalJudgment.Empty();
        m_view.phase = L"ERROR"; m_view.stateText = failure;
    }
    m_view.inspection = std::make_shared<const ApiInspectionSnapshot>(std::move(snapshot));
}
