// 한글 경로 읽기와 촬영별 원본·결과·CSV 보관을 담당한다.
#define NOMINMAX
#include <Windows.h>
#include "app.h"
#include <opencv2/imgcodecs.hpp>
#include <fstream>
#include <iostream>
#include <iterator>
#include <iomanip>
#include <sstream>

using namespace cv;
using namespace std;
namespace fs = filesystem;

Mat load_image(const fs::path& path) {
    ifstream file(path, ios::binary);
    if (!file) { cerr << "사진 파일을 열 수 없습니다. 경로를 확인해 주세요.\n"; return Mat(); }
    vector<unsigned char> data((istreambuf_iterator<char>(file)), istreambuf_iterator<char>{});
    if (file.bad() || data.empty()) { cerr << "사진 파일이 비어 있거나 읽기에 실패했습니다.\n"; return Mat(); }
    Mat image = imdecode(data, IMREAD_COLOR);
    if (image.empty()) cerr << "사진을 이미지로 해석하지 못했습니다.\n";
    return image;
}

string capture_time() {
    SYSTEMTIME time;
    GetLocalTime(&time);
    ostringstream text;
    text << setfill('0') << setw(4) << time.wYear << '-' << setw(2) << time.wMonth << '-'
        << setw(2) << time.wDay << ' ' << setw(2) << time.wHour << ':' << setw(2) << time.wMinute
        << ':' << setw(2) << time.wSecond << '.' << setw(3) << time.wMilliseconds;
    return text.str();
}

string compare_live_result(const LiveInspection& result) {
    if (result.expected == "미지정") return "미평가";
    if (!result.pins.valid) return "검사 불가";
    bool missing = !result.pins.missing_positions.empty();
    if (result.expected == "정상") return missing ? "정상 오검출" : "일치";
    return missing ? "일치" : "누락 놓침";
}

bool append_live_record(const LiveInspection& result) {
    fs::path path = fs::u8path(u8"MCP3008_현장검사_기록_v3.csv");
    bool new_file = !fs::exists(path) || fs::file_size(path) == 0;
    ofstream file(path, ios::binary | ios::app);
    if (!file) return false;
    if (new_file) file << "\xEF\xBB\xBF" "촬영시각,좌우역할번호,실물구분,처리결과,비교결과,핀후보수,누락의심자리_화면왼쪽1기준,누락의심핀번호,가로,세로,대비기준,핀줄점수,보정각,실제장치번호,백엔드,검사버전\n";
    file << result.captured_at << ',' << result.camera_index << ',' << result.expected << ',' << result.status
        << ',' << compare_live_result(result) << ',' << result.pins.candidate_count << ',';
    for (int position : result.pins.missing_positions) file << position << ' ';
    file << ',';
    for (int number : result.pins.missing_pin_numbers) file << number << ' ';
    file << ',' << result.original.cols << ',' << result.original.rows << ',' << result.contrast_value
        << ',' << result.location.score << ',' << result.location.angle << ',' << result.device_index << ',' << result.backend_name << ',' << INSPECTION_VERSION << '\n';
    file.close();
    return static_cast<bool>(file);
}

bool save_png(const fs::path& path, const Mat& image) {
    if (image.empty()) return false;
    vector<unsigned char> bytes;
    if (!imencode(".png", image, bytes)) return false;
    ofstream file(path, ios::binary);
    if (!file) return false;
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<streamsize>(bytes.size()));
    file.close();
    return static_cast<bool>(file);
}

bool save_live_images(const LiveInspection& result, fs::path* saved_folder) {
    if (saved_folder) saved_folder->clear();
    if (result.original.empty()) return false;
    string stamp = result.captured_at;
    for (char& ch : stamp) if (ch == ':' || ch == ' ' || ch == '.') ch = '_';
    string side = result.camera_index == LEFT_CAMERA_ROLE ? "left" : "right";
    fs::path parent = fs::u8path(u8"MCP3008_현장검사") / side / fs::u8path(result.captured_at.substr(0, 10));
    error_code error;
    fs::create_directories(parent, error);
    if (error) return false;
    string name = stamp + "_" + result.expected + "_" + result.status;
    fs::path folder;
    // 같은 촬영 시각으로 재시도하거나 프로그램을 다시 실행해도 기존 폴더를 덮어쓰지 않는다.
    for (int suffix = 0; ; ++suffix) {
        folder = parent / fs::u8path(name + (suffix == 0 ? "" : "_" + to_string(suffix)));
        if (fs::create_directory(folder, error)) break;
        if (error) return false;
    }
    if (!save_png(folder / fs::u8path(u8"원본.png"), result.original)
        || !save_png(folder / fs::u8path(u8"검사표시.png"), result.marked_image)) return false;
    if (!result.location.pin_image.empty()
        && !save_png(folder / fs::u8path(u8"핀영역.png"), result.location.pin_image)) return false;
    if (!result.pins.marked_image.empty()
        && !save_png(folder / fs::u8path(u8"핀검사표시.png"), result.pins.marked_image)) return false;
    if (!result.pins.binary_mask.empty()
        && !save_png(folder / fs::u8path(u8"이진화.png"), result.pins.binary_mask)) return false;
    ofstream info(folder / fs::u8path(u8"사진정보.txt"), ios::binary);
    if (!info) return false;
    info << "\xEF\xBB\xBF" "검사 대상: " << CHIP_NAME << " / 한쪽 기준 " << PINS_PER_SIDE << "핀\n촬영시각: " << result.captured_at << "\n좌우 역할 번호: " << result.camera_index
        << "\n실제 장치 번호: " << result.device_index << "\n백엔드: " << result.backend_name << "\n실물 구분: " << result.expected << "\n결과: " << result.status
        << "\n비교: " << compare_live_result(result) << "\n대비 기준: " << result.contrast_value
        << "\n탐색 높이: " << result.search_range.top << '~' << result.search_range.bottom
        << "\n최대 크기(%): " << result.search_range.max_scale << "\n최고 무늬 점수: " << result.location.raw_score
        << "\n선택한 점수: " << result.location.score << "\n보정각: " << result.location.angle << "\n크기 배율: " << result.location.scale
        << "\n세로 배율: " << result.location.vertical_scale
        << "\n확인한 최대 위치 증거 수: " << result.location.maximum_roots
        << "\n끝 핀 번호 기준 확인: " << (result.location.end_alignment_confirmed ? "확인" : "미확인")
        << "\n핀 후보 수: " << result.pins.candidate_count << "\n검사 설명: " << result.pins.message
        << "\n진단용 누락 의심 자리: ";
    for (int position : result.pins.missing_positions) info << position << ' ';
    info << "\n누락 의심 핀 번호(설정 기준): ";
    for (int number : result.pins.missing_pin_numbers) info << number << ' ';
    info << "\n표시 번호 순서: ";
    for (int slot = 1; slot <= PINS_PER_SIDE; ++slot)
        info << pin_number(slot, result.camera_index == RIGHT_CAMERA_ROLE) << ' ';
    info << "\n시작점 신호: ";
    for (double value : result.pins.root_strengths) info << value << ' ';
    info << "\n줄기 신호: ";
    for (double value : result.pins.stem_strengths) info << value << ' ';
    info << "\n시작점 밝은 면의 밝기: ";
    for (double value : result.pins.root_peaks) info << value << ' ';
    info << "\n시작점 밝은 면의 높이: ";
    for (double value : result.pins.root_heights) info << value << ' ';
    info << "\n검사 버전: " << INSPECTION_VERSION << "\n시작점 밝기 기준: " << result.pins.root_brightness
        << "\n시작점 최소 높이: " << result.pins.minimum_root_height
        << "\n밝기 비교 기준: " << result.pins.peak_reference << "\n대비 비교 기준: " << result.pins.contrast_reference;
    info << "\n핀 확대·이진화 파일은 해당 처리 단계까지 성공한 경우에만 저장합니다.\n";
    info.close();
    if (!info) return false;
    if (saved_folder) *saved_folder = folder;
    return true;
}
