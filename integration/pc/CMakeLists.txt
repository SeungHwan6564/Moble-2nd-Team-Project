cmake_minimum_required(VERSION 3.20)
project(pc_integration LANGUAGES CXX)
find_package(OpenCV REQUIRED COMPONENTS core imgcodecs highgui imgproc videoio dnn)
get_filename_component(ROOT "../.." ABSOLUTE)
set(VISION "${ROOT}/vision/runtime")
add_library(pc_integration STATIC
    src/IntegrationPipeline.cpp
    src/UploadOutbox.cpp
    ${VISION}/automatic/yolo_top_inspector.cpp
    ${VISION}/automatic/payload.cpp
    ${VISION}/automatic/submission.cpp
    ${VISION}/automatic/outbox.cpp
    ${VISION}/automatic/http_result_client.cpp
    ${VISION}/automatic/camera_frames.cpp
    ${VISION}/automatic/camera_modes.cpp
    ${VISION}/automatic/transfer_images.cpp
    ${VISION}/side_inspection/inspection.cpp
    ${VISION}/side_inspection/image_tools.cpp
    ${VISION}/side_inspection/storage.cpp)
target_compile_features(pc_integration PUBLIC cxx_std_17)
target_include_directories(pc_integration PUBLIC include PRIVATE ${VISION})
target_include_directories(pc_integration SYSTEM PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(pc_integration PUBLIC ${OpenCV_LIBS} winhttp ole32 bcrypt)
target_compile_options(pc_integration PRIVATE /utf-8 /W4)
add_executable(pipeline_checks tests/pipeline_checks.cpp)
add_executable(transfer_image_checks tests/transfer_image_checks.cpp)
add_executable(outbox_move_checks tests/outbox_move_checks.cpp)
target_include_directories(outbox_move_checks PRIVATE ${VISION} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(outbox_move_checks PRIVATE pc_integration)
target_compile_options(outbox_move_checks PRIVATE /utf-8 /W4)
target_include_directories(transfer_image_checks PRIVATE ${VISION} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(transfer_image_checks PRIVATE pc_integration)
target_compile_options(transfer_image_checks PRIVATE /utf-8 /W4)
target_include_directories(pipeline_checks PRIVATE ${VISION} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(pipeline_checks PRIVATE pc_integration)
target_compile_options(pipeline_checks PRIVATE /utf-8 /W4)
add_executable(top_image_check tools/top_image_check.cpp)
target_include_directories(top_image_check PRIVATE ${VISION} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(top_image_check PRIVATE pc_integration)
target_compile_options(top_image_check PRIVATE /utf-8 /W4)
add_executable(camera_side_check tools/camera_side_check.cpp)
add_executable(camera_resolution_report tools/camera_resolution_report.cpp)
target_include_directories(camera_resolution_report PRIVATE ${VISION} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(camera_resolution_report PRIVATE pc_integration)
target_compile_options(camera_resolution_report PRIVATE /utf-8 /W4)
target_include_directories(camera_side_check PRIVATE ${VISION} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(camera_side_check PRIVATE pc_integration)
target_compile_options(camera_side_check PRIVATE /utf-8 /W4)
if(TARGET opencv_world)
 add_custom_command(TARGET pipeline_checks POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:opencv_world>" "$<TARGET_FILE_DIR:pipeline_checks>")
 add_custom_command(TARGET top_image_check POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:opencv_world>" "$<TARGET_FILE_DIR:top_image_check>")
 add_custom_command(TARGET camera_side_check POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:opencv_world>" "$<TARGET_FILE_DIR:camera_side_check>")
endif()
enable_testing()
add_test(NAME pc_pipeline COMMAND pipeline_checks "${ROOT}")
