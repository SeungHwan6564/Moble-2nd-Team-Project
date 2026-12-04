// 합성 사진과 이미지 순서 입력으로 함수 전달을 확인한다. 실제 USB 카메라 시험은 아니다.
// 보존한 독립 촬영 모듈의 계약 시험이며 현재 vision/runtime 카메라 회귀가 아니다.
#include "../../archive/standalone/vision/camera/top_capture.h"
#include <opencv2/core/utils/logger.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace std;
using namespace cv;
namespace fs = filesystem;
int checks = 0, errors = 0;
void check(bool ok, const string& label) {
    ++checks;
    if (!ok) { ++errors; cout << "실패: " << label << '\n'; }
}
void write_config(const string& text) { ofstream file("camera_config.ini", ios::binary); file << text; }

int main() {
    utils::logging::setLogLevel(utils::logging::LOG_LEVEL_ERROR);
    fs::path folder = fs::current_path() / make_top_inspection_id();
    fs::create_directories(folder);
    fs::current_path(folder);
    write_config("left_device=1\nright_device=0\nbackend=dshow\n");
    auto settings = load_camera_settings();
    check(settings.left_device == 1 && settings.right_device == 0 && settings.top_device == 2,
        "기존 좌우 설정 파일의 호환성");
    write_config("\xEF\xBB\xBF" "left_device=4\nright_device=3\ntop_device=0\ntop_width=1280\ntop_height=720\nbackend=msmf\n");
    settings = load_camera_settings();
    check(settings.top_device == 0 && settings.top_width == 1280 && settings.top_height == 720
        && settings.left_device == 4 && settings.right_device == 3, "상단 장치0·해상도·기존 좌우 값 읽기");
    write_config("top_width=0\n");
    bool rejected = false;
    try { load_camera_settings(); } catch (const runtime_error&) { rejected = true; }
    check(rejected, "잘못된 상단 해상도 거부");

    Mat original(120, 160, CV_8UC3, Scalar(15, 80, 200));
    TopCapture result;
    string error;
    int received = 0;
    fs::path output = fs::u8path(u8"한글 촬영 경로");
    TopImageHandler receiver = [&](const TopCapture& capture) {
        ++received;
        check(capture.inspection_id == "PRODUCT_001", "호출자가 준 검사 ID 유지");
        check(capture.image.size() == original.size() && capture.image.type() == CV_8UC3,
            "리사이즈 없는 원본 형식 전달");
        check(norm(capture.image, original, NORM_INF) == 0 && capture.image.data != original.data,
            "원본 픽셀 일치·별도 소유");
        check(capture.image_saved && fs::exists(capture.image_path), "원본 저장 완료 후 함수 호출");
    };
    check(process_top_frame(original, settings, "PRODUCT_001", receiver, result, error, output), "촬영 처리·직접 함수 전달 성공");
    check(result.receiver_called && result.receiver_returned && received == 1, "수신 함수 한 번 호출");
    Mat saved = load_image(result.image_path);
    check(!saved.empty() && norm(saved, original, NORM_INF) == 0, "한글 경로 원본 저장 픽셀 일치");
    auto saved_path = result.image_path;
    check(fs::exists(saved_path.parent_path() / fs::u8path(u8"촬영정보.txt")), "촬영정보 기록");
    check(!process_top_frame(original, settings, "PRODUCT_001", receiver, result, error, output)
        && received == 1, "중복 ID의 덮어쓰기·수신 함수 재호출 방지");
    check(norm(load_image(saved_path), original, NORM_INF) == 0, "중복 요청 후 기존 이미지 보존");
    check(!process_top_frame(original, settings, "../escape", receiver, result, error, output), "경로 탈출 검사 ID 거부");
    check(!process_top_frame(original, settings, string(65, 'A'), receiver, result, error, output), "너무 긴 검사 ID 거부");
    check(!process_top_frame(Mat(), settings, "EMPTY", receiver, result, error, output)
        && !result.image_saved && !result.receiver_called, "빈 입력에서 이전 촬영 결과 제거");
    check(!process_top_frame(Mat(10, 10, CV_8UC1), settings, "GRAY", receiver, result, error, output), "컬러가 아닌 입력 거부");
    check(!process_top_frame(original, settings, "NO_RECEIVER", TopImageHandler(), result, error, output)
        && !fs::exists(output / "capture_NO_RECEIVER"), "수신 함수 미연결 시 가짜 성공 방지");
    ofstream blocked("blocked"); blocked << 'x'; blocked.close();
    check(!process_top_frame(original, settings, "DISK_FAIL", receiver, result, error, "blocked")
        && !result.receiver_called, "저장 실패 시 수신 함수 호출 방지");
    TopImageHandler broken = [](const TopCapture&) { throw runtime_error("연결 시험 오류"); };
    check(!process_top_frame(original, settings, "RECEIVER_FAIL", broken, result, error, output)
        && result.image_saved && result.receiver_called && !result.receiver_returned, "수신 함수 오류·저장 완료를 구분");
    check(fs::exists(result.image_path), "수신 실패 시 원본 보존");

    fs::create_directory("frames");
    Mat first(120, 160, CV_8UC3, Scalar(200, 10, 20));
    Mat second(120, 160, CV_8UC3, Scalar(20, 200, 10));
    save_png("frames/00.png", first); save_png("frames/01.png", second);
    VideoCapture camera("frames/%02d.png", CAP_IMAGES);
    Mat preview;
    check(camera.isOpened() && camera.read(preview) && norm(preview, first, NORM_INF) == 0,
        "이미지 순서 입력의 미리보기 준비");
    int new_received = 0;
    auto new_receiver = [&](const TopCapture& capture) {
        ++new_received;
        check(capture.inspection_id == "PRODUCT_002" && norm(capture.image, second, NORM_INF) == 0,
            "검사 ID와 미리보기 다음 프레임 전달");
    };
    settings.backend_name = "이미지 순서 시험";
    check(capture_top_once(camera, settings, "PRODUCT_002", new_receiver, result, error, output)
        && new_received == 1, "수동 촬영의 공개 함수 호출");
    camera.release();
    check(!capture_top_once(camera, settings, "CLOSED", new_receiver, result, error, output)
        && result.image.empty() && !result.receiver_called && new_received == 1,
        "연결 끊김 시 이전 사진을 전달하지 않음");
    cout << "checks=" << checks << " errors=" << errors << '\n';
    return errors ? 1 : 0;
}
