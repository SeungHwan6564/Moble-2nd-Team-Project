#pragma once
#include "top_capture.h"
#include <optional>
#include <vector>

// TOP 검사 모듈의 공통 반환 계약. API JSON DTO와는 별도다.
inline constexpr const char* TOP_RESULT_SCHEMA_VERSION = "top-result-v1";
enum class TopExecutionStatus { Completed, Error };
enum class TopProductType { Unknown, MCP3008, CameraModule };
enum class TopJudgment { Pass, Defect, Hold };
enum class TopDefectCode { McpLabelMissing, CamLensMissing };

struct TopDetection {
    int class_id = -1;                  // 모델 클래스 번호
    std::string class_name;             // 모델 클래스 이름
    float confidence = 0.0F;            // 0~1
    cv::Rect2f box;                     // 원본 이미지 좌표의 x,y,width,height
};

struct TopInspectionResult {
    std::string schema_version = TOP_RESULT_SCHEMA_VERSION;
    std::string inspection_id;          // 입력 TopCapture.inspection_id를 그대로 반환
    TopExecutionStatus execution_status = TopExecutionStatus::Error;
    TopProductType product_type = TopProductType::Unknown;
    std::optional<TopJudgment> judgment; // 실행 오류면 nullopt, 성공이면 반드시 설정
    std::vector<TopDefectCode> defect_codes;
    std::vector<TopDetection> detections;
    cv::Mat annotated_image;            // 원본과 같은 크기의 BGR CV_8UC3, 결과가 소유
    // 통합 경로: 검출은640x480, 촬영 원본과 확대 전송 이미지는 별도 보관한다.
    cv::Mat capture_original, transfer_image;
    std::optional<cv::Rect2f> product_box; // 확정된 제품의 검출 좌표. 표시용이며 재판정하지 않음.
    std::string model_version;
    std::string criteria_version;
    std::string inspected_at;           // ISO 8601, 시간대 포함
    std::string reason;                 // HOLD 또는 오류 시 필수
};

// YOLO 담당자가 구현할 함수의 공통 형태. 실제 구현·연결은 아직 없다.
using TopInspector = std::function<TopInspectionResult(const TopCapture&)>;
