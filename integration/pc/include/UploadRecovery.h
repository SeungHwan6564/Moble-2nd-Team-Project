#pragma once
#include "IntegrationPipeline.h"
#include "UploadRetryState.h"
#include <algorithm>

namespace integration::retry {
// The same recovery orchestration is exercised with disk fixtures and a fake
// sender. Production supplies the existing Outbox and multipart HTTP client.
template<class Box,class Binding,class Sender>
UploadRecovery recover(Box& box,const std::wstring& expected,bool validate,bool force,
    long long now,Binding binding,Sender send){
    UploadRecovery report;
    auto pending=box.list("pending");std::sort(pending.begin(),pending.end());
    bool sent=false;
    for(const auto& entry:pending){
        try{
            auto state=load(entry);
            const auto frozen=box.load(entry);const int work=binding(entry,frozen);
            if(state.url!=expected||state.validate!=validate){++report.blocked;continue;}
            if(sent||(!force&&state.due>now))continue;
            attempted(entry,state,now);
            sent=true;
            const auto result=send(state,frozen);
            UploadReceipt receipt{result.saved,result.validated,result.retryable,result.reason,result.passage_id};
            if(result.saved){box.saveReceipt(entry,result.response_json);box.mark(entry,"completed");}
            else if(result.validated){box.saveReceipt(entry,result.response_json);box.mark(entry,"validated");}
            else if(!result.retryable){
                if(!result.response_json.empty())box.saveReceipt(entry,result.response_json);
                commit(entry/"review_reason.txt",result.reason);box.mark(entry,"review");
            }
            report.results.push_back({work,frozen.inspection_id,frozen.request_id,receipt});
        }catch(const std::exception& e){
            report.error=e.what();
            try{commit(entry/"review_reason.txt",e.what());box.mark(entry,"review");}
            catch(const std::exception& disk){report.error+=std::string("; ")+disk.what();}
        }
    }
    report.pending=box.list("pending").size();report.completed=box.list("completed").size();
    report.validated=box.list("validated").size();report.review=box.list("review").size();report.scanned=true;
    return report;
}
}
