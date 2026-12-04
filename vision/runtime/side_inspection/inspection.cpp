// 핀 위치 찾기·보정·판정만 담당한다. 정답이나 사진 파일명을 사용하지 않는다.
#include "app.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>

using namespace cv;
using namespace std;
namespace fs = filesystem;

SearchRange default_search_range(bool right_side) {
    return right_side ? SearchRange{60, 360, 200} : SearchRange{85, 230, 150};
}

// 정해진 실물 방향에서 우측 화면 왼쪽부터9~16으로 표시한다.
int pin_number(int local_position, bool right_side) {
    return local_position + (right_side ? PINS_PER_SIDE : 0);
}

// 1. 사진 대신 일정한 핀 간격의 모양으로 위치를 찾는다.
Mat make_pin_row_template() {
    Mat pattern = Mat::zeros(10, PIN_IMAGE_WIDTH, CV_8UC1);
    for (int index = 0; index < PINS_PER_SIDE; ++index) {
        pattern(Rect(FIRST_PIN_CENTER - 3 + index * PIN_PITCH, 4, 6, 6)).setTo(255);
    }
    return pattern;
}

struct PinRoot {
    double strength = -255;
    int center = 0;
};

PinRoot measure_pin_root(const Mat& gray, int expected_center) {
    PinRoot result;
    int radius = 4;
    for (int center = max(6, expected_center - radius); center <= min(gray.cols - 7, expected_center + radius); ++center) {
        double value = mean(gray(Rect(center - 2, 14, 5, 6)))[0]
            - (mean(gray(Rect(center - 6, 14, 2, 6)))[0] + mean(gray(Rect(center + 4, 14, 2, 6)))[0]) * 0.5;
        if (value > result.strength) { result.strength = value; result.center = center; }
    }
    return result;
}

double median_value(vector<double> values) {
    sort(values.begin(), values.end());
    size_t middle = values.size() / 2;
    return (values.size() % 2) ? values[middle] : (values[middle - 1] + values[middle]) * 0.5;
}

int root_patch_height(const Mat& gray, int center, double brightness) {
    Mat mask, labels, stats, centers;
    compare(gray(Rect(center - 4, 13, 9, 10)), brightness, mask, CMP_GE);
    int count = connectedComponentsWithStats(mask, labels, stats, centers);
    int best_area = 0, height = 0;
    for (int label = 1; label < count; ++label) {
        int width = stats.at<int>(label, CC_STAT_WIDTH);
        int current_height = stats.at<int>(label, CC_STAT_HEIGHT);
        int area = stats.at<int>(label, CC_STAT_AREA);
        if (width >= 3 && current_height >= 2 && area >= 6 && area > best_area) {
            best_area = area;
            height = current_height;
        }
    }
    return height;
}

double root_patch_peak(const Mat& smooth, int center) {
    double peak;
    minMaxLoc(smooth(Rect(center - 3, 14, 7, 8)), nullptr, &peak);
    return peak;
}

Mat make_stem_contrast(const Mat& gray) {
    Mat background, gray_float, background_float, contrast;
    GaussianBlur(gray, background, Size(11, 1), 0);
    gray.convertTo(gray_float, CV_32F);
    background.convertTo(background_float, CV_32F);
    absdiff(gray_float, background_float, contrast);
    return contrast;
}

double measure_pin_stem(const Mat& contrast, int center, bool right_side, int& stem_center) {
    int top = right_side ? 31 : 25;
    int height = right_side ? 11 : 14;
    double strongest = 0;
    stem_center = center;
    for (int col = center - 4; col <= center + 4; ++col) {
        double value = mean(contrast(Rect(col, top, 1, height)))[0];
        if (value > strongest) { strongest = value; stem_center = col; }
    }
    return strongest;
}

bool bright_root_confirmed(double peak, double strength, double peak_reference, double contrast_reference) {
    // 밝기가 조금 낮아도 이웃 배경과 대비가 충분히 크면 같은 핀 줄의 시작점으로 인정한다.
    return peak >= peak_reference * 0.96
        || (peak >= peak_reference * 0.92 && strength >= contrast_reference * 0.65);
}

// 2. 정렬된 한 줄에서 여덟 자리의 시작점·줄기를 확인한다.
PinInspection inspect_pin_roi(const Mat& pin_image, int contrast_value, bool right_side) {
    PinInspection result;
    if (pin_image.empty()) { result.message = "검사 불가: 핀 영역이 없습니다."; return result; }
    resize(pin_image, result.marked_image, Size(PIN_IMAGE_WIDTH, 47));
    Mat gray, smooth, gray_float;
    cvtColor(result.marked_image, gray, COLOR_BGR2GRAY);
    Mat contrast = make_stem_contrast(gray);
    gray.convertTo(gray_float, CV_32F);
    blur(gray_float, smooth, Size(3, 3));
    for (int slot = 0; slot < PINS_PER_SIDE; ++slot)
        result.root_peaks.push_back(root_patch_peak(smooth, FIRST_PIN_CENTER + PIN_PITCH * slot));
    result.peak_reference = median_value(result.root_peaks);
    result.root_brightness = max(140.0, result.peak_reference * 0.75);
    for (int slot = 0; slot < PINS_PER_SIDE; ++slot)
        result.root_heights.push_back(root_patch_height(gray, FIRST_PIN_CENTER + PIN_PITCH * slot, result.root_brightness));
    vector<double> strong_heights = result.root_heights;
    sort(strong_heights.begin(), strong_heights.end(), greater<double>());
    strong_heights.resize(MIN_CONFIRMED_PINS);
    result.minimum_root_height = max(3.0, median_value(strong_heights) * 0.5);
    Mat mask;
    compare(contrast, static_cast<double>(contrast_value), mask, CMP_GT);
    result.binary_mask = Mat::zeros(gray.size(), CV_8UC1);
    // 표시 마스크도 선택한 핀 열의 구간으로 제한한다. 반대쪽 전체 영역을 계수하지 않는다.
    mask(Rect(4, 14, PIN_IMAGE_WIDTH - 6, 25)).copyTo(result.binary_mask(Rect(4, 14, PIN_IMAGE_WIDTH - 6, 25)));
    vector<bool> detected(PINS_PER_SIDE, false);
    vector<int> stem_centers;
    vector<int> root_centers;
    for (int index = 0; index < PINS_PER_SIDE; ++index) {
        int center = FIRST_PIN_CENTER + PIN_PITCH * index;
        PinRoot root = measure_pin_root(gray, center);
        double root_strength = root.strength;
        int stem_center;
        double stem_strength = measure_pin_stem(contrast, root.center, right_side, stem_center);
        result.root_strengths.push_back(root_strength);
        result.stem_strengths.push_back(stem_strength);
        stem_centers.push_back(stem_center);
        root_centers.push_back(root.center);
    }
    vector<double> strong_roots = result.root_strengths;
    sort(strong_roots.begin(), strong_roots.end(), greater<double>());
    strong_roots.resize(MIN_CONFIRMED_PINS);
    result.contrast_reference = median_value(strong_roots);
    for (int index = 0; index < PINS_PER_SIDE; ++index) {
        detected[index] = result.root_strengths[index] >= max(20.0, contrast_value * 2.0)
            && result.stem_strengths[index] >= contrast_value
            && result.root_heights[index] >= result.minimum_root_height
            && bright_root_confirmed(result.root_peaks[index], result.root_strengths[index],
                result.peak_reference, result.contrast_reference);
        if (detected[index]) ++result.candidate_count;
    }
    // 한 줄의 증거가 부족하면 여러 핀 누락과 추출 실패를 구분할 수 없어 판정을 보류한다.
    result.valid = result.candidate_count >= MIN_CONFIRMED_PINS;
    for (int index = 0; index < PINS_PER_SIDE; ++index) {
        int center = FIRST_PIN_CENTER + PIN_PITCH * index;
        Scalar color = result.valid
            ? (detected[index] ? Scalar(0, 255, 0) : Scalar(0, 0, 255)) : Scalar(0, 165, 255);
        // 사각형은 핀 자리의 검사 구간이다. 윤곽선이나 측정된 핀 길이가 아니다.
        rectangle(result.marked_image, Rect(center - 4, 14, 9, 26), color, 1);
        int number = pin_number(index + 1, right_side);
        putText(result.marked_image, to_string(number), Point(center - (right_side ? 6 : 3), 11),
            FONT_HERSHEY_SIMPLEX, right_side ? 0.28 : 0.3, color, 1);
        if (detected[index]) {
            circle(result.marked_image, Point(root_centers[index], 16), 1, Scalar(0, 255, 255), FILLED);
            line(result.marked_image, Point(root_centers[index], 20), Point(stem_centers[index], 32), color, 1);
        }
        else if (result.valid) {
            result.missing_positions.push_back(index + 1);
            result.missing_pin_numbers.push_back(pin_number(index + 1, right_side));
        }
    }
    if (!result.valid) result.message = "검사 불가: 같은 줄에서 확인한 핀이 " + to_string(MIN_CONFIRMED_PINS) + "개 미만입니다.";
    else if (result.missing_positions.empty()) result.message = "정상 후보: 선택한 앞쪽 한 줄의 핀 " + to_string(PINS_PER_SIDE) + "개 확인.";
    else result.message = "핀 누락 의심: 같은 자리의 시작점·줄기 중 신호가 부족합니다.";
    return result;
}

// 몸통의 긴 가로 경계로 양끝을 찾는다. 끊어진 핀 줄은 이 기준으로 사용하지 않는다.
// 반환값: 1=번호 기준 일치, 0=몸통 경계와 불일치, -1=가로 경계 증거 부족.
int body_top_alignment(const Mat& straight, const Rect& candidate, double scale) {
    int padding = cvRound(PIN_PITCH * 2 * scale);
    int above = cvRound(30.0 * candidate.height / 47);
    Rect expanded(candidate.x - padding, candidate.y - above,
        candidate.width + padding * 2, candidate.height + above);
    if ((expanded & Rect(0, 0, straight.cols, straight.rows)) != expanded) return -1;
    Mat normalized;
    resize(straight(expanded), normalized, Size(150, 77));
    double best_strength = 0;
    int best_left = -100, best_right = -100;
    for (int row = 4; row < 36; ++row) {
        Mat before, after, difference, mask;
        reduce(normalized.rowRange(row - 3, row), before, 0, REDUCE_AVG, CV_32F);
        reduce(normalized.rowRange(row, row + 3), after, 0, REDUCE_AVG, CV_32F);
        absdiff(before, after, difference);
        blur(difference, difference, Size(3, 1));
        compare(difference, 15, mask, CMP_GE);
        morphologyEx(mask, mask, MORPH_CLOSE, getStructuringElement(MORPH_RECT, Size(5, 1)));
        int first = -1;
        for (int col = 0; col <= mask.cols; ++col) {
            bool edge = col < mask.cols && mask.at<unsigned char>(0, col) != 0;
            if (edge && first < 0) first = col;
            if (edge || first < 0) continue;
            int width = col - first;
            if (first >= 6 && col < 147 && width >= 80 && width <= 112) {
                vector<double> strengths;
                int strong = 0;
                for (int x = first; x < col; ++x) {
                    double value = difference.at<float>(0, x);
                    strengths.push_back(value);
                    if (value >= 15) ++strong;
                }
                double strength = median_value(strengths);
                if (strong >= width * 0.8 && strength > best_strength) {
                    best_strength = strength;
                    best_left = first - 24;
                    best_right = col - 24;
                }
            }
            first = -1;
        }
    }
    if (best_strength == 0) return -1;
    return best_left >= -2 && best_left <= 10 && best_right >= 96 && best_right <= 108 ? 1 : 0;
}

// 끝 핀이 비었으면 반복되는 핀 무늬 대신 몸통 양끝으로 번호 기준을 확인한다.
// 몸통은 위치 기준으로만 사용한다. 바디 불량을 판정하는 검사가 아니다.
bool end_pin_alignment_confirmed(const Mat& straight, const Rect& candidate, double scale) {
    int top_alignment = body_top_alignment(straight, candidate, scale);
    if (top_alignment >= 0) return top_alignment == 1;
    int padding = cvRound(PIN_PITCH * 2 * scale);
    Rect expanded(candidate.x - padding, candidate.y, candidate.width + padding * 2, candidate.height);
    if ((expanded & Rect(0, 0, straight.cols, straight.rows)) != expanded) return false;
    Mat normalized;
    resize(straight(expanded), normalized, Size(PIN_IMAGE_WIDTH + PIN_PITCH * 4, 47));
    int previous_left = -100, previous_right = -100;
    // 위아래 두 띠의 경계가 같아야 한다. 라벨·배경·핀 반사를 몸통 끝으로 잡는 것을 막는다.
    for (int top : {5, 10}) {
        Mat profile;
        reduce(normalized(Rect(0, top, normalized.cols, 4)), profile, 0, REDUCE_AVG, CV_32F);
        auto strongest_edge = [&](int first, int last, bool left, int& position) {
            double strongest = 0;
            for (int col = first; col <= last; ++col) {
                double before = mean(profile.colRange(col - 4, col))[0];
                double after = mean(profile.colRange(col, col + 4))[0];
                double value = left ? before - after : after - before;
                if (value > strongest) { strongest = value; position = col - PIN_PITCH * 2; }
            }
            return strongest;
        };
        int left_edge = -100, right_edge = -100;
        double left_strength = strongest_edge(8, 48, true, left_edge);
        double right_strength = strongest_edge(104, 146, false, right_edge);
        // 한 칸 밖까지 먼저 찾아야 잘못 잘린 창의 안쪽 경계를 시작점으로 오인하지 않는다.
        if (left_strength < 15 || right_strength < 15
            || left_edge < -2 || left_edge > 10 || right_edge < 96 || right_edge > 108) return false;
        if (top == 10 && (abs(left_edge - previous_left) > 3 || abs(right_edge - previous_right) > 3)) return false;
        previous_left = left_edge;
        previous_right = right_edge;
    }
    return true;
}

// 3. 회전과 크기를 맞추며 검사할 핀 줄을 찾는다.
ChipLocation find_chip_location(const Mat& image, bool right_side, const SearchRange* custom_range) {
    ChipLocation result;
    if (image.empty() || image.cols < PIN_IMAGE_WIDTH || image.rows < 245) return result;
    Mat gray;
    cvtColor(image, gray, COLOR_BGR2GRAY);
    Mat pattern = make_pin_row_template();
    Point best_position;
    Mat best_rotation;
    // 현재 좌우 설치의 탐색 범위다. 현장 카메라 높이가 바뀌면 다시 확인한다.
    SearchRange range = custom_range ? *custom_range : default_search_range(right_side);
    Rect search_area = Rect(0, range.top, image.cols, range.bottom - range.top)
        & Rect(0, 0, image.cols, image.rows);
    if (search_area.empty()) return result;
    Point2f center(image.cols * 0.5f, image.rows * 0.5f);
    for (int step = -6; step <= 6; ++step) {
        double angle = step * 2.5;
        Mat rotation = getRotationMatrix2D(center, angle, 1);
        Mat straight_gray;
        warpAffine(gray, straight_gray, rotation, image.size());
        for (int percent = 75; percent <= range.max_scale; percent += 5) {
            double scale = percent / 100.0;
            // 핀 간격과 세로 투영 길이를 따로 맞춰 카메라 각도 차이에 대응한다.
            for (double height_ratio : {0.6, 0.8, 1.0}) {
                double vertical_scale = scale * height_ratio;
                Mat scaled_pattern, scores;
                resize(pattern, scaled_pattern, Size(cvRound(PIN_IMAGE_WIDTH * scale), max(3, cvRound(10 * vertical_scale))));
                if (scaled_pattern.cols > search_area.width || scaled_pattern.rows > search_area.height) continue;
                matchTemplate(straight_gray(search_area), scaled_pattern, scores, TM_CCOEFF_NORMED);
                for (int attempt = 0; attempt < 6; ++attempt) {
                    double score;
                    Point local_position;
                    minMaxLoc(scores, nullptr, &score, nullptr, &local_position);
                    result.raw_score = max(result.raw_score, score);
                    if (score < 0.50 || score <= result.score) break;
                    bool accepted = false;
                    // 넓게 제외하기 전에 주변 반 칸·한 칸의 위치도 직접 확인한다.
                    for (int offset : {-PIN_PITCH, -PIN_PITCH / 2, 0, PIN_PITCH / 2, PIN_PITCH}) {
                        int local_x = local_position.x + cvRound(offset * scale);
                        if (local_x < 0 || local_x >= scores.cols) continue;
                        double candidate_score = scores.at<float>(local_position.y, local_x);
                        if (candidate_score < 0.50 || candidate_score <= result.score) continue;
                        Point position(local_x + search_area.x, local_position.y + search_area.y);
                        Rect candidate(position.x, cvRound(position.y - 10 * vertical_scale),
                            cvRound(PIN_IMAGE_WIDTH * scale), cvRound(47 * vertical_scale));
                        if ((candidate & Rect(0, 0, image.cols, image.rows)) != candidate) continue;
                        Mat normalized, pin_color;
                        resize(straight_gray(candidate), normalized, Size(PIN_IMAGE_WIDTH, 47));
                        cvtColor(normalized, pin_color, COLOR_GRAY2BGR);
                        PinInspection evidence = inspect_pin_roi(pin_color, DEFAULT_CONTRAST, right_side);
                        result.maximum_roots = max(result.maximum_roots, evidence.candidate_count);
                        if (!evidence.valid) continue;
                        bool end_missing = find(evidence.missing_positions.begin(), evidence.missing_positions.end(), 1) != evidence.missing_positions.end()
                            || find(evidence.missing_positions.begin(), evidence.missing_positions.end(), PINS_PER_SIDE) != evidence.missing_positions.end();
                        if (end_missing && !end_pin_alignment_confirmed(straight_gray, candidate, scale)) {
                            result.numbering_ambiguous = true;
                            continue;
                        }
                        result.score = candidate_score;
                        result.angle = angle;
                        result.scale = scale;
                        result.vertical_scale = vertical_scale;
                        best_position = position;
                        best_rotation = rotation.clone();
                        accepted = true;
                    }
                    if (accepted) break;
                    Rect rejected(local_position.x - scaled_pattern.cols / 2,
                        local_position.y - scaled_pattern.rows / 2, scaled_pattern.cols, scaled_pattern.rows);
                    rejected &= Rect(0, 0, scores.cols, scores.rows);
                    scores(rejected).setTo(-1);
                }
            }
        }
    }
    // 점수는 모양의 유사도이며 확률이 아니다. 실제 핀 존재는 다음 함수에서 확인한다.
    if (result.score < 0.50) return result;
    double scale = result.scale;
    result.pin_roi = Rect(best_position.x, cvRound(best_position.y - 10 * result.vertical_scale),
        cvRound(PIN_IMAGE_WIDTH * scale), cvRound(47 * result.vertical_scale));
    Rect bounds(0, 0, image.cols, image.rows);
    if ((result.pin_roi & bounds) != result.pin_roi) return result;
    Mat straight_image;
    warpAffine(image, straight_image, best_rotation, image.size());
    resize(straight_image(result.pin_roi), result.pin_image, Size(PIN_IMAGE_WIDTH, 47));
    result.rotation = best_rotation;
    Mat straight_gray;
    cvtColor(straight_image, straight_gray, COLOR_BGR2GRAY);
    result.end_alignment_confirmed = end_pin_alignment_confirmed(straight_gray, result.pin_roi, scale);
    Mat inverse;
    invertAffineTransform(best_rotation, inverse);
    vector<Point2f> corners = {
        Point2f(static_cast<float>(result.pin_roi.x), static_cast<float>(result.pin_roi.y)),
        Point2f(static_cast<float>(result.pin_roi.br().x), static_cast<float>(result.pin_roi.y)),
        Point2f(static_cast<float>(result.pin_roi.br().x), static_cast<float>(result.pin_roi.br().y)),
        Point2f(static_cast<float>(result.pin_roi.x), static_cast<float>(result.pin_roi.br().y))
    };
    vector<Point2f> original_corners;
    transform(corners, original_corners, inverse);
    for (const Point2f& point : original_corners) {
        if (point.x < 0 || point.y < 0 || point.x >= image.cols || point.y >= image.rows) return result;
        result.outline.push_back(Point(cvRound(point.x), cvRound(point.y)));
    }
    result.source_bounds = boundingRect(result.outline);
    result.found = true;
    result.numbering_ambiguous = false;
    return result;
}

// 최종 색상 영상이나 사용자 대비에서도 끝 핀 번호의 기준을 다시 확인한다.
PinInspection inspect_located_pins(const ChipLocation& location, int contrast, bool right_side) {
    PinInspection result = inspect_pin_roi(location.pin_image, contrast, right_side);
    bool end_missing = find(result.missing_positions.begin(), result.missing_positions.end(), 1) != result.missing_positions.end()
        || find(result.missing_positions.begin(), result.missing_positions.end(), PINS_PER_SIDE) != result.missing_positions.end();
    if (result.valid && end_missing && !location.end_alignment_confirmed) {
        result.valid = false;
        result.numbering_ambiguous = true;
        result.missing_positions.clear();
        result.missing_pin_numbers.clear();
        result.marked_image = location.pin_image.clone();
        result.message = "핀 번호 확인 불가: 몸통 양끝이 불명확합니다. 제품 방향·조명을 확인해 주세요.";
    }
    return result;
}

// 4. 한 프레임의 위치·핀 검사 결과를 묶어 돌려준다.
LiveInspection inspect_live_frame(const Mat& frame, int camera_index, const string& expected, int contrast_value, const SearchRange* custom_range) {
    LiveInspection result;
    result.original = frame.clone();
    result.marked_image = frame.clone();
    result.camera_index = camera_index;
    result.expected = expected;
    result.contrast_value = contrast_value;
    result.captured_at = capture_time();
    result.search_range = custom_range ? *custom_range : default_search_range(camera_index == RIGHT_CAMERA_ROLE);
    if (frame.empty()) { result.status = "프레임 읽기 실패"; return result; }
    // 설치 좌표와 핀 크기를 그대로 쓰므로 해상도를 임의로 늘이거나 줄이지 않는다.
    if (frame.size() != Size(640, 480)) { result.status = "해상도 불일치"; return result; }
    if (camera_index != LEFT_CAMERA_ROLE && camera_index != RIGHT_CAMERA_ROLE) {
        result.status = "측면 카메라 설정 불일치";
        return result;
    }
    result.location = find_chip_location(frame, camera_index == RIGHT_CAMERA_ROLE, &result.search_range);
    if (!result.location.found) {
        result.status = result.location.numbering_ambiguous ? "핀 번호 확인 불가" : "위치 찾기 실패";
        result.pins.message = result.location.numbering_ambiguous ? "몸통 양끝과 핀 자리의 대응이 불명확합니다. 제품 방향·조명을 확인해 주세요." : "핀 줄 위치를 확인하지 못했습니다.";
        return result;
    }
    polylines(result.marked_image, result.location.outline, true, Scalar(255, 0, 0), 1);
    result.pins = inspect_located_pins(result.location, contrast_value, camera_index == RIGHT_CAMERA_ROLE);
    if (!result.pins.valid) result.status = result.pins.numbering_ambiguous ? "핀 번호 확인 불가" : "검사 불가";
    else result.status = result.pins.missing_positions.empty() ? "정상 후보" : "누락 의심";
    return result;
}
