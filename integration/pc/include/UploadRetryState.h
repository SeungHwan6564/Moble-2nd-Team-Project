#pragma once
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <chrono>
#include <stdexcept>
#include <algorithm>

namespace integration::retry {
struct State { std::wstring url; bool validate=true; unsigned attempts=0; long long due=0; };
inline long long now_ms(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();}
inline long long delay(unsigned attempts){const long long seconds[]={5,15,30,60,120,300};return 1000*seconds[(std::min)(attempts?attempts-1:0,5u)];}
inline std::string utf8(const std::wstring& s){
    if(s.empty())throw std::runtime_error("Upload destination missing");
    const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0,nullptr,nullptr);
    if(!n)throw std::runtime_error("Invalid upload URL encoding");
    std::string v(n,'\0');WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),v.data(),n,nullptr,nullptr);return v;
}
inline std::wstring wide(const std::string& s){
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(!n)throw std::runtime_error("Invalid persisted URL encoding");
    std::wstring v(n,L'\0');MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),v.data(),n);return v;
}
inline void validate_destination(const State& state){
    const auto suffix=state.validate?L"/api/v1/inspection-submissions/validate":L"/api/v1/inspection-submissions";
    const std::wstring end=suffix;
    if(state.url.size()>2048 || state.url.find_first_of(L"\r\n\t?#")!=std::wstring::npos ||
       (state.url.rfind(L"http://",0)!=0&&state.url.rfind(L"https://",0)!=0)||
       state.url.size()<=end.size()||state.url.compare(state.url.size()-end.size(),end.size(),end)!=0)
        throw std::runtime_error("Upload endpoint/mode requires operator review");
}
// Flush then atomically replace the sidecar. Multipart/body/work binding are untouched.
inline void commit(const std::filesystem::path& file,const std::string& bytes){
    auto temp=file;temp+=L".writing";
    HANDLE h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot write upload recovery state");
    DWORD written=0;const bool ok=WriteFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr)&&written==bytes.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    if(!ok||!MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot commit upload recovery state");
}
inline void save(const std::filesystem::path& entry,const State& s){
    validate_destination(s);std::ostringstream out;out<<"MFC_UPLOAD_RETRY_V1\n"<<utf8(s.url)<<'\n'<<(s.validate?1:0)<<'\n'<<s.attempts<<'\n'<<s.due<<'\n';commit(entry/"upload_retry.txt",out.str());
}
inline State load(const std::filesystem::path& entry){
    const auto file=entry/"upload_retry.txt";
    if(!std::filesystem::exists(file)||std::filesystem::file_size(file)>8192)throw std::runtime_error("Original upload destination/mode missing; manual review required");
    std::ifstream in(file,std::ios::binary);std::string version,url;std::getline(in,version);std::getline(in,url);
    State s;int mode=-1;unsigned long long attempts=0;
    if(version!="MFC_UPLOAD_RETRY_V1"||!(in>>mode>>attempts>>s.due)||(mode!=0&&mode!=1)||attempts>1000000||s.due<0)throw std::runtime_error("Invalid upload recovery state");
    in>>std::ws;if(!in.eof())throw std::runtime_error("Trailing upload recovery state");
    s.url=wide(url);s.validate=mode==1;s.attempts=static_cast<unsigned>(attempts);validate_destination(s);return s;
}
inline void attempted(const std::filesystem::path& entry,State& s,long long now){
    s.attempts=(std::min)(s.attempts+1,1000000u);s.due=now+delay(s.attempts);save(entry,s);
}
}
