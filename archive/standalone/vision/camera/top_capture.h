#pragma once
#include "../side_opencv/side_inspection/app.h"
#include <functional>

constexpr const char* TOP_CAPTURE_VERSION = "2026-10-19-top-capture-v1";

// 함수에 넘기는 한 장의 사진이다. 최종 검사 결과는 별도로 받도록 연결한다.
struct TopCapture {
    std::string inspection_id;
    std::string captured_at;
    cv::Mat image;
    std::filesystem::path image_path;
    int device_index = -1;
    std::string backend_name;
    bool image_saved = false;
    bool receiver_called = false;
    bool receiver_returned = false;  // 수신 함수의 정상 반환이며 YOLO 정상 판정이라는 뜻이 아니다.
};

using TopImageHandler = std::function<void(const TopCapture&)>;

std::string make_top_inspection_id();

// 현재는 수동 촬영에 사용한다. 자동 촬영은 센서·시간 계산 확정 후 좌우 측면과 함께 연결한다.
bool capture_top_once(cv::VideoCapture& camera, const CameraSettings& settings,
    const std::string& inspection_id, const TopImageHandler& receiver,
    TopCapture& capture, std::string& error,
    const std::filesystem::path& output_root = std::filesystem::u8path(u8"카메라촬영") / "top");

// 이미 읽은 프레임으로 저장·함수 전달을 수행한다. 카메라 없는 연결 시험에도 사용한다.
bool process_top_frame(const cv::Mat& frame, const CameraSettings& settings,
    const std::string& inspection_id, const TopImageHandler& receiver,
    TopCapture& capture, std::string& error,
    const std::filesystem::path& output_root = std::filesystem::u8path(u8"카메라촬영") / "top");

int run_top_camera();
