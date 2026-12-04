#pragma once
#include "../camera_capture/top_inspection_result.h"
#include <optional>

struct SideResult {
    int role = 0;
    std::string execution = "NotRun";
    std::string judgment = "NOT_EVALUATED";
    std::string reason;
    std::string inspected_at;
    LiveInspection inspection;
};
struct CycleResult {
    int work_order_id = 0; // Snapshot at product start, never replaced on retry.
    std::string passage_id; // Assigned only from confirmed server storage response.
    std::string inspection_id, request_id, event_id, station_id;
    std::string started_at, finished_at;
    std::string execution = "Error", judgment = "NOT_EVALUATED", reason;
    std::string side_policy = "NOT_EVALUATED";
    std::optional<TopInspectionResult> top;
    std::vector<SideResult> sides;
};
std::string inspection_time_iso();
// FileStorage MEMORY 모드만 사용한다. 파일을 생성하지 않는다.
std::string make_payload(const CycleResult& result);
