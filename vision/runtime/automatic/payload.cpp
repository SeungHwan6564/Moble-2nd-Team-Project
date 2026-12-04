#define NOMINMAX
#include <Windows.h>
#include "payload.h"
#include <iomanip>
#include <sstream>
#include <cmath>

std::string inspection_time_iso() {
    SYSTEMTIME t; GetSystemTime(&t);
    std::ostringstream s;
    s << std::setfill('0') << std::setw(4) << t.wYear << '-' << std::setw(2) << t.wMonth
      << '-' << std::setw(2) << t.wDay << 'T' << std::setw(2) << t.wHour << ':'
      << std::setw(2) << t.wMinute << ':' << std::setw(2) << t.wSecond << '.'
      << std::setw(3) << t.wMilliseconds << 'Z';
    return s.str();
}
std::string make_payload(const CycleResult& r) {
    cv::FileStorage j("", cv::FileStorage::WRITE | cv::FileStorage::MEMORY | cv::FileStorage::FORMAT_JSON);
    j << "schema_version" << "inspection-memory-v1" << "inspection_id" << r.inspection_id
      << "work_order_id" << r.work_order_id << "passage_id" << r.passage_id
      << "request_id" << r.request_id << "event_id" << r.event_id << "station_id" << r.station_id
      << "started_at" << r.started_at << "finished_at" << r.finished_at
      << "execution_status" << r.execution << "judgment" << r.judgment << "reason" << r.reason
      << "side_policy" << r.side_policy << "images_included" << false << "top" << "{";
    if (!r.top) j << "execution_status" << "NotRun" << "judgment" << "NOT_EVALUATED";
    else {
        const auto& t = *r.top;
        j << "execution_status" << (t.execution_status == TopExecutionStatus::Completed ? "Completed" : "Error")
          << "product_type" << (t.product_type == TopProductType::MCP3008 ? "MCP3008" : t.product_type == TopProductType::CameraModule ? "CAMERA_MODULE" : "UNKNOWN")
          << "judgment" << (!t.judgment ? "NOT_EVALUATED" : *t.judgment == TopJudgment::Pass ? "PASS" : *t.judgment == TopJudgment::Defect ? "DEFECT" : "HOLD")
          << "model_version" << t.model_version << "criteria_version" << t.criteria_version
          << "inspected_at" << t.inspected_at << "reason" << t.reason << "defect_codes" << "[";
        for (auto d : t.defect_codes) j << (d == TopDefectCode::McpLabelMissing ? "MCP_LABEL_MISSING" : "CAM_LENS_MISSING");
        j << "]" << "detections" << "[";
        for (const auto& d : t.detections)
            j << "{" << "class_id" << d.class_id << "class_name" << d.class_name << "confidence" << d.confidence
              << "box" << "{" << "x" << d.box.x << "y" << d.box.y << "width" << d.box.width << "height" << d.box.height << "}" << "}";
        j << "]";
    }
    j << "}" << "sides" << "[";
    for (const auto& side : r.sides) {
        const auto& s = side.inspection;
        j << "{" << "role" << (side.role == LEFT_CAMERA_ROLE ? "left" : "right")
          << "execution_status" << side.execution << "judgment" << side.judgment << "reason" << side.reason
          << "captured_at" << s.captured_at << "device_index" << s.device_index << "status" << s.status
          << "valid" << s.pins.valid << "numbering_ambiguous" << (s.pins.numbering_ambiguous || s.location.numbering_ambiguous)
          << "candidate_count" << s.pins.candidate_count << "missing_pin_numbers" << "[";
        for (int pin : s.pins.missing_pin_numbers) j << pin;
        j << "]" << "missing_positions" << "[";
        for (int pin : s.pins.missing_positions) j << pin;
        j << "]" << "inspection_version" << INSPECTION_VERSION << "}";
    }
    j << "]";
    return j.releaseAndGetString();
}
