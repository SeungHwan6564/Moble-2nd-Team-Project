// 실행 모드를 고른다. 측면은side_inspection,상단 촬영은camera_capture에서 읽는다.
#define NOMINMAX
#include <Windows.h>
#include "side_inspection/app.h"
#include "../camera/top_capture.h"
#include <opencv2/core/utils/logger.hpp>
#include <iostream>
#include <exception>

using namespace cv;
using namespace std;
namespace fs = filesystem;

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    utils::logging::setLogLevel(utils::logging::LOG_LEVEL_WARNING);
    try {
        cout << "검사 버전: " << INSPECTION_VERSION << '\n';
        cout << CHIP_NAME << " 측면 핀 검사 / 좌우 각각 " << PINS_PER_SIDE << "핀 / 총 " << PINS_PER_SIDE * 2 << "핀\n";
        if (argc == 2 && string(argv[1]) == "--top") return run_top_camera();
        if (argc == 2 && string(argv[1]) == "--check-left") return check_side_images(false);
        if (argc == 2 && string(argv[1]) == "--check-right") return check_side_images(true);
        if (argc == 2 && string(argv[1]) == "--check-all") {
            if (check_side_images(false) != 0) return 1;
            return check_side_images(true);
        }
        if (argc == 2 && string(argv[1]) == "--check-runtime") {
            CameraSettings settings = load_camera_settings();
            cout << "실행 의존성 로드 완료. OpenCV " << CV_VERSION << " / 좌측 장치 " << settings.left_device
                << " / 우측 장치 " << settings.right_device << " / " << settings.backend_name << '\n';
            cout << "상단 촬영 " << TOP_CAPTURE_VERSION << " / 상단 장치 " << settings.top_device
                << " / 요청 해상도 " << settings.top_width << 'x' << settings.top_height << '\n';
            cout << "상단 장치 번호는 임시 기본값일 수 있습니다. 실제 화면을 확인하세요.\n";
            cout << "우측 탐색 높이 " << settings.right_search.top << '~' << settings.right_search.bottom
                << " / 최대 크기 " << settings.right_search.max_scale << "%\n";
            cout << "표시 핀 번호: 좌측 화면 왼쪽부터1~8, 우측 화면 왼쪽부터9~16. 실제 설치 방향을 확인하세요.\n";
            return 0;
        }
        if (argc == 2 && string(argv[1]) == "--images") return run_image_inspection(false);
        if (argc == 2 && string(argv[1]) == "--images-right") return run_image_inspection(true);
        if ((argc == 2 || argc == 3) && string(argv[1]) == "--camera") {
            int index = LEFT_CAMERA_ROLE;
            if (argc == 3) {
                string argument = argv[2];
                if (argument != "1" && argument != "2") {
                    cerr << "실행 인자는 역할1(좌측) 또는 역할2(우측)입니다. 실제 장치0 등은 camera_config.ini에서 지정하세요.\n";
                    return 1;
                }
                index = argument == "1" ? LEFT_CAMERA_ROLE : RIGHT_CAMERA_ROLE;
            }
            return run_camera_inspection(index);
        }
        if (argc != 1) { cerr << "사용 방법: 기본 좌측 실행 / --camera 1 또는 2 / --top / --check-runtime / --images / --images-right / --check-all\n"; return 1; }
        return run_camera_inspection(LEFT_CAMERA_ROLE);
    }
    catch (const cv::Exception& error) {
        cerr << "OpenCV 처리 오류가 발생했습니다. 오류 코드: " << error.code << '\n';
        return 1;
    }
    catch (const exception& error) {
        cerr << "설정 또는 파일 처리 오류: " << error.what() << "\n";
        return 1;
    }
}
