#pragma once
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <filesystem>
#include <string>
#include <vector>

// 검사·카메라·저장이 함께 사용하는 설정과 결과 자료다.
// 1과 2는 좌우 역할 번호다. 실제 장치 번호는 camera_config.ini에서 읽는다.
constexpr int LEFT_CAMERA_ROLE = 1;
constexpr int RIGHT_CAMERA_ROLE = 2;

// MCP3008은 프로젝트의 대상 이름이다. 실제 칩 모델이나 전기적 핀 번호를 뜻하지 않는다.
constexpr const char* CHIP_NAME = "MCP3008";
constexpr int PINS_PER_SIDE = 8;
constexpr int PIN_PITCH = 12;
constexpr int FIRST_PIN_CENTER = 10;
constexpr int PIN_IMAGE_WIDTH = 6 + PIN_PITCH * PINS_PER_SIDE;
// 최대 두 자리 누락까지 비교한다. 그보다 증거가 적으면 검사 불가로 남긴다.
constexpr int MIN_CONFIRMED_PINS = PINS_PER_SIDE - 2;
constexpr int DEFAULT_CONTRAST = 3;
constexpr const char* INSPECTION_VERSION = "2026-10-19-end-anchor-v3";

struct SearchRange {
    int top = 85;
    int bottom = 230;
    int max_scale = 150;
};

SearchRange default_search_range(bool right_side);

struct CameraSettings {
    int left_device = 1;
    int right_device = 0;
    int top_device = 2;   // 임시 기본값이며 실제 상단 화면을 확인한다.
    // 아래 크기는 독립 도구 설정이다. 통합은 TOP/RIGHT1600x1200, LEFT1280x960을 사용한다.
    int top_width = 640;
    int top_height = 480;
    int backend = cv::CAP_DSHOW;
    std::string backend_name = "dshow";
    SearchRange right_search = default_search_range(true);
};

struct PinInspection {
    cv::Mat binary_mask;
    cv::Mat marked_image;
    std::vector<int> missing_positions;     // 화면 왼쪽부터1~8인 내부 검사 자리다.
    std::vector<int> missing_pin_numbers;   // 좌측1~8·우측9~16인 표시 번호다.
    std::vector<double> root_strengths;
    std::vector<double> stem_strengths;
    std::vector<double> root_peaks;
    std::vector<double> root_heights;
    double root_brightness = 0;
    double minimum_root_height = 0;
    double peak_reference = 0;
    double contrast_reference = 0;
    int candidate_count = 0;
    bool valid = false;
    bool numbering_ambiguous = false;
    std::string message;
};

struct ChipLocation {
    bool found = false;
    bool end_alignment_confirmed = false;
    bool numbering_ambiguous = false;  // 몸통 경계가 불명확하면 끝 핀 번호를 확정하지 않는다.
    double score = -1;
    double raw_score = -1;
    int maximum_roots = 0;
    double angle = 0;
    double scale = 1;
    double vertical_scale = 1;
    cv::Rect pin_roi;                 // 기울기를 맞춘 영상에서 자르는 좌표다.
    cv::Rect source_bounds;           // 원본 영상에 표시하는 사각형의 바깥 범위다.
    cv::Mat rotation;
    cv::Mat pin_image;                // 핀 시작점 위치가 맞춰진 102×47 영상이다.
    std::vector<cv::Point> outline;       // 원본에서 검사 영역을 나타내는 네 꼭짓점이다.
};

struct LiveInspection {
    cv::Mat original;
    cv::Mat marked_image;
    cv::Mat capture_original, transfer_image; // 고해상도 원본·표시용4:3. original은 기존 검출 좌표계.
    ChipLocation location;
    PinInspection pins;
    std::string status;
    std::string expected;
    std::string captured_at;
    int camera_index = LEFT_CAMERA_ROLE;
    int device_index = -1;
    std::string backend_name;
    int contrast_value = DEFAULT_CONTRAST;
    SearchRange search_range;
};

// 검출은 내부 자리1~8로 계산하고 표시할 때만 핀 번호를 바꾼다.
int pin_number(int local_position, bool right_side);
cv::Mat make_pin_row_template();
PinInspection inspect_pin_roi(const cv::Mat& image, int contrast = DEFAULT_CONTRAST, bool right_side = false);
PinInspection inspect_located_pins(const ChipLocation& location, int contrast, bool right_side);
ChipLocation find_chip_location(const cv::Mat& image, bool right_side = false, const SearchRange* range = nullptr);
LiveInspection inspect_live_frame(const cv::Mat& frame, int role, const std::string& expected, int contrast,
    const SearchRange* range = nullptr);

// 카메라 설정과 실제 화면을 다룬다.
CameraSettings load_camera_settings();
int device_for_role(const CameraSettings& settings, int role);
int run_camera_inspection(int role);

// 파일 읽기·검사 기록·사진 보관을 담당한다.
cv::Mat load_image(const std::filesystem::path& path);
bool save_png(const std::filesystem::path& path, const cv::Mat& image);
std::string capture_time();
std::string compare_live_result(const LiveInspection& result);
bool append_live_record(const LiveInspection& result);
bool save_live_images(const LiveInspection& result, std::filesystem::path* saved_folder = nullptr);

// 저장된 사진을 넘겨 보거나 일괄 검사하는 개발 도구다.
std::vector<std::filesystem::path> read_image_paths(const std::filesystem::path& folder);
int check_side_images(bool right_side = false);
int run_image_inspection(bool right_side = false);
