#pragma once
#include <string>
#include <vector>

struct CaptureMode { int width=0,height=0,fourcc=0; double fps=0; };
inline constexpr int COMMON_CAPTURE_WIDTH=1600,COMMON_CAPTURE_HEIGHT=1200;
inline constexpr int LEFT_CAPTURE_WIDTH=1280,LEFT_CAPTURE_HEIGHT=960;
inline constexpr double COMMON_CAPTURE_FPS=30.0;
inline constexpr int COMMON_CAPTURE_FOURCC=('M'|('J'<<8)|('P'<<16)|('G'<<24));
struct CaptureDevice { int index=-1; std::string name; std::vector<CaptureMode> modes; std::string error; };
// 드라이버가 실제 광고한 모드만 사용한다. 16:9를 잘라 최대4:3이라고 부르지 않는다.
CaptureMode highest_four_three(const std::vector<CaptureMode>&);
// TOP/RIGHT remain 1600x1200; approved LEFT exception is 1280x960.
// Roles are TOP=0, LEFT=1, RIGHT=2, independent of USB device indices.
CaptureMode capture_mode_for_role(const std::vector<CaptureMode>&, int role);
// Preserve the existing common/TOP selector for callers without a camera role.
CaptureMode common_capture_mode(const std::vector<CaptureMode>&);
std::vector<CaptureDevice> camera_capabilities(); // 프레임/미리보기/장비 명령을 시작하지 않음.
CaptureDevice camera_capabilities(int index);
