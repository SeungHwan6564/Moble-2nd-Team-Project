#pragma once
#include "../side_inspection/app.h"
#include <memory>
#include <cstdint>

// A nonblocking copy from the existing capture owner. Timestamp/sequence refer
// to camera.read(), never to a later preview refresh or inspection result.
struct CameraSample {
    cv::Mat image;
    std::uint64_t sequence = 0, received_tick_ms = 0;
    std::string error;
};
// 각 카메라를 계속 읽고 최신 프레임만 메모리에 유지한다.
class CameraFrames {
public:
    explicit CameraFrames(const CameraSettings&);
    ~CameraFrames();
    cv::Mat fresh(int role);
    CameraSample latest(int role);
private:
    struct Stream;
    std::unique_ptr<Stream> streams_[3];
};
