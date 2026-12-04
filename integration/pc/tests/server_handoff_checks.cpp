// 장비 없이 실제 HTTP/Outbox 복원과 MFC 응답 해석을 확인하는 인수 시험.
#define NOMINMAX
#include <afxwin.h>
#include "IntegrationPipeline.h"
#include "Communication/CApiClient.h"
#include "Communication/CRecentInspectionReader.h"
#include "Communication/CQualityParser.h"
#include <opencv2/core.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

static std::string Read(const std::filesystem::path& p){
    std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Fixture missing");
    return std::string((std::istreambuf_iterator<char>(f)),{});
}
static void Need(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int wmain(int argc,wchar_t** argv){
    try{
        Need(argc==5,"mode fixture-dir loopback-url validate-flag required");
        const std::wstring mode=argv[1],url=argv[3];const std::filesystem::path dir=argv[2];
        Need(url.rfind(L"http://127.0.0.1:",0)==0,"Isolated loopback URL required");
        const bool validate=std::wstring(argv[4])==L"1";
        cv::FileStorage out("",cv::FileStorage::WRITE|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
        if(mode==L"model"){
            const auto identity=integration::model_identity(dir/"model.yml");
            Need(!identity.model.empty()&&!identity.criteria.empty(),"Model identity missing");
            out<<"model"<<identity.model<<"criteria"<<identity.criteria;
        }else if(mode==L"persist"){
            integration::Upload u;u.metadata=Read(dir/"metadata.json");u.body=Read(dir/"request.bin");
            u.boundary=Read(dir/"boundary.txt");
            cv::FileStorage meta(u.metadata,cv::FileStorage::READ|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
            u.work_order_id=int(meta["work_order_id"]);
            meta["bundle"]["inspection_id"]>>u.inspection_id;meta["bundle"]["request_id"]>>u.request_id;
            for(const auto* role:{"top_image","left_image","right_image"}){
                const auto p=dir/(std::string(role)+".png");if(std::filesystem::exists(p)){
                    const auto bytes=Read(p);u.images[role]={bytes.begin(),bytes.end()};
                }
            }
            const auto r=integration::persist_upload(u,dir/"outbox",url,validate);
            out<<"saved"<<int(r.saved)<<"validated"<<int(r.validated)<<"retryable"<<int(r.retryable)
                <<"reason"<<r.reason<<"passage_id"<<r.passage_id;
        }else if(mode==L"recover"||mode==L"scheduled"){
            const auto r=integration::retry_pending_uploads(dir/"outbox",url,validate,mode==L"recover");
            out<<"pending"<<int(r.pending)<<"completed"<<int(r.completed)<<"validated"<<int(r.validated)
                <<"review"<<int(r.review)<<"blocked"<<int(r.blocked)<<"sent"<<int(r.results.size())<<"error"<<r.error;
            if(!r.results.empty())out<<"saved"<<int(r.results[0].receipt.saved)<<"passage_id"<<r.results[0].receipt.passage_id;
        }else if(mode==L"read"||mode==L"ack"){
            CApiClient api;api.SetBaseUrl(url.c_str());api.SetTimeouts(3000,9000);CString error;
            const auto recent=api.Get(L"/api/v1/mfc/inspections/recent?limit=50");RecentInspectionList list;
            if(!recent.success||!ParseRecentInspections(recent.body,list,error)){
                std::cerr<<"Recent transport="<<recent.transportError<<"\n";
                std::wcerr<<L"Recent HTTP "<<recent.statusCode<<L" "<<error.GetString()<<L" "
                    <<recent.error.GetString()<<L" "<<recent.body.GetString()<<std::endl;
                throw std::runtime_error("Actual recent JSON parse failed");
            }
            const auto summary=api.Get(L"/api/v1/quality/summary");QualitySummary cards;
            if(!summary.success||!ParseQualitySummary(summary.body,cards,error)){
                std::wcerr<<L"Summary HTTP "<<summary.statusCode<<L" "<<error.GetString()<<L" "<<summary.body.GetString()<<std::endl;
                std::ofstream(dir/"failed-summary.json",std::ios::binary).write(
                    reinterpret_cast<const char*>(summary.bytes.data()),static_cast<std::streamsize>(summary.bytes.size()));
                throw std::runtime_error("Actual quality summary parse failed");
            }
            const auto alerts=api.Get(L"/api/v1/quality/alerts?status=OPEN&limit=100");QualityAlertList notices;
            Need(alerts.success&&ParseQualityAlerts(alerts.body,notices,error),"Actual alerts parse failed");
            out<<"recent"<<int(list.items.size())<<"cards"<<int(cards.cards.size())<<"alerts"<<int(notices.items.size());
            for(size_t i=1;i<list.items.size();++i)Need(list.items[i-1].passage>list.items[i].passage,"Actual list order changed");
            for(const auto& notice:notices.items)Need(!notice.processName.IsEmpty(),"New alert process missing");
            if(mode==L"ack"){
                Need(!notices.items.empty(),"Ack fixture requires OPEN alert");
                const auto id=notices.items.front().id;QualityAckResponse ack;
                const CString path=L"/api/v1/quality/alerts/"+id+L"/acknowledgements";
                const CString body=L"{\"request_id\":\"d7647216e02e4030a45846823df7a83d\",\"actor\":\"MFC-fixture\",\"note\":\"handoff\"}";
                for(int i=0;i<2;++i){const auto response=api.Post(path,body);
                    Need(response.success&&ParseQualityAcknowledgement(response.body,id,ack,error)&&ack.saved,
                        "Actual same-UUID acknowledgement failed");}
                out<<"ack_attempts"<<2;
            }
        }else throw std::runtime_error("Unknown mode");
        const auto result=out.releaseAndGetString();
        std::ofstream(dir/"native-result.json",std::ios::binary)<<result;
        std::cout<<result<<std::endl;return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
