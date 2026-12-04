#pragma once
#include "payload.h"
#include <functional>
#include <set>

enum class SignalKind { Detected, Stopped, Clear };
struct Signal { SignalKind kind; std::string event_id; };
enum class FlowState { Idle, AwaitStop, Settling, Inspecting, PendingApi, AwaitClear, Fault, ValidatedOnly, NeedsReview };
struct FlowOptions {
    std::string station_id = "station01";
    int work_order_id = 0;
    int settle_ms = 2500, stop_timeout_ms = 10000, retry_ms = 3000;
};
struct SendResult { bool saved = false; std::string reason; bool retryable = true; bool validated = false; std::string passage_id, response_code, response_json; };
using WorkOrderProvider = std::function<int()>;
using FrameSource = std::function<cv::Mat(int)>; // 0=TOP, 1=LEFT, 2=RIGHT
using SideInspector = std::function<LiveInspection(const cv::Mat&, int)>;
using ApiSender = std::function<SendResult(const CycleResult&)>;
using BoardCommand = std::function<void(const std::string&)>;

// 한 번에 한 제품만 보유한다. 재전송할 때 재촬영/재검사를 하지 않는다.
class InspectionController {
public:
    InspectionController(FlowOptions, FrameSource, TopInspector, SideInspector, ApiSender, BoardCommand, WorkOrderProvider = {});
    void onSignal(const Signal&, long long monotonic_ms);
    void tick(long long monotonic_ms);
    FlowState state() const { return state_; }
    const std::string& pendingJson() const { return json_; }
    const CycleResult& result() const { return result_; }
    const std::string& deliveryError() const { return delivery_error_; }
private:
    void inspect();
    void finishError(const std::string&);
    void freezePayload();
    FlowOptions options_;
    FrameSource frame_;
    TopInspector top_;
    SideInspector side_;
    ApiSender send_;
    BoardCommand command_;
    WorkOrderProvider work_order_;
    FlowState state_ = FlowState::Idle;
    long long deadline_ = 0, next_send_ = 0;
    unsigned int retries_ = 0;
    CycleResult result_;
    std::string json_, delivery_error_;
    std::set<std::string> seen_; // 프로세스 실행 중 같은 이벤트를 다시 검사하지 않는다
};
