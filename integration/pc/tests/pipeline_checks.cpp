#include "IntegrationPipeline.h"
#include "automatic/yolo_top_inspector.h"
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>
#include <utility>

using namespace integration;
namespace fs=std::filesystem;
static int checks=0;
static void check(bool value,const char* message){if(!value)throw std::runtime_error(message);++checks;}
int main(int argc,char** argv){
 try{
    if(argc<2)throw std::runtime_error("Repository root required");
    fs::path root=fs::u8path(argv[1]);
    Request a{1,"PC_FIXTURE","TOP",1,1},b{1,"PC_FIXTURE","SIDE_LEFT_RIGHT",1,2};
    RequestGate gate;
    check(gate.begin(a,10),"TOP lease rejected");
    check(!gate.begin(a,11),"Duplicate pending request accepted");
    auto wrong=a;wrong.passage=2;
    check(!gate.accept(wrong,12),"Wrong passage accepted");
    check(gate.accept(a,13),"Matching completion rejected");
    check(!gate.accept(a,14),"Completion accepted twice");
    check(!gate.begin(a,15),"Repeated inspection rerun");
    check(gate.begin(b,20),"SIDE lease rejected");gate.cancel();
    check(!gate.accept(b,21),"STOP did not cancel late completion");
    auto c=b;c.request=3;
    check(gate.begin(c,30,10),"Timeout setup failed");
    check(!gate.accept(c,40),"Expired completion accepted");
    auto invalid=a;invalid.session="bad\nSTART";
    check(!gate.begin(invalid,50),"Command injection accepted");
    auto reconnect=a;reconnect.connection=2;
    check(gate.begin(reconnect,60),"New connection context rejected");
    check(!gate.accept(a,61),"Previous connection completion accepted");gate.cancel();

    Options options;options.model_config=root/"integration/pc/config/yolo.yml";
    // Single-product decisions must retain raw evidence and reject real ambiguity.
    YoloTopInspector judge(options.model_config);
    const TopDetection cam{2,"camera_normal",0.975F,cv::Rect2f(224,181,118,122)};
    const TopDetection weak_mcp{0,"mcp_normal",0.472F,cv::Rect2f(0,26,51,58)};
    auto decision = [&](std::vector<TopDetection> detections) {
        TopInspectionResult result; result.detections=std::move(detections); judge.judge(result); return result;
    };
    auto qualified=decision({cam,weak_mcp});
    check(qualified.product_type==TopProductType::CameraModule && qualified.judgment==TopJudgment::Pass,
          "Weak background detection prevented qualified camera decision");
    check(qualified.detections.size()==2 && qualified.detections[1].confidence==weak_mcp.confidence,
          "Raw low-confidence evidence was discarded");
    check(qualified.reason.empty()&&qualified.defect_codes.empty(),"PASS retained stale failure data");
    auto no_detection=decision({});
    check(no_detection.judgment==TopJudgment::Hold && no_detection.product_type==TopProductType::Unknown,
          "No detections forced a product decision");
    auto weak_only=decision({weak_mcp});
    check(weak_only.judgment==TopJudgment::Hold && !weak_only.reason.empty(),"Weak candidate was forced to PASS");
    auto high_mcp=weak_mcp; high_mcp.confidence=0.90F;
    auto multiple=decision({cam,high_mcp});
    check(multiple.judgment==TopJudgment::Hold && multiple.product_type==TopProductType::Unknown,
          "Multiple qualified products were reduced to top one");
    auto two_cameras=decision({cam,cam});
    check(two_cameras.judgment==TopJudgment::Hold,"Two qualified camera detections were accepted as one product");
    auto boundary=cam; boundary.confidence=0.60F;
    check(decision({boundary}).judgment==TopJudgment::Pass,"Exact judgment threshold was excluded");
    boundary.confidence=0.599F;
    check(decision({boundary}).judgment==TopJudgment::Hold,"Below-threshold candidate was accepted");
    TopDetection lens_missing{3,"camera_lens_missing",0.90F,cam.box};
    auto lens=decision({weak_mcp,lens_missing});
    check(lens.product_type==TopProductType::CameraModule && lens.judgment==TopJudgment::Defect &&
          lens.defect_codes==std::vector<TopDefectCode>{TopDefectCode::CamLensMissing},
          "Qualified lens defect mapping changed");
    TopDetection label_missing{1,"mcp_missing",0.90F,weak_mcp.box};
    auto label=decision({label_missing});
    check(label.product_type==TopProductType::MCP3008 && label.judgment==TopJudgment::Defect &&
          label.defect_codes==std::vector<TopDefectCode>{TopDefectCode::McpLabelMissing},
          "Qualified MCP defect mapping changed");
    check(decision({high_mcp}).judgment==TopJudgment::Pass,"Qualified MCP normal mapping changed");
    options.work_order_id=1; // Local validation fixture, never an actual production job.
    options.top_file=root/"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg";
    auto fixture=root/"build/pc-fixtures";fs::create_directories(fixture);
    options.left_file=fixture/"left.png";options.right_file=fixture/"right.png";
    cv::imwrite(options.left_file.string(),cv::Mat(480,640,CV_8UC3,cv::Scalar(20,20,20)));
    cv::imwrite(options.right_file.string(),cv::Mat(480,640,CV_8UC3,cv::Scalar(20,20,20)));
    Engine camera(options);
    auto camera_result=camera.inspect(a);
    check(camera_result.completed,"Actual ONNX TOP execution failed");
    check(camera_result.product=="CAMERA_MODULE","Saved camera fixture not identified as camera");
    check(camera_result.command.find("TOP_RESULT PC_FIXTURE 1 1 CAMERA_MODULE ")==0,"Wrong TOP wire format");
    check(!camera_result.top_png.empty()&&camera_result.left_png.empty(),"Camera display ownership/side skip failed");
    check(camera_result.upload!=nullptr,"Completed camera submission missing");
    check(camera_result.upload->metadata.find("NOT_REQUIRED")!=std::string::npos,"Camera side not-required missing");
    check(camera_result.upload->metadata.find("YOLO26n-28aeacd-20261021")!=std::string::npos,"Wrong model version used");
    auto blocked=camera.inspect(b);
    check(!blocked.completed&&blocked.command=="INSPECT_ERROR PC_FIXTURE 1 2","Camera SIDE not blocked");

    options.top_file=root/"vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg";
    Engine mcp(options);
    auto top=mcp.inspect(a);
    check(top.completed&&top.product=="MCP3008","Actual ONNX MCP execution failed");
    check(!top.upload&&top.left_png.empty(),"MCP SIDE ran before MCU SIDE request");
    auto side=mcp.inspect(b);
    check(side.completed,"SIDE original algorithm did not execute");
    check(side.command=="SIDE_RESULT PC_FIXTURE 1 2 HOLD HOLD","Insufficient synthetic side evidence was not HOLD");
    check(side.upload&&!side.left_png.empty()&&!side.right_png.empty(),"Complete MCP upload/display missing");
    check(side.upload->metadata.find("\"process_context\":null")!=std::string::npos,"Existing upload schema changed");
    auto again=mcp.inspect(b);
    check(!again.completed,"Repeated SIDE execution accepted");
    mcp.reset();check(!mcp.inspect(b).completed,"SIDE without TOP accepted after cancellation");

    auto nojob=options;nojob.work_order_id=0;
    nojob.top_file=root/"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg";
    Engine preview(nojob);auto preview_result=preview.inspect(a);
    check(preview_result.completed&&!preview_result.upload&&!preview_result.storage_note.empty(),"Unset job incorrectly saved or hid stage result");
    auto broken_options=options;broken_options.top_file=fixture/"does-not-exist.png";
    Engine broken(broken_options);auto failure=broken.inspect(a);
    check(!failure.completed&&failure.command=="INSPECT_ERROR PC_FIXTURE 1 1"&&!failure.upload,"Capture failure mapped to quality HOLD");

    // 미인식도 TOP 사진과 함께 HOLD로 저장한다. 실제 ONNX + 빈 배경, 장비 미사용.
    auto unknown_options=options;unknown_options.top_file=options.left_file;
    Engine unknown(unknown_options);auto unknown_result=unknown.inspect(a);
    check(unknown_result.completed&&unknown_result.product=="UNKNOWN"&&unknown_result.top=="HOLD","Unknown background must remain quality HOLD");
    check(unknown_result.upload&&!unknown_result.top_png.empty(),"Unknown TOP image/upload was blocked");
    check(unknown_result.upload->images.size()==1&&unknown_result.upload->metadata.find("\"component_type\":\"UNKNOWN\"")!=std::string::npos,"Unknown submission must retain its code and TOP-only image");
    check(unknown_result.upload->images.at("top_image")==unknown_result.top_png,"Unknown display and upload images differ");
    auto unknown_nojob=unknown_options;unknown_nojob.work_order_id=0;
    Engine unbound_unknown(unknown_nojob);check(!unbound_unknown.inspect(a).upload,"Unknown must still require a real work ID");

    // 실제 ONNX 입력은 기존640x480을 유지하면서 고해상도 촬영/전송을 함께 검증한다.
    auto high_options=options;high_options.top_file=fixture/"camera-high.png";
    std::ifstream captured(root/"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg",std::ios::binary);
    const std::vector<unsigned char> encoded((std::istreambuf_iterator<char>(captured)),{});
    cv::Mat high;cv::resize(cv::imdecode(encoded,cv::IMREAD_COLOR),high,{1600,1200},0,0,cv::INTER_NEAREST);
    cv::imwrite(high_options.top_file.string(),high);Engine high_camera(high_options);auto high_result=high_camera.inspect(a);
    check(high_result.completed&&high_result.product=="CAMERA_MODULE"&&high_result.upload,"High resolution capture broke original classification/upload");
    const auto display=cv::imdecode(high_result.top_png,cv::IMREAD_COLOR);
    check(display.cols==1600&&display.rows==1200,"Live pipeline still displays low-resolution full frame");
    check(high_result.upload->images.at("top_image")==high_result.top_png,"MFC displayed PNG and HTTP upload PNG differ");
    Reply mixed;mixed.top="DEFECT";mixed.left="HOLD";mixed.right="PASS";
    check(!mixed.finalization_pending(),"Existing feature DEFECT-first upload policy regressed");

    // Original client -> original ASP.NET validation endpoint. No storage write.
    if(argc>2){
      std::wstring url;for(char ch:std::string(argv[2]))url.push_back(wchar_t(ch));
      const bool store=argc>3&&std::string(argv[3])=="--store-local";
      if(store)check(std::string(argv[2]).find("http://127.0.0.1:")==0,"Storage fixture must only use isolated loopback API");
      std::ofstream receipts(fixture/"receipts.txt");
      for(const auto& result:{camera_result,side,unknown_result,high_result}){
        const auto receipt=store?persist_upload(*result.upload,fixture/"outbox",url,false):send_upload(*result.upload,url,true);
        check(store?(receipt.saved&&!receipt.validated):(receipt.validated&&!receipt.saved),"Actual C++ multipart/API validation/storage failed");
        if(store){
            const auto duplicate=send_upload(*result.upload,url,false);
            check(duplicate.saved&&duplicate.passage_id==receipt.passage_id,"Native byte-identical resend created another passage");
            receipts<<result.product<<" "<<receipt.passage_id<<" "<<result.upload->inspection_id<<"\n";
        }
      }
    }
    std::cout<<"PASS "<<checks<<" PC pipeline checks; actual ONNX/synthetic SIDE/lease and optional HTTP; no COM or physical actuation\n";
    std::cout<<"CAMERA "<<camera_result.command<<"\nMCP "<<top.command<<"\nSIDE "<<side.command<<"\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<" after "<<checks<<" checks\n";return 1;}
}
