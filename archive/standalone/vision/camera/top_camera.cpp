// 상단 카메라의 수동 촬영 화면이다. 이번 단계에는 자동 촬영을 연결하지 않는다.
#include "top_capture.h"
#include <opencv2/highgui.hpp>
#include <iostream>

using namespace cv;
using namespace std;

// 팀원 함수가 연결되기 전까지 입력이 전달되는지만 확인한다. YOLO 검사는 실행하지 않는다.
void receive_top_image_for_test(const TopCapture& capture) {
    cout << "수신 함수 입력 확인: " << capture.inspection_id << " / "
        << capture.image.cols << 'x' << capture.image.rows << " / " << capture.image_path.u8string() << '\n';
    cout << "실제 YOLO 판정은 아직 연결되지 않았습니다.\n";
}

int run_top_camera() {
    CameraSettings settings = load_camera_settings();
    if (settings.top_device == settings.left_device || settings.top_device == settings.right_device) {
        cerr << "상단 장치 번호가 측면과 중복됩니다. camera_config.ini의 top_device를 확인해 주세요.\n";
        return 1;
    }
    cout << "상단 촬영 버전: " << TOP_CAPTURE_VERSION << "\n상단 장치 " << settings.top_device
        << " / " << settings.backend_name << " / 요청 해상도 " << settings.top_width << 'x' << settings.top_height << '\n';
    VideoCapture camera;
    if (!camera.open(settings.top_device, settings.backend)) {
        cerr << "상단 카메라를 열지 못했습니다. 실제 장치 번호·백엔드·다른 프로그램 사용 여부를 확인해 주세요.\n";
        return 1;
    }
    camera.set(CAP_PROP_FRAME_WIDTH, settings.top_width);
    camera.set(CAP_PROP_FRAME_HEIGHT, settings.top_height);
    namedWindow("TOP_PREVIEW", WINDOW_NORMAL);
    namedWindow("TOP_CAPTURE_LAST", WINDOW_NORMAL);
    imshow("TOP_CAPTURE_LAST", Mat::zeros(480, 640, CV_8UC3));
    cout << "상단 화면인지 먼저 확인하세요. 스페이스: 촬영·저장·수신 함수 호출 / Esc: 종료\n";
    cout << "G/M/U 입력은 필요하지 않습니다. 현재 수신 함수는 연결 시험용이며 실제 YOLO 판정은 하지 않습니다.\n";
    cout << "센서·벨트 정지 신호는 아직 연결되지 않았습니다. 지금은 직접 벨트를 정지한 후 촬영하세요.\n";
    bool size_reported = false;
    while (true) {
        Mat preview;
        if (!camera.read(preview) || preview.empty()) {
            cerr << "상단 미리보기 프레임을 읽지 못했습니다. 이전 사진을 촬영 결과로 사용하지 않습니다.\n";
            camera.release();
            destroyAllWindows();
            return 1;
        }
        if (!size_reported) {
            cout << "실제 상단 해상도: " << preview.cols << 'x' << preview.rows << " / 원본 크기로 전달합니다.\n";
            size_reported = true;
        }
        imshow("TOP_PREVIEW", preview);
        int key = waitKey(30);
        if (key == 27 || getWindowProperty("TOP_PREVIEW", WND_PROP_VISIBLE) < 1
            || getWindowProperty("TOP_CAPTURE_LAST", WND_PROP_VISIBLE) < 1) break;
        if (key != ' ') continue;
        TopCapture capture;
        string error;
        bool completed = capture_top_once(camera, settings, make_top_inspection_id(),
            receive_top_image_for_test, capture, error);
        if (capture.image_saved) {
            imshow("TOP_CAPTURE_LAST", capture.image);
            cout << "상단 원본 저장: " << capture.image_path.u8string() << '\n';
        }
        if (completed) cout << "촬영·함수 호출 시험 완료. YOLO 검사 결과는 없습니다.\n";
        else cerr << error << '\n';
    }
    camera.release();
    destroyAllWindows();
    return 0;
}
