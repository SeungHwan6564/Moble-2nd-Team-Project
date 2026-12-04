#define NOMINMAX
#include "UploadRetryState.h"
#include <iostream>
int wmain(int argc,wchar_t** argv){
    using namespace integration::retry;
    if(argc!=2)return 2;
    const std::filesystem::path root=argv[1];
    if(std::filesystem::exists(root)){std::cerr<<"Fixture directory must be new\n";return 2;}
    std::filesystem::create_directories(root);
    unsigned checks=0;
    auto check=[&](bool value){++checks;if(!value)throw std::runtime_error("Retry state assertion failed");};
    try{
        bool rejected=false;try{load(root);}catch(...){rejected=true;}check(rejected);
        State state{L"http://127.0.0.1:55001/api/v1/inspection-submissions",false,0,0};
        save(root,state);auto recovered=load(root);check(recovered.url==state.url&&!recovered.validate&&recovered.attempts==0);
        for(unsigned attempt=1;attempt<=8;++attempt){attempted(root,state,1000000);recovered=load(root);check(recovered.attempts==attempt);check(recovered.due==1000000+delay(attempt));check(recovered.url==state.url&&!recovered.validate);}
        check(delay(1)==5000&&delay(2)==15000&&delay(3)==30000&&delay(4)==60000&&delay(5)==120000&&delay(99)==300000);
        state.validate=true;state.url+=L"/validate";save(root,state);check(load(root).validate);
        state.validate=false;rejected=false;try{save(root,state);}catch(...){rejected=true;}check(rejected);check(load(root).validate);
        commit(root/"upload_retry.txt","broken\n");rejected=false;try{load(root);}catch(...){rejected=true;}check(rejected);
        state={L"http://127.0.0.1:55001/api/v1/inspection-submissions?x=1",false,0,0};rejected=false;try{save(root,state);}catch(...){rejected=true;}check(rejected);
        check(utf8(wide("http://localhost/test"))=="http://localhost/test");
        std::cout<<"PASS "<<checks<<" durable retry-state checks; no HTTP/DB/MCU\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
