// INT-03: inspect one saved frame with the original TOP implementation.
// This entry point never creates camera, serial, HTTP or storage-service objects.
#define NOMINMAX
#include <Windows.h>
#include "automatic/yolo_top_inspector.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

static double milliseconds(Clock::time_point begin, Clock::time_point end) {
    return std::chrono::duration<double, std::milli>(end - begin).count();
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    try {
        if (argc != 4) throw std::runtime_error(
            "Usage: top_image_check.exe config.yml image.png NEW_output_directory");
        const fs::path config = fs::absolute(fs::path(argv[1]));
        const fs::path input = fs::absolute(fs::path(argv[2]));
        const fs::path output = fs::absolute(fs::path(argv[3]));
        if (fs::exists(output)) throw std::runtime_error("Output already exists; no overwrite");
        TopCapture frame;
        frame.inspection_id = input.parent_path().filename().u8string();
        frame.image = load_image(input);
        if (frame.image.empty()) throw std::runtime_error("Cannot decode input image");

        const auto load_begin = Clock::now();
        YoloTopInspector inspector(config);
        const auto load_end = Clock::now();
        const auto result = inspector.inspect(frame);
        const auto inspect_end = Clock::now();
        const bool completed = result.execution_status == TopExecutionStatus::Completed;
        const char* product = result.product_type == TopProductType::CameraModule ? "CAMERA_MODULE" :
            result.product_type == TopProductType::MCP3008 ? "MCP3008" : "UNKNOWN";
        const char* judgment = !result.judgment ? "NOT_EVALUATED" :
            *result.judgment == TopJudgment::Pass ? "PASS" :
            *result.judgment == TopJudgment::Defect ? "DEFECT" : "HOLD";
        fs::create_directories(output.parent_path());
        if (!fs::create_directory(output)) throw std::runtime_error("Cannot create fresh output directory");
        const bool annotated = !result.annotated_image.empty();
        if (annotated && !save_png(output / "annotated.png", result.annotated_image))
            throw std::runtime_error("Cannot save annotated image");

        cv::FileStorage json("", cv::FileStorage::WRITE | cv::FileStorage::MEMORY | cv::FileStorage::FORMAT_JSON);
        json << "test_kind" << "TOP_FILE_ONLY" << "input_file" << input.u8string()
             << "config_file" << config.u8string() << "inspection_id" << result.inspection_id
             << "width" << frame.image.cols << "height" << frame.image.rows
             << "execution_status" << (completed ? "COMPLETED" : "ERROR")
             << "product_type" << product << "judgment" << judgment << "reason" << result.reason
             << "model_version" << result.model_version << "criteria_version" << result.criteria_version
             << "inspected_at" << result.inspected_at
             << "model_load_ms" << milliseconds(load_begin, load_end)
             << "inspect_call_ms" << milliseconds(load_end, inspect_end)
             << "annotated_image_saved" << annotated << "detections" << "[";
        for (const auto& detection : result.detections) {
            json << "{" << "class_id" << detection.class_id << "class_name" << detection.class_name
                 << "confidence" << detection.confidence << "box" << "{"
                 << "x" << detection.box.x << "y" << detection.box.y
                 << "width" << detection.box.width << "height" << detection.box.height << "}" << "}";
        }
        json << "]" << "defect_codes" << "[";
        for (const auto defect : result.defect_codes)
            json << (defect == TopDefectCode::McpLabelMissing ? "MCP_LABEL_MISSING" : "CAM_LENS_MISSING");
        json << "]";
        const auto text = json.releaseAndGetString();
        std::ofstream file(output / "result.json", std::ios::binary);
        file << text;
        file.close();
        if (!file) throw std::runtime_error("Cannot write result.json");
        std::cout << text << '\n';
        return completed ? 0 : 2; // HOLD/DEFECT are completed inspections, not execution errors.
    } catch (const std::exception& error) {
        std::cerr << "TOP_FILE_CHECK_ERROR: " << error.what() << '\n';
        return 2;
    }
}
