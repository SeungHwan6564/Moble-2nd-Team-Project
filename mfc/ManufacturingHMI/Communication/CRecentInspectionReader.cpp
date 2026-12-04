#include "pch.h"
#include "CRecentInspectionReader.h"
#include "CInspectionParser.h"
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <roapi.h>
#include <cmath>
#include <stdexcept>
#pragma comment(lib,"windowsapp.lib")
namespace {
using namespace winrt::Windows::Data::Json;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
IJsonValue Field(const JsonObject& o,const wchar_t* key){Need(o.HasKey(key),"Required field missing");return o.Lookup(key);}
CString Text(const JsonObject& o,const wchar_t* key){auto v=Field(o,key);Need(v.ValueType()==JsonValueType::String,"Expected string");const auto s=v.GetString();Need(s.size()<=2048,"String too long");for(auto c:s)Need(c!=0,"NUL string");return CString(s.c_str(),static_cast<int>(s.size()));}
std::int64_t Integer(const IJsonValue& v){Need(v.ValueType()==JsonValueType::Number,"Expected integer");double n=v.GetNumber();Need(std::isfinite(n)&&n>=0&&n<=2147483647&&std::floor(n)==n,"Integer range");return static_cast<std::int64_t>(n);}
unsigned Digits(const CString& s,int at,int n){unsigned v=0;Need(at+n<=s.GetLength(),"Short timestamp");for(int i=at;i<at+n;++i){Need(s[i]>=L'0'&&s[i]<=L'9',"Timestamp digits");v=v*10+s[i]-L'0';}return v;}
CString KoreaTime(const CString& s){
    Need(s.GetLength()>=20&&s.GetLength()<=100&&s[4]==L'-'&&s[7]==L'-'&&s[10]==L'T'&&s[13]==L':'&&s[16]==L':',"UTC ISO8601 required");
    SYSTEMTIME utc{};utc.wYear=static_cast<WORD>(Digits(s,0,4));utc.wMonth=static_cast<WORD>(Digits(s,5,2));utc.wDay=static_cast<WORD>(Digits(s,8,2));
    utc.wHour=static_cast<WORD>(Digits(s,11,2));utc.wMinute=static_cast<WORD>(Digits(s,14,2));utc.wSecond=static_cast<WORD>(Digits(s,17,2));
    Need(utc.wYear>=1601&&utc.wYear<=9998&&utc.wMonth>=1&&utc.wMonth<=12&&utc.wDay>=1&&utc.wDay<=31&&utc.wHour<24&&utc.wMinute<60&&utc.wSecond<60,"Invalid UTC date");
    int at=19;if(s[at]==L'.'){const int first=++at;while(at<s.GetLength()&&s[at]>=L'0'&&s[at]<=L'9')++at;Need(at>first,"Empty fractional seconds");}
    Need(s.Mid(at)==L"Z"||s.Mid(at)==L"+00:00","UTC timezone required");
    FILETIME f{};Need(SystemTimeToFileTime(&utc,&f)!=FALSE,"Invalid calendar date");SYSTEMTIME round{};Need(FileTimeToSystemTime(&f,&round)!=FALSE&&round.wYear==utc.wYear&&round.wMonth==utc.wMonth&&round.wDay==utc.wDay,"Invalid calendar date");
    ULARGE_INTEGER n{};n.LowPart=f.dwLowDateTime;n.HighPart=f.dwHighDateTime;n.QuadPart+=9ULL*60*60*10000000;f.dwLowDateTime=n.LowPart;f.dwHighDateTime=n.HighPart;
    SYSTEMTIME k{};Need(FileTimeToSystemTime(&f,&k)!=FALSE,"KST conversion");CString result;result.Format(L"%04u-%02u-%02u %02u:%02u:%02u",k.wYear,k.wMonth,k.wDay,k.wHour,k.wMinute,k.wSecond);return result;
}
}
bool ParseRecentInspections(const CString& json,RecentInspectionList& output,CString& error){
    HRESULT apartment=RoInitialize(RO_INIT_MULTITHREADED);if(apartment==RPC_E_CHANGED_MODE)apartment=RoInitialize(RO_INIT_SINGLETHREADED);
    if(FAILED(apartment)){error=L"목록 JSON 초기화 실패";return false;}
    struct Guard{~Guard(){RoUninitialize();}}guard;
    try{
        Need(json.GetLength()<=1024*1024,"JSON too large");IJsonObjectStatics factory{nullptr};const winrt::hstring runtimeName(L"Windows.Data.Json.JsonObject");
        winrt::check_hresult(RoGetActivationFactory(static_cast<HSTRING>(winrt::get_abi(runtimeName)),winrt::guid_of<IJsonObjectStatics>(),winrt::put_abi(factory)));
        const auto o=factory.Parse(json.GetString());RecentInspectionList parsed;
        Need(Text(o,L"data_source")==L"DATABASE"&&Text(o,L"source_filter")==L"VISION_PC"&&Text(o,L"sort")==L"PASSAGE_ID_DESC"&&Text(o,L"time_basis")==L"PASSAGE_CREATED_AT_UTC","Unsupported list scope");
        const auto limit=Integer(Field(o,L"limit")),count=Integer(Field(o,L"count"));Need(limit==50&&count<=limit,"Invalid count/limit");
        parsed.generatedAt=Text(o,L"generated_at");KoreaTime(parsed.generatedAt);
        const auto items=Field(o,L"items");Need(items.ValueType()==JsonValueType::Array,"Expected items array");auto array=items.GetArray();Need(array.Size()==count,"Count mismatch");
        std::int64_t previous=2147483648LL;
        for(const auto& value:array){
            Need(value.ValueType()==JsonValueType::Object,"Expected item");const auto row=value.GetObject();RecentInspectionItem item;
            item.passage=Integer(Field(row,L"passage_id"));Need(item.passage>0&&item.passage<previous,"Non-descending or duplicate passage");previous=item.passage;
            item.inspectionId=Text(row,L"inspection_id");CString expected;expected.Format(L"passage:%lld",static_cast<long long>(item.passage));Need(item.inspectionId==expected,"ID mismatch");
            item.component=Text(row,L"component_type");Need(item.component==L"MCP3008"||item.component==L"CAMERA_MODULE"||item.component==L"UNKNOWN","Unsupported product");
            item.execution=Text(row,L"execution_status");auto judgment=Field(row,L"final_judgment");
            if(judgment.ValueType()!=JsonValueType::Null)item.judgment=Text(row,L"final_judgment");
            Need((item.execution==L"PENDING"&&judgment.ValueType()==JsonValueType::Null)||(item.execution==L"COMPLETED"&&(item.judgment==L"PASS"||item.judgment==L"DEFECT"||item.judgment==L"HOLD")),"Execution/judgment mismatch");
            item.createdAt=Text(row,L"created_at");item.createdKst=KoreaTime(item.createdAt);parsed.items.push_back(std::move(item));
        }
        output=std::move(parsed);error.Empty();return true;
    }catch(...){error=L"최근 목록 응답 형식 오류";return false;}
}
bool CRecentInspectionReader::Request(const CString& base,std::uint64_t generation,unsigned timeoutMs){
    if(Busy())return false;m_cancel=std::make_shared<std::atomic_bool>(false);const auto cancel=m_cancel;
    m_result=std::async(std::launch::async,[base,generation,timeoutMs,cancel]{
        RecentInspectionEvent e;e.generation=generation;
        try{
            CApiClient client;client.SetBaseUrl(base);client.SetTimeouts(timeoutMs,(std::min)(60000u,timeoutMs*3));
            const auto response=client.Get(L"/api/v1/mfc/inspections/recent?limit=50",cancel.get());e.status=response.statusCode;e.transportError=response.transportError;
            if(!response.success){const auto code=ApiServerErrorCode(response.body);
                e.error=response.statusCode==404?L"목록 API 미지원 · 서버 버전 확인":response.statusCode==503&&code==L"DATABASE_UNAVAILABLE"?L"DB 연결 확인 필요":response.statusCode==400&&code==L"INVALID_RECENT_FILTER"?L"목록 요청 조건 확인 필요":response.error.IsEmpty()?CString(L"목록 조회 실패"):response.error;return e;}
            RecentInspectionList list;if(ParseRecentInspections(response.body,list,e.error)){e.list=std::make_shared<const RecentInspectionList>(std::move(list));e.success=true;}
        }catch(...){e.error=L"목록 조회 작업 오류";}
        return e;
    });return true;
}
bool CRecentInspectionReader::TryPop(RecentInspectionEvent& e){
    if(!Busy()||m_result.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return false;
    e=m_result.get();return true;
}
