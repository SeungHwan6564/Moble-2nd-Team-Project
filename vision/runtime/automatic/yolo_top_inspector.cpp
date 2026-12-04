#include "yolo_top_inspector.h"
#include "payload.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>

namespace fs = std::filesystem;
YoloTopInspector::YoloTopInspector(const fs::path& config) {
    std::ifstream in(config, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open YOLO config: " + config.u8string());
    std::string text((std::istreambuf_iterator<char>(in)), {});
    cv::FileStorage cfg(text, cv::FileStorage::READ | cv::FileStorage::MEMORY);
    if (!cfg.isOpened()) throw std::runtime_error("Invalid YOLO config");
    int ready = 0;
    cfg["configured"] >> ready;
    if (ready != 1) throw std::runtime_error("Set model class IDs/criteria in yolo_config.yml, then configured: 1");
    std::string model;
    cfg["model"] >> model;
    cfg["model_version"] >> model_version_;
    cfg["criteria_version"] >> criteria_version_;
    cfg["class_names"] >> names_;
    cfg["input_size"] >> size_;
    cfg["confidence"] >> confidence_;
    cfg["nms"] >> nms_;
    std::string mode;
    cfg["judgment_mode"] >> mode;
    whole_product_ = mode == "whole_product";
    if (!cfg["judgment_confidence"].empty()) cfg["judgment_confidence"] >> judgment_confidence_;
    cfg["mcp_class"] >> mcp_;
    cfg["camera_class"] >> camera_;
    cfg["label_class"] >> label_;
    cfg["lens_class"] >> lens_;
    cfg["missing_label_class"] >> missing_label_;
    cfg["missing_lens_class"] >> missing_lens_;
    if (model.empty() || model_version_.empty() || criteria_version_.empty() || names_.empty()
        || size_ < 32 || size_ > 4096 || size_ % 32 != 0
        || !std::isfinite(confidence_) || confidence_ <= 0 || confidence_ > 1
        || !std::isfinite(nms_) || nms_ <= 0 || nms_ > 1
        || !std::isfinite(judgment_confidence_) || judgment_confidence_ < confidence_ || judgment_confidence_ > 1)
        throw std::runtime_error("Invalid YOLO configuration");
    std::set<int> used;
    for (int id : {mcp_, camera_, label_, lens_, missing_label_, missing_lens_}) {
        if (id < -1 || id >= static_cast<int>(names_.size()) || (id >= 0 && !used.insert(id).second))
            throw std::runtime_error("Invalid or duplicate class mapping");
    }
    if (mcp_ < 0 && camera_ < 0) throw std::runtime_error("At least one product class is required");
    auto path = fs::u8path(model);
    if (path.is_relative()) path = config.parent_path() / path;
    // 한글 경로는 파일 스트림으로 읽어 OpenCV에 버퍼로 전달한다.
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("ONNX model missing: " + path.u8string());
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), {});
    if (file.bad() || bytes.empty()) throw std::runtime_error("Cannot read ONNX model");
    net_ = cv::dnn::readNetFromONNX(bytes);
    net_.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
    net_.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
}

TopInspectionResult YoloTopInspector::inspect(const TopCapture& capture) {
    TopInspectionResult r;
    r.inspection_id = capture.inspection_id;
    r.model_version = model_version_;
    r.criteria_version = criteria_version_;
    try {

        cv::Mat source = capture.image;
        if (source.empty() || source.type() != CV_8UC3) throw std::runtime_error("Invalid in-memory TOP frame");
        const double scale = std::min(double(size_) / source.cols, double(size_) / source.rows);
        const int w = std::max(1, int(std::round(source.cols * scale)));
        const int h = std::max(1, int(std::round(source.rows * scale)));
        const int left = (size_ - w) / 2, top = (size_ - h) / 2;
        cv::Mat resized, input(size_, size_, CV_8UC3, cv::Scalar(114, 114, 114));
        cv::resize(source, resized, cv::Size(w, h));
        resized.copyTo(input(cv::Rect(left, top, w, h)));
        net_.setInput(cv::dnn::blobFromImage(input, 1.0 / 255.0, cv::Size(size_, size_), cv::Scalar(), true, false));
        std::vector<cv::Mat> outputs;
        net_.forward(outputs, net_.getUnconnectedOutLayersNames());
        const int features = 4 + static_cast<int>(names_.size());
        if (outputs.size() != 1 || outputs[0].dims != 3 || outputs[0].size[0] != 1
            || outputs[0].size[1] != features || outputs[0].type() != CV_32F)
            throw std::runtime_error("Expected raw detect output [1,4+classes,N], no embedded NMS");
        cv::Mat rows;
        cv::transpose(cv::Mat(features, outputs[0].size[2], CV_32F, outputs[0].ptr<float>()), rows);
        std::vector<cv::Rect> boxes;
        std::vector<float> scores;
        std::vector<int> ids;
        for (int i = 0; i < rows.rows; ++i) {
            const float* p = rows.ptr<float>(i);
            const int id = int(std::max_element(p + 4, p + features) - (p + 4));
            const float score = p[4 + id];
            if (!std::isfinite(score) || score < confidence_ || score > 1) continue;
            if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])
                || !std::isfinite(p[3]) || p[2] <= 0 || p[3] <= 0) continue;
            const double sx = double(w) / source.cols, sy = double(h) / source.rows;
            const auto clamp = [](double v, int maximum) { return std::clamp(v, 0.0, double(maximum)); };
            int x1 = int(clamp((double(p[0]) - p[2] / 2.0 - left) / sx, source.cols));
            int y1 = int(clamp((double(p[1]) - p[3] / 2.0 - top) / sy, source.rows));
            int x2 = int(clamp((double(p[0]) + p[2] / 2.0 - left) / sx, source.cols));
            int y2 = int(clamp((double(p[1]) + p[3] / 2.0 - top) / sy, source.rows));
            if (x2 <= x1 || y2 <= y1) continue;
            boxes.emplace_back(x1, y1, x2 - x1, y2 - y1);
            scores.push_back(score); ids.push_back(id);
        }
        r.annotated_image = source.clone();
        // 클래스별 NMS: 제품 박스가 내부 라벨/렌즈 박스를 제거하지 않게 한다.
        for (int cls = 0; cls < static_cast<int>(names_.size()); ++cls) {
            std::vector<cv::Rect> b;
            std::vector<float> s;
            for (size_t i = 0; i < ids.size(); ++i) if (ids[i] == cls) { b.push_back(boxes[i]); s.push_back(scores[i]); }
            std::vector<int> keep;
            cv::dnn::NMSBoxes(b, s, confidence_, nms_, keep);
            for (int k : keep) {
                r.detections.push_back({cls, names_[cls], s[k], cv::Rect2f(b[k])});
                cv::rectangle(r.annotated_image, b[k], cv::Scalar(0, 220, 255), 2);
                cv::putText(r.annotated_image, std::to_string(cls) + ":" + cv::format("%.2f", s[k]),
                    b[k].tl(), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 220, 255), 1);
            }
        }
        r.execution_status = TopExecutionStatus::Completed;
        judge(r);
        cv::putText(r.annotated_image, *r.judgment == TopJudgment::Pass ? "PASS" :
                    *r.judgment == TopJudgment::Defect ? "DEFECT" : "HOLD",
                    cv::Point(10, 25), cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0, 0, 255), 2);
    } catch (const std::exception& e) {
        r.execution_status = TopExecutionStatus::Error;
        r.judgment.reset(); r.defect_codes.clear(); r.reason = e.what();
    }
    r.inspected_at = inspection_time_iso();
    return r;
}

void YoloTopInspector::judge(TopInspectionResult& r) const {
        r.reason.clear();
        r.defect_codes.clear();
        r.product_type = TopProductType::Unknown;
        r.product_box.reset();
        r.judgment = TopJudgment::Hold;
        if (whole_product_) {
            // Preserve every raw detection; only qualified candidates determine disposition.
            const TopDetection* selected = nullptr;
            size_t qualified_count = 0;
            for (const auto& detection : r.detections) {
                if (std::isfinite(detection.confidence) && detection.confidence >= judgment_confidence_) {
                    selected = &detection;
                    ++qualified_count;
                }
            }
            if (qualified_count == 0) {
                r.reason = "No detection meets judgment confidence threshold";
                return;
            }
            if (qualified_count != 1) {
                r.reason = "Multiple detections meet judgment confidence threshold";
                return;
            }
            const auto& d = *selected;
            const bool mcp = d.class_id == mcp_ || d.class_id == missing_label_;
            const bool camera = d.class_id == camera_ || d.class_id == missing_lens_;
            if (!mcp && !camera) { r.reason = "Unmapped product class"; return; }
            r.product_type = mcp ? TopProductType::MCP3008 : TopProductType::CameraModule;
            r.product_box=d.box;
            if (d.class_id == missing_label_ || d.class_id == missing_lens_) {
                r.judgment = TopJudgment::Defect;
                r.defect_codes.push_back(mcp ? TopDefectCode::McpLabelMissing : TopDefectCode::CamLensMissing);
            } else r.judgment = TopJudgment::Pass;
            return;
        }
        // 한 제품만 검사하는 기준. 제품 0개/여러 개는 확정 판정하지 않는다.
        std::vector<TopDetection> products;
        for (const auto& d : r.detections)
            if (d.class_id == mcp_ || d.class_id == camera_) products.push_back(d);
        if (products.size() != 1) r.reason = "Expected exactly one product; missing or ambiguous product";
        else {
            const auto& product = products.front();
            const bool mcp = product.class_id == mcp_;
            r.product_type = mcp ? TopProductType::MCP3008 : TopProductType::CameraModule;
            r.product_box=product.box;
            const int required = mcp ? label_ : lens_, missing = mcp ? missing_label_ : missing_lens_;
            auto associated = [&](int cls) {
                return cls >= 0 && std::any_of(r.detections.begin(), r.detections.end(), [&](const TopDetection& d) {
                    return d.class_id == cls && product.box.contains(
                        cv::Point2f(d.box.x + d.box.width / 2, d.box.y + d.box.height / 2));
                });
            };
            const bool present = associated(required), defect = associated(missing);
            if (present && defect) r.reason = "Conflicting present/missing detections";
            else if (defect) {
                r.judgment = TopJudgment::Defect;
                r.defect_codes.push_back(mcp ? TopDefectCode::McpLabelMissing : TopDefectCode::CamLensMissing);
            } else if (present) r.judgment = TopJudgment::Pass;
            else r.reason = "Required feature unconfirmed; absence alone does not prove a defect";
        }
}
