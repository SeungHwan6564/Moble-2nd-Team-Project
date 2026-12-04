// 실제 Windows 디렉터리 잠금으로 상태 이동 실패·복구를 재현한다. HTTP/카메라/COM 없음.
#define NOMINMAX
#include <Windows.h>
#include "automatic/outbox.h"
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
static int checks=0;
static void check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);++checks;}
struct Handle{HANDLE value=INVALID_HANDLE_VALUE;~Handle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}};
static FrozenSubmission fixture(char id){
    FrozenSubmission f;f.inspection_id=std::string(32,'a');f.request_id=std::string(32,id);
    f.metadata="{\"original\":true}";f.boundary="fixture-boundary";f.body="--fixture-boundary\r\nunchanged request bytes";return f;
}
static void same(Outbox& box,const fs::path& p,const FrozenSubmission& original){
    const auto restored=box.load(p);check(restored.body==original.body&&restored.metadata==original.metadata&&
        restored.request_id==original.request_id&&restored.inspection_id==original.inspection_id,"Original changed during state move");
}
int wmain(int argc,wchar_t** argv){
    try{
        check(argc==2,"NEW test directory required");const fs::path root=argv[1];check(!fs::exists(root),"Existing directory not permitted");
        Outbox box(root);const auto a=fixture('b');const auto entry=box.store(a);
        HANDLE lock=CreateFileW(entry.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        check(lock!=INVALID_HANDLE_VALUE,"Cannot create directory lock fixture");
        std::error_code error;fs::rename(entry,root/"review"/a.request_id,error);
        check(bool(error)&&fs::exists(entry),"Immediate rename unexpectedly ignores held directory lock");
        auto release=std::async(std::launch::async,[lock]{Sleep(120);CloseHandle(lock);});
        const auto moved=box.mark(entry,"review");release.get();
        check(fs::exists(moved)&&!fs::exists(entry),"Transient directory lock did not recover");same(box,moved,a);
        check(box.mark(moved,"review")==moved,"Already selected state is not idempotent");
        const auto b=fixture('c');const auto blocked=box.store(b);
        const auto target=root/"review"/b.request_id;fs::create_directory(target);
        {std::ofstream sentinel(target/"keep.txt");sentinel<<"existing evidence";}
        bool rejected=false;try{box.mark(blocked,"review");}catch(const fs::filesystem_error&){rejected=true;}
        check(rejected&&fs::exists(target/"keep.txt")&&fs::exists(blocked),"Destination evidence overwritten");same(box,blocked,b);
        const auto c=fixture('d');const auto sustained=box.store(c);
        Handle held;held.value=CreateFileW(sustained.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        check(held.value!=INVALID_HANDLE_VALUE,"Cannot create sustained lock fixture");
        rejected=false;const auto start=GetTickCount64();try{box.mark(sustained,"completed");}catch(const fs::filesystem_error&){rejected=true;}
        check(rejected&&GetTickCount64()-start<2500&&fs::exists(sustained)&&!fs::exists(root/"completed"/c.request_id),"Persistent failure lost data or retry was unbounded");
        same(box,sustained,c);CloseHandle(held.value);held.value=INVALID_HANDLE_VALUE;
        same(box,box.mark(sustained,"completed"),c);
        rejected=false;try{box.mark(blocked,"../outside");}catch(const std::runtime_error&){rejected=true;}
        check(rejected&&fs::exists(blocked),"Invalid state moved evidence");
        std::ofstream(root/"result.txt")<<"PASS "<<checks<<" Windows outbox move checks\n";
        std::cout<<"PASS "<<checks<<" Windows outbox move checks; held handles, immutable requests, no HTTP/devices\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<" after "<<checks<<"\n";return 1;}
}
