#pragma once
#include "../camera_capture/top_inspection_result.h"
#include <opencv2/dnn.hpp>

// 동기 호출 전용. capture.image의 메모리 프레임을 직접 ONNX 추론한다.
class YoloTopInspector {
public:
    explicit YoloTopInspector(const std::filesystem::path& config);
    TopInspectionResult inspect(const TopCapture& capture);
    void judge(TopInspectionResult& result) const;
private:
    cv::dnn::Net net_;
    std::vector<std::string> names_;
    std::string model_version_, criteria_version_;
    int size_ = 640;
    float confidence_ = 0.5F, nms_ = 0.45F;
    float judgment_confidence_ = 0.6F;
    bool whole_product_ = false;
    int mcp_ = -1, camera_ = -1, label_ = -1, lens_ = -1;
    int missing_label_ = -1, missing_lens_ = -1;
};
