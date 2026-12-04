#define NOMINMAX
#include <Windows.h>
#include <bcrypt.h>
#include "outbox.h"
#include <opencv2/imgcodecs.hpp>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <stdexcept>

namespace fs=std::filesystem;
static std::string digest(const std::string& bytes) {
    unsigned char output[32];
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())),static_cast<ULONG>(bytes.size()),output,32)<0)
        throw std::runtime_error("SHA256 failed");
    std::ostringstream s;for(auto b:output)s<<std::hex<<std::setfill('0')<<std::setw(2)<<int(b);return s.str();
}
static void write(const fs::path& path,const std::string& bytes) {
    HANDLE h=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create outbox file");
    DWORD written=0;
    bool ok=WriteFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr)&&written==bytes.size()&&FlushFileBuffers(h);
    CloseHandle(h);if(!ok)throw std::runtime_error("Outbox disk write/flush failed; no upload attempted");
}
static std::string read(const fs::path& path,size_t max) {
    if(fs::file_size(path)>max)throw std::runtime_error("Outbox file too large");
    std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("Outbox read failed");
    std::string s((std::istreambuf_iterator<char>(f)),{});if(f.bad())throw std::runtime_error("Outbox read interrupted");return s;
}
struct Outbox::Lock {HANDLE h=INVALID_HANDLE_VALUE;~Lock(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}};
Outbox::Outbox(fs::path root):lock_(std::make_unique<Lock>()),root_(fs::absolute(std::move(root))) {
    fs::create_directories(root_);
    lock_->h=CreateFileW((root_/"process.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(lock_->h==INVALID_HANDLE_VALUE)throw std::runtime_error("Outbox in use by another process or not writable");
    for(const auto& state:{"pending","validated","completed","review"})fs::create_directories(root_/state);
}
Outbox::~Outbox()=default;
fs::path Outbox::store(const FrozenSubmission& r) {
    if(!is_uuid32(r.request_id)||!is_uuid32(r.inspection_id))throw std::runtime_error("Invalid outbox IDs");
    auto final=root_/"pending"/r.request_id, temp=root_/"pending"/(r.request_id+".tmp");
    if(fs::exists(final)) {auto old=load(final);if(old.body!=r.body)throw std::runtime_error("Immutable request conflict");return final;}
    if(!fs::create_directory(temp))throw std::runtime_error("Incomplete outbox folder exists; operator review needed");
    write(temp/"metadata.json",r.metadata);
    for(const auto& image:r.images) {
        if(image.first!="top_image"&&image.first!="left_image"&&image.first!="right_image")throw std::runtime_error("Invalid image field");
        write(temp/(image.first+".png"),std::string(reinterpret_cast<const char*>(image.second.data()),image.second.size()));
    }
    write(temp/"request.bin",r.body);
    cv::FileStorage info("",cv::FileStorage::WRITE|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_YAML);
    info<<"inspection_id"<<r.inspection_id<<"request_id"<<r.request_id<<"boundary"<<r.boundary<<"sha256"<<digest(r.body);
    write(temp/"manifest.yml",info.releaseAndGetString());
    fs::rename(temp,final);return final;
}
FrozenSubmission Outbox::load(const fs::path& path) const {
    auto desc=read(path/"manifest.yml",16384);
    cv::FileStorage f(desc,cv::FileStorage::READ|cv::FileStorage::MEMORY);
    FrozenSubmission r;std::string hash;
    f["inspection_id"]>>r.inspection_id;f["request_id"]>>r.request_id;f["boundary"]>>r.boundary;f["sha256"]>>hash;
    if(!is_uuid32(r.inspection_id)||!is_uuid32(r.request_id)||path.filename().string()!=r.request_id
       ||r.boundary.empty()||r.boundary.size()>80||r.boundary.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)
        throw std::runtime_error("Invalid outbox manifest");
    r.body=read(path/"request.bin",16*1024*1024);r.metadata=read(path/"metadata.json",32*1024);
    if(digest(r.body)!=hash)throw std::runtime_error("Outbox request changed/corrupt; automatic upload stopped");
    if(r.body.rfind("--"+r.boundary+"\r\n",0)!=0)throw std::runtime_error("Outbox boundary/header mismatch");
    // 복원 시 PNG 재인코딩 없이 저장된 HTTP 본문을 그대로 사용한다.
    return r;
}
std::vector<fs::path> Outbox::list(const std::string& state)const {
    std::vector<fs::path> result;
    for(const auto& e:fs::directory_iterator(root_/state))if(e.is_directory()&&is_uuid32(e.path().filename().string()))result.push_back(e.path());
    return result;
}
fs::path Outbox::mark(const fs::path& from,const std::string& state) {
    if(state!="validated"&&state!="completed"&&state!="review")throw std::runtime_error("Invalid outbox state");
    auto to=root_/state/from.filename();if(from==to)return from;
    // Windows의 일시적인 파일/폴더 잠금으로 상태 이동이 실패할 수 있다.
    // HTTP를 다시 보내거나 원문을 복사/삭제하지 않고 같은 폴더의 이동만 최대620ms 재시도한다.
    // 대상 덮어쓰기와 실제 권한 오류 우회는 허용하지 않는다. 실패 시 pending 원문은 남는다.
    for(unsigned attempt=0;;++attempt){
        if(MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_WRITE_THROUGH))return to;
        const DWORD error=GetLastError();
        if(attempt>=5||(error!=ERROR_ACCESS_DENIED&&error!=ERROR_SHARING_VIOLATION&&error!=ERROR_LOCK_VIOLATION))
            throw fs::filesystem_error("Cannot move outbox state; original retained",from,to,
                std::error_code(static_cast<int>(error),std::system_category()));
        Sleep(20u<<attempt);
    }
}
void Outbox::saveReceipt(const fs::path& path,const std::string& response) {
    if(response.empty())throw std::runtime_error("Saved response receipt missing");
    auto temp=path/("receipt_"+new_uuid()+".tmp");
    write(temp,response);
    if(!MoveFileExW(temp.c_str(),(path/"server_receipt.json").c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot commit server receipt; request retained");
}
void Outbox::localReview(const CycleResult& r,const std::string& reason) {
    if(!is_uuid32(r.request_id))throw std::runtime_error("Local review ID missing");
    auto final=root_/"review"/r.request_id,temp=root_/"review"/(r.request_id+".tmp");
    if(fs::exists(final))return;
    if(!fs::create_directory(temp))throw std::runtime_error("Incomplete local review folder exists");
    write(temp/"diagnostic.json",make_payload(r));write(temp/"reason.txt",reason);
    auto image=[&](const char* name,const cv::Mat& mat){if(mat.empty())return;std::vector<unsigned char> png;
        if(!cv::imencode(".png",mat,png))throw std::runtime_error("Review PNG encoding failed");
        write(temp/name,std::string(reinterpret_cast<const char*>(png.data()),png.size()));};
    if(r.top)image("top_image.png",r.top->annotated_image);
    for(const auto& s:r.sides)image(s.role==1?"left_image.png":"right_image.png",s.inspection.marked_image);
    fs::rename(temp,final);
}
