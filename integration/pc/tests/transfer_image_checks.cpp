// 저장 사진과 합성 고해상도 영상만 사용한다. 카메라/COM/API를 열지 않는다.
#include "automatic/transfer_images.h"
#include "automatic/camera_modes.h"
#include "automatic/submission.h"
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
static int checks=0;
static void check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);++checks;}
template<class F>static void rejected(F action){bool failed=false;try{action();}catch(const std::exception&){failed=true;}check(failed,"Invalid input accepted");}
static void ratio(const cv::Mat& image){check(!image.empty()&&image.type()==CV_8UC3&&image.cols*3==image.rows*4,"Output is not 4:3 BGR");}
static int colored(const cv::Mat& image,bool red){
    cv::Mat mask;cv::inRange(image,red?cv::Scalar(0,0,180):cv::Scalar(0,180,0),red?cv::Scalar(90,90,255):cv::Scalar(90,255,90),mask);return cv::countNonZero(mask);
}
int wmain(int argc,wchar_t** argv){
    try{
        if(argc<3||argc>4)throw std::runtime_error("Usage: transfer_image_checks.exe workspace NEW_output_folder [saved_dataset_root]");
        const fs::path root=argv[1],out=argv[2];check(!fs::exists(out),"Output already exists");fs::create_directories(out);
        constexpr int mjpg=COMMON_CAPTURE_FOURCC,yuy2=('Y'|('U'<<8)|('Y'<<16)|('2'<<24));
        const std::vector<CaptureMode> modes={{3264,2448,mjpg,15},{2592,1944,mjpg,30},{1920,1200,mjpg,90},
            {1600,1200,yuy2,5},{1600,1200,mjpg,90},{640,480,mjpg,30}};
        const auto selected=common_capture_mode(modes);
        check(selected.width==1600&&selected.height==1200&&selected.fps==30&&selected.fourcc==mjpg,"Common mode incorrectly uses per-device maximum/FPS");
        check(highest_four_three(modes).width==3264,"Capability report maximum incorrect");
        rejected([&]{common_capture_mode({{1920,1080,mjpg,30},{1600,1200,yuy2,5}});});
        rejected([&]{common_capture_mode({});});
        // Logical LEFT gets its approved 4:3 mode even when USB indices change.
        const std::vector<CaptureMode> roleModes={{2592,1944,mjpg,30},{1600,1200,mjpg,30},
            {1280,960,mjpg,30},{1280,720,mjpg,30},{640,480,mjpg,30}};
        for(int role:{0,1,2}){
            const auto mode=capture_mode_for_role(roleModes,role);
            check(mode.width==(role==1?1280:1600)&&mode.height==(role==1?960:1200),"Only LEFT may change resolution");
            check(mode.width*3==mode.height*4&&mode.fourcc==mjpg&&mode.fps==30,"Capture ratio/format/FPS changed");
        }
        check(capture_mode_for_role({{2592,1944,mjpg,30},{1280,960,mjpg,30}},1).width==1280,
            "QHD LEFT still requires unsupported1600x1200 instead of1280x960");
        rejected([&]{capture_mode_for_role({{1600,1200,mjpg,30},{1280,960,yuy2,5}},1);});
        rejected([&]{capture_mode_for_role({{1280,720,mjpg,30}},1);});
        rejected([&]{capture_mode_for_role({{1280,960,mjpg,30}},0);});
        rejected([&]{capture_mode_for_role({{1280,960,mjpg,30}},2);});
        rejected([&]{capture_mode_for_role(roleModes,-1);});
        rejected([&]{capture_mode_for_role(roleModes,3);});
        cv::Mat raw(1200,1600,CV_8UC3,cv::Scalar(70,80,90));
        auto normalized=inspection_frame(raw);check(normalized.size()==cv::Size(640,480),"Analysis frame size changed");
        rejected([&]{inspection_frame(cv::Mat(1080,1920,CV_8UC3));});
        rejected([&]{inspection_frame(cv::Mat(240,320,CV_8UC3));});
        TopInspectionResult top;top.execution_status=TopExecutionStatus::Completed;top.product_type=TopProductType::MCP3008;
        top.judgment=TopJudgment::Pass;top.product_box=cv::Rect2f(280,210,80,40);
        top.detections.push_back({0,"mcp_normal",.98F,*top.product_box});
        cv::rectangle(raw,{700,525,200,100},{120,100,80},cv::FILLED);const auto untouched=raw.clone();
        auto topImage=top_transfer_image(raw,top);ratio(topImage);check(topImage.size()==raw.size(),"Common TOP output is not1600x1200");
        check(cv::norm(raw,untouched,cv::NORM_INF)==0,"TOP altered original evidence");
        check(top.product_type==TopProductType::MCP3008&&top.judgment==TopJudgment::Pass,"Presentation changed TOP result");
        save_png(out/"TOP-synthetic.png",topImage);
        for(const auto box:{cv::Rect2f(0,0,30,20),cv::Rect2f(600,440,40,40),cv::Rect2f(50,40,550,400)}){
            top.product_box=box;ratio(top_transfer_image(raw,top));
        }
        top.product_box.reset();top.product_type=TopProductType::Unknown;top.judgment=TopJudgment::Hold;
        ratio(top_transfer_image(raw,top));check(!top.product_box,"Unknown product acquired guessed ROI");
        LiveInspection side;side.camera_index=LEFT_CAMERA_ROLE;side.pins.valid=true;
        side.location.found=true;side.location.pin_roi={260,220,102,47};side.location.rotation=cv::getRotationMatrix2D({320,240},0,1);
        side.pins.missing_positions={7};side.pins.missing_pin_numbers={7};
        auto sideImage=side_transfer_image(raw,side);ratio(sideImage);
        check(sideImage.size()==raw.size()&&colored(sideImage,true)>100&&colored(sideImage,false)>100,"Missing pin red/present pin green overlay absent");
        check(side.pins.missing_pin_numbers==std::vector<int>{7},"Display changed missing pin number");save_png(out/"LEFT-synthetic.png",sideImage);
        cv::Mat leftRaw;cv::resize(raw,leftRaw,{1280,960});const auto leftBefore=leftRaw.clone();
        check(inspection_frame(leftRaw).size()==cv::Size(640,480),"LEFT analysis must remain640x480");
        const auto leftImage=side_transfer_image(leftRaw,side);ratio(leftImage);
        check(leftImage.size()==cv::Size(1280,960)&&colored(leftImage,true)>100&&colored(leftImage,false)>100,
            "LEFT1280x960 lost4:3 overlay or pin colors");
        check(side.pins.missing_pin_numbers==std::vector<int>{7}&&cv::norm(leftRaw,leftBefore,cv::NORM_INF)==0,
            "LEFT resolution change altered pin results or original capture");
        save_png(out/"LEFT-1280x960.png",leftImage);
        side.camera_index=RIGHT_CAMERA_ROLE;side.pins.missing_pin_numbers={15};ratio(side_transfer_image(raw,side));
        check(pin_number(1,true)==9&&pin_number(8,true)==16,"RIGHT numbering order changed");
        side.pins.numbering_ambiguous=true;const auto ambiguous=side_transfer_image(raw,side);ratio(ambiguous);
        save_png(out/"RIGHT-ambiguous.png",ambiguous);
        check(colored(ambiguous,true)==0&&colored(ambiguous,false)==0,"Ambiguous pins shown as confirmed pass/defect");
        side.pins.numbering_ambiguous=false;
        for(const double angle:{-12.0,12.0}){side.location.rotation=cv::getRotationMatrix2D({320,240},angle,1);ratio(side_transfer_image(raw,side));}
        side.location.pin_roi={0,0,102,47};ratio(side_transfer_image(raw,side));
        side.location.found=false;ratio(side_transfer_image(raw,side));
        CycleResult cycle;cycle.work_order_id=1;cycle.inspection_id=std::string(32,'a');cycle.request_id=std::string(32,'b');cycle.execution="Completed";
        TopInspectionResult contractTop;contractTop.inspection_id=cycle.inspection_id;contractTop.execution_status=TopExecutionStatus::Completed;
        contractTop.product_type=TopProductType::MCP3008;contractTop.judgment=TopJudgment::Pass;contractTop.model_version="unchanged-model";
        contractTop.criteria_version="unchanged-criteria";contractTop.inspected_at="2026-10-23T00:00:00Z";
        contractTop.annotated_image=normalized;contractTop.transfer_image=topImage;cycle.top=contractTop;
        for(const int role:{LEFT_CAMERA_ROLE,RIGHT_CAMERA_ROLE}){
            SideResult s;s.role=role;s.execution="Completed";s.judgment="PASS";s.inspected_at=contractTop.inspected_at;
            s.inspection.original=normalized;s.inspection.marked_image=normalized;s.inspection.transfer_image=sideImage;
            cycle.sides.push_back(std::move(s));
        }
        const auto frozen=build_submission(cycle);check(frozen.images.size()==3,"PNG channel count changed");
        for(const auto& image:frozen.images){auto decoded=cv::imdecode(image.second,cv::IMREAD_COLOR);ratio(decoded);
            check(decoded.size()==raw.size(),"Upload still uses640 full-frame annotation");
            const auto& expected=image.first=="top_image"?topImage:sideImage;
            check(cv::norm(decoded,expected,cv::NORM_INF)==0,"MFC display and transmitted PNG differ");}
        auto legacy=cycle;legacy.top->transfer_image.release();for(auto& s:legacy.sides)s.inspection.transfer_image.release();
        check(build_submission(legacy).metadata==frozen.metadata,"Image change altered API metadata or judgment contract");
        auto mixedSizes=cycle;mixedSizes.sides[0].inspection.transfer_image=leftImage;
        const auto mixedFrozen=build_submission(mixedSizes);
        const auto submittedLeft=cv::imdecode(mixedFrozen.images.at("left_image"),cv::IMREAD_COLOR);
        check(submittedLeft.size()==cv::Size(1280,960)&&cv::norm(submittedLeft,leftImage,cv::NORM_INF)==0,
            "LEFT1280 display and upload PNG differ");
        check(cv::imdecode(mixedFrozen.images.at("top_image"),cv::IMREAD_COLOR).size()==cv::Size(1600,1200)&&
            cv::imdecode(mixedFrozen.images.at("right_image"),cv::IMREAD_COLOR).size()==cv::Size(1600,1200),
            "LEFT exception changed TOP/RIGHT transfer images");
        check(mixedFrozen.metadata==frozen.metadata,"LEFT exception changed work/result/API metadata");
        cv::Mat noise(1440,1920,CV_8UC3);cv::RNG random(42);random.fill(noise,cv::RNG::UNIFORM,0,256);
        auto bounded=bounded_transfer_image(noise);ratio(bounded);std::vector<uchar> encoded;cv::imencode(".png",bounded,encoded);
        check(encoded.size()<=5*1024*1024&&bounded.cols<noise.cols,"PNG limit fails or distorts aspect ratio");
        // 저장 사진으로 검사 좌표/정상·누락 결과가 표시 단계에서 바뀌지 않는지 확인한다.
        int located=0;
        const fs::path dataset=argc==4?fs::path(argv[3]):root/L"opencv"/L"MCP3008_측면데이터";
        const bool saved_fixtures=fs::is_directory(dataset);
        if(saved_fixtures)for(const auto role:{LEFT_CAMERA_ROLE,RIGHT_CAMERA_ROLE})for(const auto* category:{L"normal",L"pin_missing"}){
            const auto folder=dataset/(role==LEFT_CAMERA_ROLE?L"left":L"right")/category;
            int count=0;
            for(const auto& item:fs::directory_iterator(folder)){
                if(item.path().extension()!=L".png"||count++>=2)continue;
                auto image=load_image(item.path());if(image.size()!=cv::Size(640,480))continue;
                auto old=inspect_live_frame(image,role,"",DEFAULT_CONTRAST);
                cv::Mat high;cv::resize(image,high,{1920,1440},0,0,cv::INTER_NEAREST);
                auto analysis=inspection_frame(high);check(cv::norm(image,analysis,cv::NORM_INF)==0,"Exact3x test changes640 analysis pixels");
                auto current=inspect_live_frame(analysis,role,"",DEFAULT_CONTRAST);
                const auto before=high.clone();auto presentation=side_transfer_image(high,current);ratio(presentation);
                check(old.pins.valid==current.pins.valid&&old.pins.missing_pin_numbers==current.pins.missing_pin_numbers&&
                    old.location.numbering_ambiguous==current.location.numbering_ambiguous,"Existing pin judgement changed");
                check(cv::norm(high,before,cv::NORM_INF)==0,"Side renderer changed source image");
                if(current.location.found){++located;if(!fs::exists(out/(role==LEFT_CAMERA_ROLE?L"LEFT-file.png":L"RIGHT-file.png")))
                    save_png(out/(role==LEFT_CAMERA_ROLE?L"LEFT-file.png":L"RIGHT-file.png"),presentation);}
            }
        }
        if(saved_fixtures)check(located>0,"No real pin ROI exercised");
        else std::cout<<"SKIP saved-photo ROI checks: optional dataset not supplied; synthetic checks still ran\n";
        std::ofstream(out/"result.txt")<<"PASS "<<checks<<" common-profile/transfer-image checks; saved/synthetic frames only\n";
        std::cout<<"PASS "<<checks<<" common-profile/transfer-image checks; no cameras/COM/API\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<" after "<<checks<<std::endl;return 1;}
}
