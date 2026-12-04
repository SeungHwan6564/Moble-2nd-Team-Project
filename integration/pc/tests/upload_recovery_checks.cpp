#define NOMINMAX
#include "UploadRecovery.h"
#include <iostream>
#include <map>
namespace fs=std::filesystem;
struct Frozen {std::string inspection_id,request_id,boundary,body;};
struct Result {bool saved=false,validated=false,retryable=true;std::string reason,passage_id,response_json;};
struct Box {
    fs::path root;bool failReceipt=false;
    explicit Box(fs::path p):root(std::move(p)){for(auto s:{"pending","completed","validated","review"})fs::create_directories(root/s);}
    std::vector<fs::path> list(const std::string& state){std::vector<fs::path> v;for(auto& e:fs::directory_iterator(root/state))if(e.is_directory())v.push_back(e.path());return v;}
    Frozen load(const fs::path& p){
        if(fs::exists(p/"corrupt"))throw std::runtime_error("Fixture body integrity failure");
        std::ifstream file(p/"request.bin",std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(file)),{});
        return {"inspection-original",p.filename().string(),"original_boundary",bytes};
    }
    void saveReceipt(const fs::path& p,const std::string& s){if(failReceipt)throw std::runtime_error("Fixture disk full");if(s.empty())throw std::runtime_error("Receipt missing");integration::retry::commit(p/"receipt",s);}
    void mark(const fs::path& p,const std::string& state){fs::rename(p,root/state/p.filename());}
};
int wmain(int argc,wchar_t** argv){
    using namespace integration;using namespace integration::retry;
    if(argc!=2)return 2;const fs::path root=argv[1];if(fs::exists(root))return 2;fs::create_directories(root);
    unsigned count=0;auto check=[&](bool v,const char* what){++count;if(!v)throw std::runtime_error(what);};
    const std::wstring url=L"http://127.0.0.1:55001/api/v1/inspection-submissions";
    const char raw[]="--original_boundary\r\nORIGINAL\0PNG\r\n";
    const std::string bytes(raw,sizeof(raw)-1);
    auto seed=[&](Box& box,const char* id,bool sidecar=true){auto p=box.root/"pending"/id;fs::create_directories(p);commit(p/"request.bin",bytes);commit(p/"work_binding.json","immutable work 17");if(sidecar)save(p,{url,false,0,0});return p;};
    auto bind=[](const fs::path& p,const Frozen&){if(!fs::exists(p/"work_binding.json"))throw std::runtime_error("Binding missing");return 17;};
    int sends=0;Result answer;std::string firstBody;
    auto sender=[&](const State& state,const Frozen& f){++sends;check(state.url==url&&!state.validate,"destination or mode changed");check(f.body==bytes&&f.boundary=="original_boundary","frozen multipart altered");check(f.inspection_id=="inspection-original","inspection ID changed");if(firstBody.empty())firstBody=f.body;else check(f.body==firstBody,"retry bytes changed");return answer;};
    try{
        Box first(root/"restart");const auto p=seed(first,"request-one");
        auto r=recover(first,url,false,false,1000,bind,sender);check(sends==1&&r.pending==1&&r.completed==0,"failure not pending");check(load(p).due==6000&&load(p).attempts==1,"durable backoff absent");
        // New owner after an application restart: no in-memory request object used.
        Box restarted(root/"restart");r=recover(restarted,url,false,false,2000,bind,sender);check(sends==1&&r.pending==1,"restart bypassed persisted backoff");
        answer={true,false,false,"ALREADY_SAVED","81","{saved:true,passage:81}"};
        r=recover(restarted,url,false,false,6000,bind,sender);check(sends==2&&r.completed==1&&r.pending==0,"already-saved receipt not completed");check(r.results[0].receipt.passage_id=="81"&&r.results[0].work_order_id==17,"receipt/work provenance lost");check(fs::exists(restarted.root/"completed/request-one/receipt"),"receipt not committed");
        r=recover(restarted,url,false,true,7000,bind,sender);check(sends==2,"completed resent");
        Box legacy(root/"legacy");seed(legacy,"old",false);const int before=sends;r=recover(legacy,url,false,true,1,bind,sender);check(sends==before&&r.review==1&&r.pending==0,"unknown legacy destination transmitted");check(legacy.load(legacy.root/"review/old").body==bytes,"legacy bytes lost");
        Box changed(root/"changed");seed(changed,"different");r=recover(changed,L"http://another/api/v1/inspection-submissions",false,true,1,bind,sender);check(sends==before&&r.blocked==1&&r.pending==1,"destination change rerouted request");
        r=recover(changed,url,true,true,1,bind,sender);check(sends==before&&r.blocked==1,"mode change upgraded request");
        Box validate(root/"validate");auto v=seed(validate,"validation");save(v,{url+L"/validate",true,0,0});
        r=recover(validate,url+L"/validate",true,false,1,bind,[&](const State& state,const Frozen& f){++sends;check(state.validate&&f.body==bytes,"validate changed body");return Result{false,true,false,"validated","","{validated:true,saved:false}"};});
        check(r.validated==1&&r.completed==0&&r.results[0].receipt.validated&&!r.results[0].receipt.saved,"validation claimed DB save");
        Box conflict(root/"conflict");seed(conflict,"conflict");answer={false,false,false,"HTTP409 CONFLICT","","{code:CONFLICT}"};r=recover(conflict,url,false,true,1,bind,sender);check(r.review==1&&r.pending==0,"permanent failure retried");
        Box corrupt(root/"corrupt");auto c=seed(corrupt,"corrupt");commit(c/"corrupt","yes");int old=sends;r=recover(corrupt,url,false,true,1,bind,sender);check(sends==old&&r.review==1,"corrupt payload transmitted");
        Box binding(root/"binding");auto b=seed(binding,"binding");fs::remove(b/"work_binding.json");r=recover(binding,url,false,true,1,bind,sender);check(sends==old&&r.review==1,"missing work binding transmitted");
        Box forced(root/"forced");auto f=seed(forced,"forced");save(f,{url,false,4,999999});answer={false,false,true,"timeout","",""};r=recover(forced,url,false,true,1,bind,sender);check(r.pending==1&&load(f).attempts==5,"manual retry not preserved");
        Box bounded(root/"bounded");seed(bounded,"one");seed(bounded,"two");old=sends;r=recover(bounded,url,false,false,1,bind,sender);check(sends==old+1&&r.pending==2,"unbounded parallel retries");
        Box disk(root/"disk");seed(disk,"disk");disk.failReceipt=true;answer={true,false,false,"saved","91","{saved:true}"};r=recover(disk,url,false,true,1,bind,sender);check(r.completed==0&&r.review==1,"disk receipt failure falsely completed");
        // This MFC-only merge preserves the existing unresolved aggregate policy.
        // Retry only already-frozen eligible uploads; do not invent a new final disposition.
        Reply mixed;mixed.top="DEFECT";mixed.left="HOLD";mixed.right="PASS";
        check(mixed.finalization_pending(),"existing mixed DEFECT/HOLD decision remains pending");
        mixed.left="DEFECT";check(!mixed.finalization_pending(),"confirmed label and pin defects remain eligible");
        std::cout<<"PASS "<<count<<" recovery orchestration checks; real disk sidecars, fake Outbox/HTTP, no devices or DB\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
