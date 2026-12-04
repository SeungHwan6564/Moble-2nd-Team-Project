// 지원 형식 목록만 조회한다. 프레임 수집·Serial·API·설비 동작을 시작하지 않는다.
#include "automatic/camera_modes.h"
#include <opencv2/core.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
int wmain(int argc,wchar_t** argv){
    try{
        if(argc!=2)throw std::runtime_error("Usage: camera_resolution_report.exe NEW_report.json");
        const std::filesystem::path output=argv[1];if(std::filesystem::exists(output))throw std::runtime_error("Report already exists");
        const auto devices=camera_capabilities();
        cv::FileStorage json("",cv::FileStorage::WRITE|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
        json<<"frame_capture_started"<<false<<"devices"<<"[";
        for(const auto& device:devices){
            json<<"{"<<"device_index"<<device.index<<"name"<<device.name<<"error"<<device.error<<"modes"<<"[";
            for(const auto& mode:device.modes)json<<"{"<<"width"<<mode.width<<"height"<<mode.height<<"fps"<<mode.fps
                <<"fourcc"<<mode.fourcc<<"four_three"<<(int64_t(mode.width)*3==int64_t(mode.height)*4)<<"}";
            json<<"]";
            try{const auto max=highest_four_three(device.modes);json<<"maximum_four_three"<<"{"<<"width"<<max.width<<"height"<<max.height<<"fps"<<max.fps<<"}";}
            catch(const std::exception& e){json<<"selection_error"<<e.what();}
            json<<"}";
        }
        json<<"]";const auto text=json.releaseAndGetString();std::ofstream file(output,std::ios::binary);file<<text;
        file.close();if(!file)throw std::runtime_error("Cannot write camera capability report");std::cout<<text<<std::endl;return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
