#define NOMINMAX
#include <Windows.h>
#include <objbase.h>
#include "submission.h"
#include <opencv2/imgcodecs.hpp>
#include <sstream>
#include <iomanip>
#include <set>
#include <stdexcept>

std::string new_uuid() {
    GUID id; if (FAILED(CoCreateGuid(&id))) throw std::runtime_error("UUID generation failed");
    wchar_t buffer[40]; StringFromGUID2(id,buffer,40);
    std::string out;
    for (wchar_t c : std::wstring(buffer)) if (c != L'{' && c != L'}' && c != L'-')
        out += char(c >= L'A' && c <= L'F' ? c + 32 : c);
    return out;
}
bool is_uuid32(const std::string& s) { return s.size()==32 && s.find_first_not_of("0123456789abcdef")==std::string::npos; }
static void require(bool ok,const char* why) { if(!ok)throw std::runtime_error(why); }
static std::string quote(const std::string& s) {
    std::ostringstream o; o << '"';
    for(unsigned char c:s) {
        if(c=='"'||c=='\\')o << '\\' << char(c);
        else if(c<32)o << "\\u" << std::hex << std::setw(4) << std::setfill('0') << int(c) << std::dec;
        else o << char(c);
    }
    o << '"'; return o.str();
}
static bool timestamp(const std::string& s) {
    return s.size()>=20 && s[10]=='T' && (s.back()=='Z' || (s.size()>=25 && (s[s.size()-6]=='+' || s[s.size()-6]=='-') && s[s.size()-3]==':'));
}
FrozenSubmission build_submission(const CycleResult& r) {
    const int work = r.work_order_id;
    require(work>0,"work_order_id must be supplied by production/server operator");
    require(is_uuid32(r.inspection_id)&&is_uuid32(r.request_id),"Both IDs must be lowercase UUID32");
    require(r.execution=="Completed" && r.top.has_value(),"Incomplete/error inspection must remain local");
    const auto& t=*r.top;
    require(t.execution_status==TopExecutionStatus::Completed && t.judgment.has_value(),"TOP incomplete");
    require(t.inspection_id==r.inspection_id,"TOP ID mismatch");
    require(t.product_type==TopProductType::MCP3008 || t.product_type==TopProductType::CameraModule ||
        (t.product_type==TopProductType::Unknown && *t.judgment==TopJudgment::Hold),"Unknown product must be HOLD");
    require(!t.model_version.empty(),"Model version required");
    FrozenSubmission out; out.inspection_id=r.inspection_id;out.request_id=r.request_id;
    std::ostringstream j;
    j << "{\"contract_version\":\"inspection-upload-v1\",\"work_order_id\":" << work
      << ",\"top_model_version\":" << quote(t.model_version) << ",\"bundle\":{\"schema_version\":2,\"inspection_id\":"
      << quote(r.inspection_id) << ",\"request_id\":" << quote(r.request_id)
      << ",\"component_type\":" << quote(t.product_type==TopProductType::Unknown?"UNKNOWN":t.product_type==TopProductType::MCP3008?"MCP3008":"CAMERA_MODULE")
      << ",\"process_context\":null,\"cameras\":[";
    auto channel=[&](const std::string& position,const std::string& field,const std::string& status,
        const std::string& criteria,const std::string& time,const std::string& reason,
        const std::vector<std::pair<std::string,int>>& defects,const cv::Mat& image) {
        require(status=="PASS"||status=="DEFECT"||status=="HOLD"||status=="NOT_REQUIRED","Invalid camera status");
        if(status=="NOT_REQUIRED") {
            require(defects.empty() && image.empty(),"NOT_REQUIRED must not attach image/defects");
            j << "{\"position\":" << quote(position) << ",\"status\":\"NOT_REQUIRED\",\"criteria_version\":null,\"inspected_at\":null,\"image_path\":null,\"reason\":null,\"defects\":[]}";
            return;
        }
        require(!criteria.empty() && timestamp(time),"Criteria/versioned timezone-aware completion time required");
        require(status!="HOLD" || !reason.empty(),"HOLD reason required");
        require(status=="DEFECT" ? !defects.empty() : defects.empty(),"Defect details/status mismatch");
        require(!image.empty() && image.type()==CV_8UC3 && image.cols<=8192 && image.rows<=8192
            && int64_t(image.cols)*image.rows<=20000000,"Invalid annotated PNG dimensions/type");
        auto& png=out.images[field];require(cv::imencode(".png",image,png),"PNG encoding failed");
        require(!png.empty()&&png.size()<=5*1024*1024,"PNG exceeds 5MiB");
        j << "{\"position\":" << quote(position) << ",\"status\":" << quote(status) << ",\"criteria_version\":" << quote(criteria)
          << ",\"inspected_at\":" << quote(time) << ",\"image_path\":null,\"reason\":" << (reason.empty()?"null":quote(reason)) << ",\"defects\":[";
        for(size_t i=0;i<defects.size();++i) {
            if(i)j << ',';
            j << "{\"defect_type\":" << quote(defects[i].first) << ",\"pin_number\":";
            if(defects[i].second)j << defects[i].second;else j << "null";
            j << '}';
        }
        j << "]}";
    };
    std::vector<std::pair<std::string,int>> defects;
    for(auto d:t.defect_codes) {
        require((t.product_type==TopProductType::MCP3008 && d==TopDefectCode::McpLabelMissing)
            || (t.product_type==TopProductType::CameraModule && d==TopDefectCode::CamLensMissing),"Wrong TOP defect for product");
        require(defects.empty(),"Duplicate TOP defect");
        defects.emplace_back(d==TopDefectCode::McpLabelMissing?"MCP_LABEL_MISSING":"CAM_LENS_MISSING",0);
    }
    channel("TOP","top_image",*t.judgment==TopJudgment::Pass?"PASS":*t.judgment==TopJudgment::Defect?"DEFECT":"HOLD",
        t.criteria_version,t.inspected_at,t.reason,defects,t.transfer_image.empty()?t.annotated_image:t.transfer_image);
    if(t.product_type!=TopProductType::MCP3008)require(r.sides.empty(),"TOP-only product must not contain side inspections");
    else require(r.sides.size()==2,"Both MCP sides must be complete");
    for(int role:{LEFT_CAMERA_ROLE,RIGHT_CAMERA_ROLE}) {
        j << ',';
        std::string position=role==1?"LEFT":"RIGHT", field=role==1?"left_image":"right_image";
        if(t.product_type!=TopProductType::MCP3008){channel(position,field,"NOT_REQUIRED","","","",{},{});continue;}
        const SideResult* s=nullptr;
        for(const auto& candidate:r.sides)if(candidate.role==role){require(!s,"Duplicate side role");s=&candidate;}
        require(s&&s->execution=="Completed","Required side incomplete");defects.clear();std::set<int> seen;
        if(s->judgment=="DEFECT")for(int pin:s->inspection.pins.missing_pin_numbers) {
            require(pin>=(role==1?1:9)&&pin<=(role==1?8:16)&&seen.insert(pin).second,"Invalid or duplicate side pin number");
            defects.emplace_back("MCP_PIN_MISSING",pin);
        }
        require(s->judgment!="PASS" || s->inspection.pins.missing_pin_numbers.empty(),"PASS side has missing pins");
        const auto& image=s->inspection.marked_image;
        require(!s->inspection.original.empty() && image.size()==s->inspection.original.size(),"Side annotation must preserve original size");
        channel(position,field,s->judgment,INSPECTION_VERSION,s->inspected_at,s->reason,defects,
            s->inspection.transfer_image.empty()?image:s->inspection.transfer_image);
    }
    j << "]}}";out.metadata=j.str();require(out.metadata.size()<=32*1024,"metadata exceeds 32KiB");
    // 전용 multipart builder가 boundary와 헤더/본문을 함께 만든다.
    do { out.boundary="inspection_"+new_uuid(); } while(out.metadata.find(out.boundary)!=std::string::npos);
    out.body="--"+out.boundary+"\r\nContent-Disposition: form-data; name=\"metadata\"\r\nContent-Type: application/json; charset=utf-8\r\n\r\n"+out.metadata+"\r\n";
    for(const auto& image:out.images) {
        const std::string bytes(reinterpret_cast<const char*>(image.second.data()),image.second.size());
        require(bytes.find(out.boundary)==std::string::npos,"Multipart boundary collision");
        out.body+="--"+out.boundary+"\r\nContent-Disposition: form-data; name=\""+image.first+"\"; filename=\""+image.first+".png\"\r\nContent-Type: image/png\r\n\r\n";
        out.body+=bytes;out.body+="\r\n";
    }
    out.body+="--"+out.boundary+"--\r\n";require(out.body.size()<=16*1024*1024,"Multipart exceeds 16MiB");
    return out;
}
