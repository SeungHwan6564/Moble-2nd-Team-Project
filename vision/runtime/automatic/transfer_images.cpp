#include "transfer_images.h"
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
void require_source(const cv::Mat& image){
    if(image.empty()||image.type()!=CV_8UC3||image.cols<640||image.rows<480||int64_t(image.cols)*3!=int64_t(image.rows)*4)
        throw std::runtime_error("Expected real 4:3 BGR capture, at least 640x480");
}
struct View {cv::Mat image;cv::Rect region;double scale=1;};
View view(const cv::Mat& image,cv::Point2d center,double requestedWidth){
    // 최소 정수4:3 단위로 ROI를 만들고 경계에서는 이동한다. 큰 ROI는 바깥을 여백 처리한다.
    const int units=std::max(1,static_cast<int>(std::ceil(requestedWidth/4.0)));
    const int width=units*4,height=units*3;
    int x=cvRound(center.x-width/2.0),y=cvRound(center.y-height/2.0);
    if(width<=image.cols)x=std::clamp(x,0,image.cols-width);
    if(height<=image.rows)y=std::clamp(y,0,image.rows-height);
    cv::Mat crop(height,width,CV_8UC3,cv::Scalar(24,28,32));
    const auto intersection=cv::Rect(x,y,width,height)&cv::Rect(0,0,image.cols,image.rows);
    if(!intersection.empty())image(intersection).copyTo(crop(cv::Rect(intersection.x-x,intersection.y-y,intersection.width,intersection.height)));
    const int outputUnits=std::min(image.cols/4,1290); // 20MP/8192 기존 API 제한 안의 정확한4:3.
    View result;result.region={x,y,width,height};result.scale=double(outputUnits*4)/width;
    cv::resize(crop,result.image,{outputUnits*4,outputUnits*3},0,0,
        result.scale<1?cv::INTER_AREA:cv::INTER_CUBIC);return result;
}
cv::Point point(const View& v,double x,double y){return {cvRound((x-v.region.x)*v.scale),cvRound((y-v.region.y)*v.scale)};}
void heading(cv::Mat& image,const std::string& text){
    const double scale=std::max(.6,image.cols/900.0);const int thickness=std::max(1,cvRound(scale*1.8));
    int baseline=0;const auto size=cv::getTextSize(text,cv::FONT_HERSHEY_SIMPLEX,scale,thickness,&baseline);
    const int margin=std::max(8,image.cols/80);cv::rectangle(image,{0,0},
        {std::min(image.cols,margin*2+size.width),margin*2+size.height+baseline},cv::Scalar(24,28,32),cv::FILLED);
    cv::putText(image,text,{margin,margin+size.height},cv::FONT_HERSHEY_SIMPLEX,scale,{245,245,245},thickness,cv::LINE_AA);
}
}
cv::Mat inspection_frame(const cv::Mat& image){
    require_source(image);if(image.size()==cv::Size(640,480))return image.clone();cv::Mat out;
    cv::resize(image,out,{640,480},0,0,cv::INTER_AREA);return out;
}
cv::Mat bounded_transfer_image(const cv::Mat& image){
    if(image.empty()||image.type()!=CV_8UC3||int64_t(image.cols)*3!=int64_t(image.rows)*4)
        throw std::runtime_error("Transfer image must be 4:3 BGR");
    cv::Mat out=image;int units=std::min({image.cols/4,1290});
    for(;;){
        if(out.cols!=units*4)cv::resize(image,out,{units*4,units*3},0,0,cv::INTER_AREA);
        std::vector<uchar> png;if(!cv::imencode(".png",out,png))throw std::runtime_error("Transfer PNG encoding failed");
        if(png.size()<=5*1024*1024)return out;
        if(units<=160)throw std::runtime_error("Transfer PNG exceeds API limit even at 640x480");
        units=std::max(160,units*4/5);
    }
}
cv::Mat top_transfer_image(const cv::Mat& source,const TopInspectionResult& result){
    require_source(source);const double scale=source.cols/640.0;
    View v;
    if(result.product_box&&result.product_box->width>0&&result.product_box->height>0){
        const auto b=*result.product_box;
        v=view(source,{(b.x+b.width/2)*scale,(b.y+b.height/2)*scale},
            std::max(b.width*1.5,b.height*1.5*4/3)*scale);
    }else v=view(source,{source.cols/2.0,source.rows/2.0},source.cols);
    for(const auto& d:result.detections){
        const auto a=point(v,d.box.x*scale,d.box.y*scale);
        const auto b=point(v,(d.box.x+d.box.width)*scale,(d.box.y+d.box.height)*scale);
        cv::rectangle(v.image,a,b,{0,220,255},std::max(1,v.image.cols/500),cv::LINE_AA);
    }
    const char* text=!result.judgment?"ERROR":*result.judgment==TopJudgment::Pass?"PASS":
        *result.judgment==TopJudgment::Defect?"DEFECT":"HOLD";
    heading(v.image,std::string("TOP | ")+text);return bounded_transfer_image(v.image);
}
cv::Mat side_transfer_image(const cv::Mat& source,const LiveInspection& result){
    require_source(source);const auto& loc=result.location;const double scale=source.cols/640.0;
    const bool right=result.camera_index==RIGHT_CAMERA_ROLE;
    if(!loc.found||loc.pin_roi.empty()||loc.rotation.empty()){
        auto fallback=source.clone();heading(fallback,std::string(right?"RIGHT":"LEFT")+" | HOLD - ROI unavailable");
        return bounded_transfer_image(fallback);
    }
    cv::Mat rotation;loc.rotation.convertTo(rotation,CV_64F);
    rotation.at<double>(0,2)*=scale;rotation.at<double>(1,2)*=scale;
    cv::Mat straight;cv::warpAffine(source,straight,rotation,source.size(),cv::INTER_LINEAR,cv::BORDER_CONSTANT,{24,28,32});
    const auto roi=loc.pin_roi;
    // 핀줄보다 위쪽 몸통을 포함한다. 예시처럼 칩·8핀·번호와 실제 주변 배경을 함께 표시한다.
    auto v=view(straight,{(roi.x+roi.width/2.0)*scale,(roi.y+roi.height*.30)*scale},
        std::max(roi.width*1.7,roi.height*2.0*4/3)*scale);
    const bool numbered=result.pins.valid&&!result.pins.numbering_ambiguous&&!loc.numbering_ambiguous;
    for(int slot=1;slot<=PINS_PER_SIDE;++slot){
        const int center=FIRST_PIN_CENTER+PIN_PITCH*(slot-1);
        const bool missing=std::find(result.pins.missing_positions.begin(),result.pins.missing_positions.end(),slot)!=result.pins.missing_positions.end();
        const cv::Scalar color=!numbered?cv::Scalar(0,165,255):missing?cv::Scalar(0,0,255):cv::Scalar(0,230,0);
        auto a=point(v,(roi.x+(center-4.0)/PIN_IMAGE_WIDTH*roi.width)*scale,(roi.y+14.0/47*roi.height)*scale);
        auto b=point(v,(roi.x+(center+5.0)/PIN_IMAGE_WIDTH*roi.width)*scale,(roi.y+40.0/47*roi.height)*scale);
        cv::rectangle(v.image,a,b,color,std::max(1,v.image.cols/450),cv::LINE_AA);
        const auto label=numbered?std::to_string(pin_number(slot,right)):std::string("?");
        // 두 자리 번호9~16도 붙어 보이지 않게 실제 핀 간격과 두 자리 글자 폭으로 제한한다.
        int baseline=0;const auto reference=cv::getTextSize("16",cv::FONT_HERSHEY_SIMPLEX,1,1,&baseline);
        const double pitch=roi.width*double(PIN_PITCH)/PIN_IMAGE_WIDTH*scale*v.scale;
        const double font=std::max(.45,std::min(v.image.cols/650.0,pitch*.70/reference.width));
        const int weight=std::max(1,cvRound(font*1.4));const auto size=cv::getTextSize(label,cv::FONT_HERSHEY_SIMPLEX,font,weight,&baseline);
        cv::putText(v.image,label,{(a.x+b.x-size.width)/2,a.y-std::max(5,v.image.rows/60)},
            cv::FONT_HERSHEY_SIMPLEX,font,color,weight,cv::LINE_AA);
    }
    heading(v.image,std::string(right?"RIGHT":"LEFT")+" | "+(!numbered?"HOLD":result.pins.missing_positions.empty()?"PASS":"DEFECT"));
    return bounded_transfer_image(v.image);
}
