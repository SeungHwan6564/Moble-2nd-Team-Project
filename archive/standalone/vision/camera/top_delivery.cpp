// 상단 원본을 보관한 뒤 수신 함수에 사진과 검사 ID를 전달한다.
#include "top_capture.h"
#include <fstream>

using namespace cv;
using namespace std;
namespace fs = filesystem;

bool valid_top_inspection_id(const string& id) {
    if (id.empty() || id.size() > 64) return false;
    for (char ch : id) {
        bool letter = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
        if (!letter && !(ch >= '0' && ch <= '9') && ch != '-' && ch != '_') return false;
    }
    return true;
}

string make_top_inspection_id() {
    static unsigned int sequence = 0;
    string time = capture_time();
    for (char& ch : time) if (ch == ' ' || ch == ':' || ch == '.') ch = '_';
    return "TOP_" + time + "_" + to_string(++sequence);
}

bool write_top_capture_info(const TopCapture& capture, const string& error) {
    ofstream file(capture.image_path.parent_path() / fs::u8path(u8"촬영정보.txt"), ios::binary);
    if (!file) return false;
    file << "\xEF\xBB\xBF" "상단 촬영 버전: " << TOP_CAPTURE_VERSION
        << "\n검사 ID: " << capture.inspection_id << "\n촬영시각: " << capture.captured_at
        << "\n카메라 역할: TOP\n실제 장치 번호: " << capture.device_index
        << "\n백엔드: " << capture.backend_name << "\n가로: " << capture.image.cols << "\n세로: " << capture.image.rows
        << "\n이미지 파일: top.png\n이미지 저장 완료: " << (capture.image_saved ? "예" : "아니오")
        << "\n수신 함수 호출: " << (capture.receiver_called ? "예" : "아니오")
        << "\n수신 함수 정상 반환: " << (capture.receiver_returned ? "예" : "아니오")
        << "\n오류: " << (error.empty() ? "없음" : error)
        << "\n이 정보는 촬영·함수 호출 기록입니다. 실제 YOLO 판정 결과를 뜻하지 않습니다.\n";
    file.close();
    return static_cast<bool>(file);
}

bool process_top_frame(const Mat& frame, const CameraSettings& settings,
    const string& inspection_id, const TopImageHandler& receiver,
    TopCapture& capture, string& error, const fs::path& output_root) {
    capture = TopCapture();
    error.clear();
    if (!valid_top_inspection_id(inspection_id)) {
        error = "검사 ID는 영문·숫자·하이픈·밑줄의1~64글자로 지정해 주세요.";
        return false;
    }
    if (!receiver) { error = "상단 사진을 받을 수신 함수가 연결되지 않았습니다."; return false; }
    if (frame.empty() || frame.type() != CV_8UC3) {
        error = "상단 카메라의 새 컬러 프레임이 없습니다. 이전 사진은 전달하지 않습니다.";
        return false;
    }
    capture.inspection_id = inspection_id;
    capture.captured_at = capture_time();
    capture.device_index = settings.top_device;
    capture.backend_name = settings.backend_name;
    // 콜백이 실행되는 동안 원본 프레임이 갱신되지 않도록 한 장을 소유한다.
    // 접두어로 윈도우 예약 장치 이름과 검사 ID의 충돌을 피한다.
    fs::path folder = output_root / ("capture_" + inspection_id);
    try {
        capture.image = frame.clone();
        capture.image_path = fs::absolute(folder / "top.png");
        fs::create_directories(output_root);
        // 같은 ID는 사진과 수신 함수를 다시 실행하지 않는다.
        if (!fs::create_directory(folder)) {
            error = "같은 검사 ID의 촬영 폴더가 이미 있습니다. 사진을 덮어쓰거나 중복 전달하지 않았습니다.";
            return false;
        }
        if (!save_png(capture.image_path, capture.image)) {
            error = "상단 원본 저장에 실패했습니다. 저장 공간과 폴더 권한을 확인해 주세요.";
            return false;
        }
        capture.image_saved = true;
        try {
            capture.receiver_called = true;
            receiver(capture);
            capture.receiver_returned = true;
        }
        catch (...) {
            // 수신 함수가 중간에 실패했을 수 있으므로 같은 ID를 자동 재전송하지 않는다.
            error = "상단 수신 함수에서 오류가 발생했습니다. 저장한 원본을 확인하고 연동 코드를 점검해 주세요.";
        }
        if (!write_top_capture_info(capture, error)) {
            if (!error.empty()) error += " ";
            error += "촬영정보 저장에 실패했습니다. 수신 함수 호출 여부도 확인해 주세요.";
        }
        return error.empty();
    }
    catch (const cv::Exception&) { error = "상단 이미지 저장 처리에서 오류가 발생했습니다."; }
    catch (const fs::filesystem_error&) { error = "상단 촬영 폴더를 만들거나 파일을 저장하지 못했습니다."; }
    return false;
}

bool capture_top_once(VideoCapture& camera, const CameraSettings& settings,
    const string& inspection_id, const TopImageHandler& receiver,
    TopCapture& capture, string& error, const fs::path& output_root) {
    capture = TopCapture();
    error.clear();
    Mat frame;
    try {
        // 미리보기의 마지막 사진을 재사용하지 않고 호출 후 프레임을 새로 읽는다.
        if (!camera.isOpened() || !camera.read(frame) || frame.empty()) {
            error = "상단 카메라에서 새 사진을 읽지 못했습니다. 연결 상태를 확인해 주세요.";
            return false;
        }
    }
    catch (const cv::Exception&) { error = "상단 카메라 프레임 읽기에 실패했습니다."; return false; }
    return process_top_frame(frame, settings, inspection_id, receiver, capture, error, output_root);
}
