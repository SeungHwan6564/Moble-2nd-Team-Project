// 저장된 사진을 넘겨 보거나 일괄 검사한다. 현장 실행과 별개의 개발 도구다.
#include "app.h"
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <fstream>
#include <iostream>

using namespace cv;
using namespace std;
namespace fs = filesystem;

vector<fs::path> read_image_paths(const fs::path& folder) {
    vector<fs::path> paths;
    if (!fs::is_directory(folder)) return paths;
    for (const auto& entry : fs::directory_iterator(folder)) {
        if (entry.is_regular_file() && entry.path().extension() == ".png") paths.push_back(entry.path());
    }
    sort(paths.begin(), paths.end());
    return paths;
}

int check_side_images(bool right_side) {
    CameraSettings settings = load_camera_settings();
    SearchRange search_range = right_side ? settings.right_search : default_search_range(false);
    fs::path root = fs::u8path(u8"MCP3008_측면데이터") / (right_side ? "right" : "left");
    if (read_image_paths(root / "normal").empty() || read_image_paths(root / "pin_missing").empty()) {
        cerr << "MCP3008_측면데이터의 해당 측면 normal/pin_missing 폴더에 새 8핀 사진을 넣어 주세요. 기존 7핀 자료는 사용하지 않습니다.\n";
        return 1;
    }
    ofstream report(fs::u8path(right_side ? u8"MCP3008_오른쪽_검사결과_v3.csv" : u8"MCP3008_왼쪽_검사결과_v3.csv"), ios::binary);
    if (!report) { cerr << "결과 파일을 만들 수 없습니다. 열려 있다면 닫아 주세요.\n"; return 1; }
    report << "\xEF\xBB\xBF";
    report << "자료구분,파일명,처리결과,핀후보수,누락의심자리_화면왼쪽1기준,누락의심핀번호,핀줄점수,기울기보정각,영역x,영역y,영역너비,영역높이,시작점신호,줄기신호\n";
    for (const string& group : {string("normal"), string("pin_missing")}) {
        vector<fs::path> paths = read_image_paths(root / group);
        int normal_count = 0, suspect_count = 0, unknown_count = 0, location_failures = 0, read_failures = 0;
        cout << (group == "normal" ? "정상 자료" : "누락 자료") << " 검사 시작: " << paths.size() << "장\n" << flush;
        for (const fs::path& path : paths) {
            Mat image = load_image(path);
            ChipLocation location;
            PinInspection inspection;
            string status;
            if (image.empty()) { status = "읽기 실패"; ++read_failures; }
            else {
                location = find_chip_location(image, right_side, &search_range);
                if (!location.found) { status = location.numbering_ambiguous ? "핀 번호 확인 불가" : "위치 찾기 실패"; ++location_failures; }
                else {
                    inspection = inspect_located_pins(location, DEFAULT_CONTRAST, right_side);
                    if (!inspection.valid) { status = inspection.numbering_ambiguous ? "핀 번호 확인 불가" : "검사 불가"; ++unknown_count; }
                    else if (inspection.missing_positions.empty()) { status = "정상 후보"; ++normal_count; }
                    else { status = "누락 의심"; ++suspect_count; }
                }
            }
            report << (group == "normal" ? "정상" : "누락") << ',' << path.filename().u8string()
                << ',' << status << ',' << inspection.candidate_count << ',';
            for (int position : inspection.missing_positions) report << position << ' ';
            report << ',';
            for (int number : inspection.missing_pin_numbers) report << number << ' ';
            const Rect& bounds = location.source_bounds;
            report << ',' << location.score << ',' << location.angle << ',' << bounds.x << ',' << bounds.y
                << ',' << bounds.width << ',' << bounds.height << ',';
            for (double value : inspection.root_strengths) report << value << ' ';
            report << ',';
            for (double value : inspection.stem_strengths) report << value << ' ';
            report << '\n';
        }
        cout << "정상 후보: " << normal_count << " / 누락 의심: " << suspect_count
            << " / 검사 불가: " << unknown_count << " / 위치 실패: " << location_failures
            << " / 읽기 실패: " << read_failures << '\n';
    }
    report.close();
    if (!report) { cerr << "결과 파일 저장에 실패했습니다.\n"; return 1; }
    cout << (right_side ? "MCP3008_오른쪽_검사결과_v3.csv" : "MCP3008_왼쪽_검사결과_v3.csv") << " 저장 완료. 현재 개발 자료의 결과입니다.\n";
    return 0;
}

int run_image_inspection(bool right_side) {
    CameraSettings settings = load_camera_settings();
    SearchRange search_range = right_side ? settings.right_search : default_search_range(false);
    fs::path side_root = fs::u8path(u8"MCP3008_측면데이터") / (right_side ? "right" : "left");
    fs::path folder = side_root / "normal";
    vector<fs::path> paths = read_image_paths(folder);
    if (paths.empty()) { cerr << "MCP3008_측면데이터의 해당 측면 normal 폴더에 새 8핀 PNG 사진을 넣어 주세요.\n"; return 1; }
    for (const string& name : {string("CHIP_LOCATION"), string("CHIP_ROI"), string("PIN_BINARY"), string("PIN_ROW_TEMPLATE")}) {
        namedWindow(name, WINDOW_NORMAL);
    }
    imshow("PIN_ROW_TEMPLATE", make_pin_row_template());
    cout << "6-6단계: 선택한 측면의 핀 한 줄을 검사합니다. 상단 바디 검사가 아닙니다.\n";
    cout << "N 또는 스페이스: 다음 / P: 이전 / G: 정상 / M: 누락 / B: 일괄 검사 / C: 현장 카메라 / Esc: 종료\n";
    cout << "+ 또는 = / -: 줄기 대비 기준 조절(좌우 초기3). 사진 창에서 영문 키를 사용해 주세요.\n";
    cout << "초록·빨강 상자는 핀 자리 검사 구간입니다. 노란 점은 시작점이며 표시 번호는 좌측1~8·우측9~16 설정입니다.\n";
    size_t index = 0;
    int contrast_value = DEFAULT_CONTRAST;
    bool changed = true;
    while (true) {
        if (changed) {
            Mat image = load_image(paths[index]);
            if (image.empty()) { destroyAllWindows(); return 1; }
            ChipLocation location = find_chip_location(image, right_side, &search_range);
            Mat preview = image.clone();
            Mat pin_view = Mat::zeros(47, PIN_IMAGE_WIDTH, CV_8UC3);
            Mat binary_view = Mat::zeros(47, PIN_IMAGE_WIDTH, CV_8UC1);
            cout << '[' << index + 1 << '/' << paths.size() << "] " << paths[index].filename().u8string()
                << " / 핀 줄 점수: " << location.score << " / 기울기 보정: " << location.angle
                << " / 크기 배율: " << location.scale << '\n';
            if (location.found) {
                polylines(preview, location.outline, true, Scalar(255, 0, 0), 1);
                PinInspection inspection = inspect_located_pins(location, contrast_value, right_side);
                pin_view = inspection.marked_image;
                binary_view = inspection.binary_mask;
                cout << "대비 기준: " << contrast_value << " / 같은 줄에서 확인한 핀: " << inspection.candidate_count
                    << " / " << inspection.message << '\n';
                for (int slot = 0; slot < PINS_PER_SIDE; ++slot) {
                    cout << pin_number(slot + 1, right_side) << "번 시작점/줄기: " << inspection.root_strengths[slot]
                        << '/' << inspection.stem_strengths[slot] << "  ";
                }
                cout << '\n';
                if (!inspection.missing_positions.empty()) {
                    cout << "진단용 미검출 자리(검사창 기준, 실물 번호 미확정): ";
                    for (int position : inspection.missing_positions) cout << position << ' ';
                    cout << " / 설정 핀 번호: ";
                    for (int number : inspection.missing_pin_numbers) cout << number << ' ';
                    cout << '\n';
                }
            }
            else cout << (location.numbering_ambiguous ? "핀 번호 확인 불가: 몸통 경계가 불명확합니다.\n" : "핀 줄 위치 찾기 실패. 정상·누락으로 판정하지 않습니다.\n");
            imshow("CHIP_LOCATION", preview);
            imshow("CHIP_ROI", pin_view);
            imshow("PIN_BINARY", binary_view);
            cout << flush;
            changed = false;
        }
        int key = waitKey(30);
        if (key == 27 || getWindowProperty("CHIP_LOCATION", WND_PROP_VISIBLE) < 1
            || getWindowProperty("CHIP_ROI", WND_PROP_VISIBLE) < 1
            || getWindowProperty("PIN_BINARY", WND_PROP_VISIBLE) < 1
            || getWindowProperty("PIN_ROW_TEMPLATE", WND_PROP_VISIBLE) < 1) break;
        if ((key == 'n' || key == 'N' || key == ' ') && index + 1 < paths.size()) { ++index; changed = true; }
        else if ((key == 'p' || key == 'P') && index > 0) { --index; changed = true; }
        else if (key == 'g' || key == 'G' || key == 'm' || key == 'M') {
            folder = side_root / ((key == 'g' || key == 'G') ? "normal" : "pin_missing");
            paths = read_image_paths(folder);
            if (paths.empty()) { cerr << "확인할 사진이 없습니다.\n"; break; }
            index = 0; contrast_value = DEFAULT_CONTRAST; changed = true;
        }
        else if (key == 'c' || key == 'C') {
            destroyAllWindows();
            return run_camera_inspection(right_side ? RIGHT_CAMERA_ROLE : LEFT_CAMERA_ROLE);
        }
        else if (key == 'b' || key == 'B') {
            if (check_side_images(right_side) != 0) cerr << "일괄 검사에 실패했습니다.\n";
        }
        else if (key == '+' || key == '=' || key == '-') {
            contrast_value = key == '-' ? max(contrast_value - 1, 1) : min(contrast_value + 1, 255);
            changed = true;
        }
    }
    destroyAllWindows();
    cout << "측면 사진 확인을 종료했습니다.\n";
    return 0;
}
