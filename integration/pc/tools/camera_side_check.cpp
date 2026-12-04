// INT-03 standalone diagnostic. No Serial, API, MCU or equipment commands.
// Existing CameraFrames and SIDE algorithms/settings are reused unchanged.
#define NOMINMAX
#include <Windows.h>
#include "automatic/camera_frames.h"
#include <opencv2/imgproc.hpp>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
constexpr int ROUNDS = 10;
constexpr int CYCLES = 2;
constexpr int SIDE_RUNS = 3;
constexpr std::array<const char*, 3> ROLES{"TOP", "LEFT", "RIGHT"};

static double elapsed(Clock::time_point begin) {
    return std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
}

struct Sample {
    cv::Mat image;
    double wait_ms = 0;
    std::string error;
};

static int device_number(const wchar_t* argument) {
    std::size_t consumed = 0;
    const std::wstring text(argument);
    const int value = std::stoi(text, &consumed);
    if (consumed != text.size() || value < 0 || value > 64)
        throw std::runtime_error("Invalid device index (0..64)");
    return value;
}

static void write_text(const fs::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    if (!file) throw std::runtime_error("Cannot write diagnostic evidence");
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    try {
        if (argc != 7) throw std::runtime_error(
            "Usage: camera_side_check.exe NEW_output_directory LEFT.png RIGHT.png TOP_device LEFT_device RIGHT_device");
        const fs::path output = fs::absolute(fs::path(argv[1]));
        const std::array<fs::path, 2> inputs{fs::absolute(fs::path(argv[2])), fs::absolute(fs::path(argv[3]))};
        CameraSettings settings;
        settings.top_device = device_number(argv[4]);
        settings.left_device = device_number(argv[5]);
        settings.right_device = device_number(argv[6]);
        settings.top_width = 640;
        settings.top_height = 480;
        settings.backend = cv::CAP_DSHOW;
        settings.backend_name = "dshow";
        const std::array<int, 3> devices{settings.top_device, settings.left_device, settings.right_device};
        if (devices[0] == devices[1] || devices[0] == devices[2] || devices[1] == devices[2])
            throw std::runtime_error("Camera devices must be distinct");
        if (fs::exists(output)) throw std::runtime_error("Output already exists; no overwrite");
        const std::array<cv::Mat, 2> originals{load_image(inputs[0]), load_image(inputs[1])};
        for (const auto& image : originals)
            if (image.empty() || image.size() != cv::Size(640, 480))
                throw std::runtime_error("Saved SIDE inputs must decode to 640x480");
        fs::create_directories(output.parent_path());
        if (!fs::create_directory(output)) throw std::runtime_error("Cannot create fresh output directory");
        std::ofstream rows(output / "captures.csv", std::ios::binary);
        if (!rows) throw std::runtime_error("Cannot create captures.csv");
        rows << "cycle,round,role,device,width,height,fresh_call_ms,ok\n";

        cv::FileStorage json("", cv::FileStorage::WRITE | cv::FileStorage::MEMORY | cv::FileStorage::FORMAT_JSON);
        json << "test_kind" << "THREE_CAMERA_AND_SAVED_SIDE_ONLY" << "started_at" << capture_time()
             << "backend" << "dshow" << "top_device" << devices[0] << "left_device" << devices[1]
             << "right_device" << devices[2] << "rounds_per_cycle" << ROUNDS << "cycles_requested" << CYCLES
             << "sensor_synchronization_measured" << false << "fps_measured" << false
             << "side_timing_uses_saved_images_after_camera_release" << true << "camera_cycles" << "[";
        bool all_ok = true;
        int captures_ok = 0;
        for (int cycle = 1; cycle <= CYCLES; ++cycle) {
            std::cout << "CAMERA_CYCLE " << cycle << ": opening three devices" << std::endl;
            const auto begin = Clock::now();
            std::array<cv::Mat, 3> latest;
            bool cycle_ok = true;
            int count = 0;
            std::string cycle_error;
            double capture_ms = 0;
            try {
                {
                    CameraFrames cameras(settings);
                    for (int round = 1; round <= ROUNDS && cycle_ok; ++round) {
                        std::array<std::future<Sample>, 3> pending;
                        for (int role = 0; role < 3; ++role) {
                            pending[role] = std::async(std::launch::async, [&cameras, role] {
                                Sample sample;
                                const auto start = Clock::now();
                                try { sample.image = cameras.fresh(role); }
                                catch (const std::exception& error) { sample.error = error.what(); }
                                sample.wait_ms = elapsed(start);
                                return sample;
                            });
                        }
                        for (int role = 0; role < 3; ++role) {
                            const Sample sample = pending[role].get();
                            const bool ok = sample.error.empty() && !sample.image.empty()
                                && sample.image.size() == cv::Size(640, 480);
                            rows << cycle << ',' << round << ',' << ROLES[role] << ',' << devices[role]
                                 << ',' << sample.image.cols << ',' << sample.image.rows << ',' << sample.wait_ms
                                 << ',' << (ok ? 1 : 0) << '\n';
                            rows.flush();
                            if (ok) { latest[role] = sample.image; ++count; ++captures_ok; }
                            else {
                                cycle_ok = false;
                                cycle_error += std::string(ROLES[role]) + ": " +
                                    (sample.error.empty() ? "Frame size/empty mismatch" : sample.error) + "; ";
                            }
                        }
                        std::cout << "CYCLE=" << cycle << " ROUND=" << round << " OK=" << cycle_ok << std::endl;
                        if (round != ROUNDS && cycle_ok) std::this_thread::sleep_for(std::chrono::milliseconds(150));
                    }
                    capture_ms = elapsed(begin);
                    std::cout << "CAMERA_CYCLE " << cycle << ": releasing devices" << std::endl;
                } // Original CameraFrames destructor releases and joins all three workers.
            } catch (const std::exception& error) { cycle_ok = false; cycle_error += error.what(); }
            const double released_ms = elapsed(begin);
            cv::Mat contact(520, 1920, CV_8UC3, cv::Scalar(25, 25, 25));
            for (int role = 0; role < 3; ++role) {
                if (latest[role].empty()) continue;
                const std::string stem = "cycle" + std::to_string(cycle) + "_" + ROLES[role];
                if (!save_png(output / (stem + ".png"), latest[role]))
                    throw std::runtime_error("Cannot save camera frame");
                latest[role].copyTo(contact(cv::Rect(role * 640, 40, 640, 480)));
                cv::putText(contact, std::string(ROLES[role]) + " / device " + std::to_string(devices[role]),
                    cv::Point(role * 640 + 12, 28), cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(255, 255, 255), 1);
            }
            if (!save_png(output / ("cycle" + std::to_string(cycle) + "_views.png"), contact))
                throw std::runtime_error("Cannot save contact sheet");
            json << "{" << "cycle" << cycle << "ok" << cycle_ok << "fresh_captures" << count
                 << "capture_phase_ms" << capture_ms << "including_release_ms" << released_ms
                 << "release_returned" << true << "error" << cycle_error << "}";
            all_ok = all_ok && cycle_ok;
            std::cout << "CYCLE_RELEASED=" << cycle << " CAPTURES=" << count << " ERROR=" << cycle_error << std::endl;
            if (!cycle_ok) break;
        }
        rows.close();
        if (!rows) throw std::runtime_error("Cannot finish captures.csv");
        json << "]" << "fresh_captures_ok" << captures_ok << "saved_side_runs" << "[";
        for (int side = 0; side < 2; ++side) {
            const int role = side + 1;
            const SearchRange range = default_search_range(side == 1);
            for (int run = 1; run <= SIDE_RUNS; ++run) {
                std::cout << "SIDE_BEGIN=" << ROLES[role] << " RUN=" << run << std::endl;
                const auto begin = Clock::now();
                const auto result = inspect_live_frame(originals[side], role, u8"정상", DEFAULT_CONTRAST, &range);
                const double duration = elapsed(begin);
                const bool normal = result.pins.valid && !result.pins.numbering_ambiguous
                    && !result.location.numbering_ambiguous && result.pins.missing_positions.empty();
                json << "{" << "role" << ROLES[role] << "run" << run << "input_file" << inputs[side].u8string()
                     << "algorithm" << INSPECTION_VERSION << "contrast" << DEFAULT_CONTRAST
                     << "search_top" << range.top << "search_bottom" << range.bottom << "max_scale" << range.max_scale
                     << "inspect_call_ms" << duration << "status" << result.status << "normal_candidate" << normal
                     << "pins_valid" << result.pins.valid << "pin_candidates" << result.pins.candidate_count
                     << "end_alignment_confirmed" << result.location.end_alignment_confirmed
                     << "missing_pin_numbers" << result.pins.missing_pin_numbers << "}";
                all_ok = all_ok && normal;
                if (run == 1 && !save_png(output / (std::string(ROLES[role]) + "_timed_inspection.png"), result.marked_image))
                    throw std::runtime_error("Cannot save timed SIDE overlay");
                std::cout << "SIDE_END=" << ROLES[role] << " RUN=" << run << " INSPECT_MS=" << duration
                          << " NORMAL_CANDIDATE=" << normal << std::endl;
            }
        }
        const bool cameras_ok = captures_ok == ROUNDS * CYCLES * 3;
        all_ok = all_ok && cameras_ok;
        json << "]" << "camera_repeat_reopen_ok" << cameras_ok << "all_checks_ok" << all_ok
             << "finished_at" << capture_time();
        write_text(output / "result.json", json.releaseAndGetString());
        std::cout << "DIAGNOSTIC_FINISHED OK=" << all_ok << " CAMERAS=" << captures_ok << "/60" << std::endl;
        return all_ok ? 0 : 2;
    } catch (const std::exception& error) {
        std::cerr << "CAMERA_SIDE_CHECK_ERROR: " << error.what() << std::endl;
        return 2;
    }
}
