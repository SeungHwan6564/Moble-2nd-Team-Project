cmake_minimum_required(VERSION 3.20)
project(top_capture_checks LANGUAGES CXX)
set(PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(VISION_ROOT "${PROJECT_ROOT}/vision")

find_package(OpenCV REQUIRED COMPONENTS core imgcodecs highgui imgproc videoio)
add_executable(top_capture_checks top_capture_check.cpp
    "${VISION_ROOT}/camera/top_delivery.cpp"
    "${VISION_ROOT}/side_opencv/side_inspection/inspection.cpp"
    "${VISION_ROOT}/side_opencv/side_inspection/camera.cpp"
    "${VISION_ROOT}/side_opencv/side_inspection/storage.cpp"
    "${VISION_ROOT}/side_opencv/side_inspection/image_tools.cpp")
target_compile_features(top_capture_checks PRIVATE cxx_std_17)
target_compile_options(top_capture_checks PRIVATE /utf-8 /W4)
target_include_directories(top_capture_checks SYSTEM PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(top_capture_checks PRIVATE ${OpenCV_LIBS})
