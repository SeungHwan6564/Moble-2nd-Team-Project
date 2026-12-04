#include "pch.h"
#include "CWorkOrderClient.h"
#include "CInspectionParser.h"
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <roapi.h>
#include <cmath>
#include <chrono>
#include <climits>
#include <cwctype>
#include <stdexcept>
#pragma comment(lib,"windowsapp.lib")

namespace {
using namespace winrt::Windows::Data::Json;
struct Apartment { Apartment(){auto h=RoInitialize(RO_INIT_MULTITHREADED);if(h==RPC_E_CHANGED_MODE)h=RoInitialize(RO_INIT_SINGLETHREADED);winrt::check_hresult(h);} ~Apartment(){RoUninitialize();} };
CString Text(const JsonObject& o,const wchar_t* key,bool nullable=false){
    if(!o.HasKey(key))throw std::runtime_error("Work-order field missing");
    const auto v=o.Lookup(key);if(nullable&&v.ValueType()==JsonValueType::Null)return {};
    if(v.ValueType()!=JsonValueType::String)throw std::runtime_error("Work-order field must be string");
    const auto s=v.GetString();for(auto c:s)if(!c)throw std::runtime_error("Work-order NUL");return CString(s.c_str());
}
CString NewId(){GUID g{};winrt::check_hresult(CoCreateGuid(&g));wchar_t s[40]{};StringFromGUID2(g,s,40);CString out;
    for(auto c:s)if(iswxdigit(c))out+=static_cast<wchar_t>(towlower(c));return out;}
}
bool ParseWorkOrderJson(const CString& json,bool mutation,ServerWorkOrder& result,CString& error){
    try{
        Apartment apartment;JsonObject root{nullptr};
        // Same uncached factory lifetime as the existing inspection parser.
        const auto factory=winrt::get_activation_factory<IJsonObjectStatics>(L"Windows.Data.Json.JsonObject");
        if(!factory.TryParse(winrt::hstring(json.GetString(),static_cast<uint32_t>(json.GetLength())),root))throw std::runtime_error("Invalid work-order JSON");
        if(mutation){
            const auto code=Text(root,L"code");
            if(!root.HasKey(L"saved")||root.Lookup(L"saved").ValueType()!=JsonValueType::Boolean||!root.Lookup(L"saved").GetBoolean()||(code!=L"STARTED"&&code!=L"ALREADY_STARTED"&&code!=L"FINISHED"&&code!=L"ALREADY_FINISHED"))throw std::runtime_error("Work-order mutation receipt invalid");
            if(!root.HasKey(L"work_order")||root.Lookup(L"work_order").ValueType()!=JsonValueType::Object)throw std::runtime_error("Work-order missing");
            root=root.Lookup(L"work_order").GetObject();
        }
        if(!root.HasKey(L"work_order_id"))throw std::runtime_error("Work-order ID missing");
        const auto id=root.Lookup(L"work_order_id");
        if(id.ValueType()!=JsonValueType::Number)throw std::runtime_error("Work-order id is not integer");
        const auto n=id.GetNumber();if(!std::isfinite(n)||n<1||n>INT_MAX||std::floor(n)!=n)throw std::runtime_error("Work-order id outside int32");
        ServerWorkOrder s;s.id=static_cast<int>(n);s.name=Text(root,L"name");s.recipeToken=Text(root,L"recipe_version",true);
        s.status=Text(root,L"status");s.startedAt=Text(root,L"started_at");s.endedAt=Text(root,L"ended_at",true);s.createdAt=Text(root,L"created_at");
        if(s.name.IsEmpty()||s.name.GetLength()>100||s.recipeToken.GetLength()>64||s.startedAt.IsEmpty()||s.createdAt.IsEmpty()||
           (s.status!=L"RUNNING"&&s.status!=L"COMPLETED"&&s.status!=L"CANCELLED")||(s.status==L"RUNNING"&&!s.endedAt.IsEmpty()))throw std::runtime_error("Work-order fields inconsistent");
        result=std::move(s);error.Empty();return true;
    }catch(...){error=L"작업 응답 형식/ID/상태 오류 · 이전 작업 유효성 해제";return false;}
}
CString WorkOrderStartJson(const CString& id,const CString& name,const CString& recipe){
    Apartment apartment;JsonObject o{nullptr};
    const auto objects=winrt::get_activation_factory<IJsonObjectStatics>(L"Windows.Data.Json.JsonObject");
    if(!objects.TryParse(L"{}",o))throw std::runtime_error("Cannot create work JSON");
    const auto values=winrt::get_activation_factory<IJsonValueStatics>(L"Windows.Data.Json.JsonValue");
    o.Insert(L"request_id",values.CreateStringValue(id.GetString()));
    o.Insert(L"name",values.CreateStringValue(name.GetString()));
    o.Insert(L"recipe_version",recipe.IsEmpty()?values.Parse(L"null"):values.CreateStringValue(recipe.GetString()));
    return CString(o.Stringify().c_str());
}
CWorkOrderClient::~CWorkOrderClient(){
    {std::lock_guard<std::mutex> l(m_mutex);m_quit=true;m_enabled=false;if(m_cancel)m_cancel->store(true);}
    m_wake.notify_all();if(m_worker.joinable())m_worker.join();
}
std::uint64_t CWorkOrderClient::Connect(const CString& base){
    CString error;if(!CApiClient::ValidateBaseUrl(base,error))return 0;
    std::lock_guard<std::mutex> l(m_mutex);if(m_cancel)m_cancel->store(true);
    if(m_base!=base){m_retryId.Empty();m_retryName.Empty();m_retryRecipe.Empty();}
    m_base=base;m_enabled=true;m_mutation=false;m_cancel=std::make_shared<std::atomic_bool>(false);m_tasks.clear();m_events.clear();++m_generation;
    if(!m_worker.joinable())m_worker=std::thread(&CWorkOrderClient::Run,this);m_wake.notify_all();return m_generation;
}
void CWorkOrderClient::Disconnect(){std::lock_guard<std::mutex> l(m_mutex);m_enabled=false;++m_generation;if(m_cancel)m_cancel->store(true);m_tasks.clear();m_events.clear();m_mutation=false;m_wake.notify_all();}
bool CWorkOrderClient::Submit(const CString& op,const CString& name,const CString& recipe,int id){
    std::lock_guard<std::mutex> l(m_mutex);if(!m_enabled||m_mutation||(op!=L"START"&&op!=L"FINISH"))return false;
    Task t;t.operation=op;t.name=name;t.recipe=recipe;t.id=id;
    if(op==L"START"){
        if(name.IsEmpty()||name.GetLength()>100||recipe.IsEmpty()||recipe.GetLength()>64)return false;
        if(m_retryId.IsEmpty()||m_retryName!=name||m_retryRecipe!=recipe){m_retryId=NewId();m_retryName=name;m_retryRecipe=recipe;}
        t.requestId=m_retryId;
    }else if(id<=0)return false;
    m_mutation=true;m_tasks.push_back(t);m_wake.notify_all();return true;
}
bool CWorkOrderClient::TryPop(WorkOrderEvent& e){std::lock_guard<std::mutex> l(m_mutex);if(m_events.empty())return false;e=std::move(m_events.front());m_events.pop_front();return true;}
void CWorkOrderClient::Run(){
    std::unique_lock<std::mutex> lock(m_mutex);
    while(!m_quit){
        m_wake.wait(lock,[&]{return m_quit||m_enabled;});if(m_quit)break;
        const auto generation=m_generation;const auto base=m_base;const auto cancel=m_cancel;
        Task t;t.operation=L"CURRENT";if(!m_tasks.empty()){t=m_tasks.front();m_tasks.pop_front();}
        WorkOrderEvent event;event.generation=generation;event.sequence=++m_sequence;event.operation=t.operation;event.mutation=t.operation!=L"CURRENT";
        lock.unlock();
        try{
            CApiClient api;api.SetBaseUrl(base);ApiResponse r;
            if(t.operation==L"START")r=api.Post(L"/api/v1/work-orders/start",WorkOrderStartJson(t.requestId,t.name,t.recipe),cancel.get());
            else if(t.operation==L"FINISH"){CString path;path.Format(L"/api/v1/work-orders/%d/finish",t.id);r=api.Post(path,L"",cancel.get());}
            else r=api.Get(L"/api/v1/work-orders/current",cancel.get());
            if(!event.mutation&&r.statusCode==404&&ApiServerErrorCode(r.body)==L"NO_RUNNING_WORK_ORDER")event.success=true;
            else if(r.success){event.success=ParseWorkOrderJson(r.body,event.mutation,event.work,event.error);event.found=event.success;
                const auto code=ApiServerErrorCode(r.body);
                if(event.mutation&&((t.operation==L"START"&&code!=L"STARTED"&&code!=L"ALREADY_STARTED")||(t.operation==L"FINISH"&&(code!=L"FINISHED"&&code!=L"ALREADY_FINISHED"||event.work.status!=L"COMPLETED")))){event.success=false;event.error=L"작업 응답 코드/상태 불일치";}
                if(event.success&&((t.operation==L"FINISH"&&event.work.id!=t.id)||(t.operation==L"START"&&(event.work.name!=t.name||event.work.recipeToken!=t.recipe)))){event.success=false;event.error=L"작업 요청/응답 불일치";}}
            else event.error=r.error;
        }catch(...){event.error=L"작업 HTTP 처리 실패 · 결과 미확인";}
        event.receivedTick=GetTickCount64();
        lock.lock();
        if(m_enabled&&generation==m_generation&&!cancel->load()){
            if(event.mutation)m_mutation=false;
            if(event.success&&event.mutation){m_retryId.Empty();m_retryName.Empty();m_retryRecipe.Empty();}
            if(m_events.size()>=8)m_events.clear();m_events.push_back(std::move(event));
        }
        if(!t.operation.Compare(L"CURRENT"))m_wake.wait_for(lock,std::chrono::seconds(1),[&]{return m_quit||!m_enabled||m_generation!=generation||!m_tasks.empty();});
    }
}
