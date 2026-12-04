#include "camera_frames.h"
#include "camera_modes.h"
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <stdexcept>
#include <chrono>
#include <cmath>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
std::uint64_t CaptureTick() {
#ifdef _WIN32
    return GetTickCount64(); // Same monotonic clock as the Windows HMI.
#else
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
}
}

struct CameraFrames::Stream {
    std::mutex mutex; std::condition_variable changed; std::atomic<bool> stop{false};
    std::thread worker; cv::Mat latest; unsigned long long sequence = 0;
    std::uint64_t received_tick_ms = 0; std::string error;
    Stream(int device, int backend, int role) {
        worker = std::thread([=] {
            try {
                cv::VideoCapture camera;
                if(backend!=cv::CAP_DSHOW)throw std::runtime_error("Common camera profile requires DirectShow backend");
                const auto info=camera_capabilities(device);
                if(!info.error.empty())throw std::runtime_error(info.error);
                const auto selected=capture_mode_for_role(info.modes,role);
                const int captureWidth=selected.width,captureHeight=selected.height;
                if (!camera.open(device, backend)) throw std::runtime_error("Camera open failed: " + std::to_string(device));
                camera.set(cv::CAP_PROP_FOURCC,selected.fourcc);
                camera.set(cv::CAP_PROP_FRAME_WIDTH, captureWidth); camera.set(cv::CAP_PROP_FRAME_HEIGHT, captureHeight);
                camera.set(cv::CAP_PROP_FPS,selected.fps);
                bool settingsVerified=false;
                while (!stop) {
                    cv::Mat image;
                    if (!camera.read(image) || image.empty()) throw std::runtime_error("Camera frame read failed: " + std::to_string(device));
                    // 설정 성공 여부가 아닌 실제 수신 크기를 확인한다. 저해상도 강등을 숨기지 않는다.
                    if(image.cols!=captureWidth||image.rows!=captureHeight||int64_t(image.cols)*3!=int64_t(image.rows)*4)
                        throw std::runtime_error("Camera resolution mismatch: device "+std::to_string(device)+" requested "+
                            std::to_string(captureWidth)+"x"+std::to_string(captureHeight)+" received "+std::to_string(image.cols)+"x"+std::to_string(image.rows));
                    // 첫 프레임으로 드라이버 협상이 끝난 뒤 설정값을 대조한다. 실측 도착률은 별도다.
                    if(!settingsVerified){
                        const double configuredFps=camera.get(cv::CAP_PROP_FPS);
                        if(!std::isfinite(configuredFps)||std::abs(configuredFps-COMMON_CAPTURE_FPS)>.5)
                            throw std::runtime_error("Camera FPS configuration mismatch: requested 30, reported "+std::to_string(configuredFps));
                        settingsVerified=true;
                    }
                    const auto tick = CaptureTick();
                    { std::lock_guard<std::mutex> lock(mutex); latest = image.clone(); ++sequence; received_tick_ms = tick; }
                    changed.notify_all();
                }
            } catch (const std::exception& e) {
                { std::lock_guard<std::mutex> lock(mutex); error = e.what(); latest.release(); }
                changed.notify_all();
            }
        });
    }
    ~Stream() { stop = true; if (worker.joinable()) worker.join(); }
    cv::Mat fresh() {
        std::unique_lock<std::mutex> lock(mutex); const auto previous = sequence;
        if (!changed.wait_for(lock, std::chrono::seconds(3), [&] { return !error.empty() || sequence > previous; }))
            throw std::runtime_error("Timed out waiting for fresh camera frame");
        if (!error.empty()) throw std::runtime_error(error);
        return latest.clone();
    }
};
CameraFrames::CameraFrames(const CameraSettings& s) {
    if (s.top_device == s.left_device || s.top_device == s.right_device || s.left_device == s.right_device)
        throw std::runtime_error("Camera devices must be distinct");
    streams_[0] = std::make_unique<Stream>(s.top_device, s.backend, 0);
    streams_[1] = std::make_unique<Stream>(s.left_device, s.backend, 1);
    streams_[2] = std::make_unique<Stream>(s.right_device, s.backend, 2);
}
CameraFrames::~CameraFrames() = default;
cv::Mat CameraFrames::fresh(int role) {
    if (role < 0 || role > 2) throw std::runtime_error("Invalid camera role");
    return streams_[role]->fresh();
}
CameraSample CameraFrames::latest(int role) {
    if (role < 0 || role > 2) throw std::runtime_error("Invalid camera role");
    auto& stream = *streams_[role];
    std::lock_guard<std::mutex> lock(stream.mutex);
    return {stream.latest.clone(), stream.sequence, stream.received_tick_ms, stream.error};
}
