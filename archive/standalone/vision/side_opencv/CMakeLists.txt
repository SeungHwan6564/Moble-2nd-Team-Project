cmake_minimum_required(VERSION 3.20)
project(ic_side_inspection LANGUAGES CXX)

# OpenCV SDK는 별도로 설치하고 구성 시 -DOpenCV_DIR=실제경로 를 전달한다.
find_package(OpenCV REQUIRED COMPONENTS core imgcodecs highgui imgproc videoio)

# 검사 실행 파일을 만들고 C++17 표준을 사용한다.
add_executable(inspect_images
    inspect_images.cpp
    side_inspection/app.h
    side_inspection/inspection.cpp
    side_inspection/camera.cpp
    side_inspection/storage.cpp
    side_inspection/image_tools.cpp
    ../camera/top_capture.h
    ../camera/top_camera.cpp
    ../camera/top_delivery.cpp
)
# Visual Studio에서 폴더별로 소스를 찾아볼 수 있게 정리한다.
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/.." FILES
    inspect_images.cpp side_inspection/app.h side_inspection/inspection.cpp
    side_inspection/camera.cpp side_inspection/storage.cpp side_inspection/image_tools.cpp
    ../camera/top_capture.h ../camera/top_camera.cpp ../camera/top_delivery.cpp
)
target_compile_features(inspect_images PRIVATE cxx_std_17)
set_target_properties(inspect_images PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    CXX_EXTENSIONS OFF
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
# Visual Studio에서 실제 실행할 시작 프로젝트를 지정한다.
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT inspect_images)
target_include_directories(inspect_images SYSTEM PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(inspect_images PRIVATE ${OpenCV_LIBS})

# 한글 소스 파일을 UTF-8로 읽고 컴파일 경고 수준을 설정한다.
if(MSVC)
    target_compile_options(inspect_images PRIVATE /utf-8 /W4)
endif()

# 빌드 구성에 맞는 OpenCV DLL을 실행 파일 옆에 복사한다.
# 시스템 전체의 PATH를 바꾸지 않아도 프로그램이 라이브러리를 찾도록 한다.
if(WIN32 AND TARGET opencv_world)
    add_custom_command(TARGET inspect_images POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:opencv_world>"
            "$<TARGET_FILE_DIR:inspect_images>"
        VERBATIM
    )
endif()
