#define NOMINMAX
#include "IntegrationPipeline.h"
#include "UploadRecovery.h"
#include "automatic/outbox.h"
#include "automatic/http_result_client.h"
#include <fstream>
#include <algorithm>
namespace integration {
UploadReceipt send_upload(const Upload& r,const std::wstring& url,bool validate_only){
    HttpOptions options;options.url=url;options.allow_http=true;options.validation_only=validate_only;options.timeout_ms=3000;
    FrozenSubmission f;f.inspection_id=r.inspection_id;f.request_id=r.request_id;f.metadata=r.metadata;f.boundary=r.boundary;f.body=r.body;
    auto result=HttpResultClient(options).send(f);
    return {result.saved,result.validated,result.retryable,result.reason,result.passage_id};
}
UploadReceipt persist_upload(const Upload& r,const std::filesystem::path& path,const std::wstring& url,bool validate_only){
    try{
        FrozenSubmission f;f.inspection_id=r.inspection_id;f.request_id=r.request_id;f.metadata=r.metadata;
        f.boundary=r.boundary;f.body=r.body;f.images=r.images;
        Outbox box(path);
        const auto prior=path/"pending"/r.request_id;
        if(std::filesystem::exists(prior)&&!std::filesystem::exists(prior/"upload_retry.txt"))
            throw std::runtime_error("Legacy pending destination unknown; operator review required");
        auto entry=box.store(f);
        retry::State retryState{url,validate_only,0,0};
        if(std::filesystem::exists(entry/"upload_retry.txt")){
            retryState=retry::load(entry);
            if(retryState.url!=url||retryState.validate!=validate_only)throw std::runtime_error("Immutable upload destination conflict");
        }else retry::save(entry,retryState);
        // Existing API process_context is not a container for invented MCU keys.
        // Preserve the cross-system identity beside the unchanged frozen request.
        cv::FileStorage audit("",cv::FileStorage::WRITE|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
        audit<<"work_order_id"<<r.work_order_id<<"inspection_id"<<r.inspection_id<<"upload_request_id"<<r.request_id
            <<"mcu_connection"<<std::to_string(r.top_request.connection)<<"mcu_session"<<r.top_request.session
            <<"mcu_passage"<<std::to_string(r.top_request.passage)<<"top_request"<<std::to_string(r.top_request.request)
            <<"final_request"<<std::to_string(r.final_request.request)<<"local_recipe_token"<<(r.applied_recipe_token.empty()?r.top_request.recipe_token:r.applied_recipe_token)
            <<"work_recipe_token"<<r.top_request.recipe_token
            <<"model_version"<<r.top_request.model_version<<"criteria_version"<<r.top_request.criteria_version;
        const auto frozenAudit=audit.releaseAndGetString();const auto auditPath=entry/"work_binding.json";
        if(std::filesystem::exists(auditPath)){
            std::ifstream in(auditPath,std::ios::binary);const std::string old((std::istreambuf_iterator<char>(in)),{});
            if(old!=frozenAudit)throw std::runtime_error("Immutable work/MCU binding conflict; upload blocked");
        }else{
            retry::commit(auditPath,frozenAudit);
        }
        HttpOptions options;options.url=url;options.allow_http=true;options.validation_only=validate_only;options.timeout_ms=3000;
        retry::attempted(entry,retryState,retry::now_ms());
        auto result=HttpResultClient(options).send(f);
        if(result.saved){box.saveReceipt(entry,result.response_json);box.mark(entry,"completed");}
        else if(result.validated){box.saveReceipt(entry,result.response_json);box.mark(entry,"validated");}
        else if(!result.retryable){if(!result.response_json.empty())box.saveReceipt(entry,result.response_json);retry::commit(entry/"review_reason.txt",result.reason);box.mark(entry,"review");}
        return {result.saved,result.validated,result.retryable,result.reason,result.passage_id};
    }catch(const std::exception& e){return {false,false,false,e.what(),{}};}
}


namespace {
int work_binding(const std::filesystem::path& entry,const FrozenSubmission& f){
    const auto path=entry/"work_binding.json";
    if(!std::filesystem::exists(path)||std::filesystem::file_size(path)>32768)throw std::runtime_error("Original work binding missing");
    std::ifstream stream(path,std::ios::binary);const std::string text((std::istreambuf_iterator<char>(stream)),{});
    cv::FileStorage binding(text,cv::FileStorage::READ|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
    cv::FileStorage metadata(f.metadata,cv::FileStorage::READ|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
    std::string inspection,request;binding["inspection_id"]>>inspection;binding["upload_request_id"]>>request;
    const int work=int(binding["work_order_id"]);
    // 전송 계약의 검사/요청 ID는 최상위가 아닌 bundle 안에 있다.
    // 보관된 요청 원문은 바꾸지 않고, 최초 작업과 같은 자료인지만 확인한다.
    const auto bundle=metadata["bundle"];
    if(!bundle.isMap())throw std::runtime_error("Original submission bundle missing");
    std::string metadataInspection,metadataRequest;
    bundle["inspection_id"]>>metadataInspection;bundle["request_id"]>>metadataRequest;
    if(work<=0||work!=int(metadata["work_order_id"])||inspection!=f.inspection_id||request!=f.request_id||
        metadataInspection!=f.inspection_id||metadataRequest!=f.request_id)
        throw std::runtime_error("Original work/request binding mismatch");
    return work;
}
}
UploadRecovery retry_pending_uploads(const std::filesystem::path& path,const std::wstring& expected_url,bool validate_only,bool force){
    UploadRecovery report;
    try{
        Outbox box(path);
        return retry::recover(box,expected_url,validate_only,force,retry::now_ms(),work_binding,
            [](const retry::State& state,const FrozenSubmission& frozen){
                HttpOptions options;options.url=state.url;options.allow_http=true;options.validation_only=state.validate;options.timeout_ms=3000;
                return HttpResultClient(options).send(frozen);
            });
    }catch(const std::exception& e){report.error=e.what();}
    return report;
}
}
