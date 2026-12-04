// 실제 카메라 번호 설정과 화면·키 입력을 담당한다.
#include "app.h"
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace cv;
using namespace std;
namespace fs = filesystem;

CameraSettings load_camera_settings() {
    CameraSettings settings;
    ifstream file("camera_config.ini");
    if (!file) {
        cout << "camera_config.ini 없음: 좌측 장치1·우측 장치0·상단 장치2·DSHOW 기본 설정 사용\n";
        return settings;
    }
    string line;
    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        if (line.empty() || line[0] == '#') continue;
        size_t equal = line.find('=');
        if (equal == string::npos) throw runtime_error("카메라 설정 줄에 =가 없습니다.");
        string key = line.substr(0, equal), value = line.substr(equal + 1);
        auto trim = [](string text) {
            size_t begin = text.find_first_not_of(" \t");
            if (begin == string::npos) return string();
            return text.substr(begin, text.find_last_not_of(" \t") - begin + 1);
        };
        key = trim(key); value = trim(value);
        if (key == "backend") {
            if (value == "dshow") settings.backend = CAP_DSHOW;
            else if (value == "msmf") settings.backend = CAP_MSMF;
            else throw runtime_error("backend는 dshow 또는 msmf여야 합니다.");
            settings.backend_name = value;
        }
        else if (key == "left_device" || key == "right_device" || key == "top_device" || key == "top_width" || key == "top_height" || key == "right_search_top" || key == "right_search_bottom" || key == "right_max_scale") {
            if (value.empty() || value.find_first_not_of("0123456789") != string::npos)
                throw runtime_error("카메라 설정값은0 이상의 정수여야 합니다.");
            int device;
            try { device = stoi(value); } catch (...) { throw runtime_error("카메라 설정값이 너무 큽니다."); }
            if (key == "left_device") settings.left_device = device;
            else if (key == "right_device") settings.right_device = device;
            else if (key == "top_device") settings.top_device = device;
            else if (key == "top_width") settings.top_width = device;
            else if (key == "top_height") settings.top_height = device;
            else if (key == "right_search_top") settings.right_search.top = device;
            else if (key == "right_search_bottom") settings.right_search.bottom = device;
            else settings.right_search.max_scale = device;
        }
        else throw runtime_error("알 수 없는 카메라 설정 항목입니다.");
    }
    if (settings.left_device == settings.right_device)
        throw runtime_error("좌측과 우측 장치 번호가 같습니다. 서로 다른 번호를 지정하세요.");
    if (settings.right_search.top < 0 || settings.right_search.bottom > 480
        || settings.right_search.top >= settings.right_search.bottom
        || settings.right_search.max_scale < 80 || settings.right_search.max_scale > 300)
        throw runtime_error("우측 탐색은 0~480 안의 시작/끝 높이, 최대 크기는80~300으로 설정하세요.");
    if (settings.top_width < 1 || settings.top_width > 8192 || settings.top_height < 1 || settings.top_height > 8192)
        throw runtime_error("상단 요청 해상도는 가로·세로 각각1~8192 범위로 지정해 주세요.");
    return settings;
}

int device_for_role(const CameraSettings& settings, int role) {
    return role == LEFT_CAMERA_ROLE ? settings.left_device : settings.right_device;
}

int run_camera_inspection(int camera_index) {
    CameraSettings settings = load_camera_settings();
    VideoCapture camera;
    bool open_requested = true;
    bool read_error_reported = false;
    string expected = "미지정";
    int contrast_value = DEFAULT_CONTRAST;
    LiveInspection last_result;
    fs::path last_saved_folder;
    namedWindow("LIVE_PREVIEW", WINDOW_NORMAL);
    namedWindow("LIVE_RESULT_LAST", WINDOW_NORMAL);
    namedWindow("LIVE_PIN_ROI_LAST", WINDOW_NORMAL);
    namedWindow("LIVE_PIN_BINARY_LAST", WINDOW_NORMAL);
    cout << "역할1=좌측 장치" << settings.left_device << " / 역할2=우측 장치" << settings.right_device
        << " / 백엔드 " << settings.backend_name << '\n';
    cout << "1/2는 역할 선택 키입니다. 실제 장치 번호는 camera_config.ini에서 변경 후 재실행하세요.\n";
    cout << "1: 좌측 검사 / 2: 우측 검사 / G: 정상 실물 / M: 누락 실물 / U: 미지정\n";
    cout << "스페이스: 검사·사진 자동 저장·CSV 기록 / S: 저장 위치 확인·실패 시 재시도 / +/-: 대비 / Esc: 종료\n";
    cout << "선택한 좌우 측면 카메라 화면인지 먼저 확인하세요. 장치 정지 신호·자동 촬영·서버 연동은 아직 없습니다.\n";
    cout << "검사할 때마다 MCP3008_현장검사 아래 새 폴더에 저장합니다. 이전 사진을 보존합니다.\n";
    cout << "표시 번호: 좌측1~8 / 우측9~16. 실물 방향을 맞춰 주세요. 끝 핀은 몸통 경계로 번호를 확인하며 불명확하면 판정을 보류합니다.\n";
    while (true) {
        if (open_requested) {
            camera.release();
            last_result = LiveInspection();
            last_saved_folder.clear();
            imshow("LIVE_RESULT_LAST", Mat::zeros(480, 640, CV_8UC3));
            imshow("LIVE_PIN_ROI_LAST", Mat::zeros(47, PIN_IMAGE_WIDTH, CV_8UC3));
            imshow("LIVE_PIN_BINARY_LAST", Mat::zeros(47, PIN_IMAGE_WIDTH, CV_8UC1));
            int device_index = device_for_role(settings, camera_index);
            cout << (camera_index == LEFT_CAMERA_ROLE ? "좌측" : "우측") << " 연결 시도: 실제 장치 "
                << device_index << " / " << settings.backend_name << '\n';
            bool opened = camera.open(device_index, settings.backend);
            if (opened) {
                camera.set(CAP_PROP_FRAME_WIDTH, 640);
                camera.set(CAP_PROP_FRAME_HEIGHT, 480);
                cout << (camera_index == LEFT_CAMERA_ROLE ? "좌측 역할 연결. 핀 검사 가능.\n" : "우측 역할 연결. 우측 기준으로 핀 검사.\n");
            }
            else cout << "연결 실패: 위 실제 장치 번호·백엔드를 확인하고 다른 촬영 프로그램을 종료하세요. 설정 변경 후 재실행하세요.\n";
            read_error_reported = false;
            open_requested = false;
        }
        Mat frame;
        bool frame_ready = camera.isOpened() && camera.read(frame) && !frame.empty();
        if (frame_ready) {
            if (!read_error_reported) {
                cout << "실제 해상도: " << frame.cols << 'x' << frame.rows
                    << (frame.size() != Size(640, 480) ? " / 640x480이 아니므로 검사 보류\n"
                        : (camera_index == LEFT_CAMERA_ROLE ? " / 좌측 검사 가능\n" : " / 우측 검사 가능\n"));
                read_error_reported = true;
            }
            Mat preview = frame.clone();
            SearchRange range = camera_index == RIGHT_CAMERA_ROLE ? settings.right_search : default_search_range(false);
            Rect band = Rect(0, range.top, frame.cols, range.bottom - range.top) & Rect(0, 0, frame.cols, frame.rows);
            if (!band.empty()) rectangle(preview, band, Scalar(255, 255, 0), 1);
            imshow("LIVE_PREVIEW", preview);
        }
        else imshow("LIVE_PREVIEW", Mat::zeros(480, 640, CV_8UC3));
        int key = waitKey(30);
        if (key == 27 || getWindowProperty("LIVE_PREVIEW", WND_PROP_VISIBLE) < 1
            || getWindowProperty("LIVE_RESULT_LAST", WND_PROP_VISIBLE) < 1
            || getWindowProperty("LIVE_PIN_ROI_LAST", WND_PROP_VISIBLE) < 1
            || getWindowProperty("LIVE_PIN_BINARY_LAST", WND_PROP_VISIBLE) < 1) break;
        if (key == '1' || key == '2') { camera_index = key - '0'; contrast_value = DEFAULT_CONTRAST; open_requested = true; }
        else if (key == 'g' || key == 'G' || key == 'm' || key == 'M' || key == 'u' || key == 'U') {
            expected = (key == 'g' || key == 'G') ? "정상" : ((key == 'm' || key == 'M') ? "누락" : "미지정");
            cout << "다음 검사 실물 구분: " << expected << '\n';
        }
        else if (key == '+' || key == '=' || key == '-') {
            contrast_value = key == '-' ? max(contrast_value - 1, 1) : min(contrast_value + 1, 255);
            cout << "다음 검사 대비 기준: " << contrast_value << '\n';
        }
        else if (key == ' ') {
            if (!frame_ready) { cout << "새 프레임이 없어 검사하지 않습니다. 연결 상태를 확인하세요.\n"; continue; }
            SearchRange range = camera_index == RIGHT_CAMERA_ROLE ? settings.right_search : default_search_range(false);
            last_result = inspect_live_frame(frame, camera_index, expected, contrast_value, &range);
            last_result.device_index = device_for_role(settings, camera_index);
            last_result.backend_name = settings.backend_name;
            imshow("LIVE_RESULT_LAST", last_result.marked_image);
            imshow("LIVE_PIN_ROI_LAST", last_result.pins.marked_image.empty() ? Mat::zeros(47, PIN_IMAGE_WIDTH, CV_8UC3) : last_result.pins.marked_image);
            imshow("LIVE_PIN_BINARY_LAST", last_result.pins.binary_mask.empty() ? Mat::zeros(47, PIN_IMAGE_WIDTH, CV_8UC1) : last_result.pins.binary_mask);
            cout << last_result.captured_at << " / " << last_result.status << " / 핀 " << last_result.pins.candidate_count
                << " / 실물 " << last_result.expected << " / " << compare_live_result(last_result) << '\n';
            cout << "탐색 높이 " << last_result.search_range.top << '~' << last_result.search_range.bottom
                << " / 최대 크기 " << last_result.search_range.max_scale << "% / 최고 무늬 " << last_result.location.raw_score
                << " / 확인한 최대 위치 증거 " << last_result.location.maximum_roots << '\n';
            cout << "누락 의심 핀 번호(설정 기준): ";
            for (int number : last_result.pins.missing_pin_numbers) cout << number << ' ';
            cout << '\n';
            last_saved_folder.clear();
            if (save_live_images(last_result, &last_saved_folder))
                cout << "사진 자동 저장: " << last_saved_folder.u8string() << '\n';
            else cerr << "사진 저장 실패. 저장 공간·폴더 쓰기 권한을 확인하고 S로 재시도하세요.\n";
            if (!append_live_record(last_result)) cerr << "MCP3008_현장검사_기록_v3.csv 저장 실패. 파일이 열려 있다면 닫아 주세요.\n";
        }
        else if (key == 's' || key == 'S') {
            if (last_result.original.empty()) cout << "스페이스로 먼저 한 번 검사해 주세요.\n";
            else if (!last_saved_folder.empty()) cout << "이미 저장한 사진 위치: " << last_saved_folder.u8string() << '\n';
            else if (save_live_images(last_result, &last_saved_folder)) cout << "사진 저장: " << last_saved_folder.u8string() << '\n';
            else cerr << "현장 사진 저장 실패. 저장 공간·폴더 쓰기 권한을 확인하세요.\n";
        }
    }
    camera.release();
    destroyAllWindows();
    return 0;
}
