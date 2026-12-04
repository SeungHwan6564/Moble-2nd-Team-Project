#define NOMINMAX
#include "camera_modes.h"
#include <Windows.h>
#include <dshow.h>
#include <dvdmedia.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#pragma comment(lib,"strmiids.lib")
#pragma comment(lib,"oleaut32.lib")

namespace {
using Microsoft::WRL::ComPtr;
constexpr int Mjpg=('M'|('J'<<8)|('P'<<16)|('G'<<24));
struct Apartment {
    HRESULT result=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    Apartment(){if(FAILED(result)&&result!=RPC_E_CHANGED_MODE)throw std::runtime_error("Camera capability COM initialization failed");}
    ~Apartment(){if(SUCCEEDED(result))CoUninitialize();}
};
struct MediaFree {
    void operator()(AM_MEDIA_TYPE* p)const{
        if(!p)return;if(p->pbFormat)CoTaskMemFree(p->pbFormat);if(p->pUnk)p->pUnk->Release();CoTaskMemFree(p);
    }
};
std::string utf8(const wchar_t* s){
    if(!s)return {};const int n=WideCharToMultiByte(CP_UTF8,0,s,-1,nullptr,0,nullptr,nullptr);
    if(n<=1)return {};std::string out(static_cast<size_t>(n),'\0');WideCharToMultiByte(CP_UTF8,0,s,-1,out.data(),n,nullptr,nullptr);out.pop_back();return out;
}
std::vector<CaptureMode> modes(IMoniker* moniker){
    ComPtr<IBaseFilter> device;
    if(FAILED(moniker->BindToObject(nullptr,nullptr,IID_PPV_ARGS(&device))))throw std::runtime_error("Cannot inspect camera driver formats (device busy or unavailable)");
    ComPtr<ICaptureGraphBuilder2> builder;ComPtr<IGraphBuilder> graph;
    if(FAILED(CoCreateInstance(CLSID_CaptureGraphBuilder2,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&builder)))||
       FAILED(CoCreateInstance(CLSID_FilterGraph,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&graph)))||
       FAILED(builder->SetFiltergraph(graph.Get()))||FAILED(graph->AddFilter(device.Get(),L"CapabilityOnly")))
        throw std::runtime_error("Cannot inspect camera capture pin");
    ComPtr<IAMStreamConfig> config;
    if(FAILED(builder->FindInterface(&PIN_CATEGORY_CAPTURE,&MEDIATYPE_Video,device.Get(),IID_PPV_ARGS(&config))))
        throw std::runtime_error("Camera does not expose capture format capabilities");
    int count=0,bytes=0;
    if(FAILED(config->GetNumberOfCapabilities(&count,&bytes))||count<1||count>10000||bytes<1||bytes>65536)
        throw std::runtime_error("Invalid camera capability list");
    std::vector<BYTE> caps(static_cast<size_t>(bytes));std::vector<CaptureMode> result;
    for(int i=0;i<count;++i){
        AM_MEDIA_TYPE* raw=nullptr;const auto hr=config->GetStreamCaps(i,&raw,caps.data());
        std::unique_ptr<AM_MEDIA_TYPE,MediaFree> media(raw);if(FAILED(hr)||!media||!media->pbFormat)continue;
        const BITMAPINFOHEADER* bitmap=nullptr;REFERENCE_TIME interval=0;
        if(media->formattype==FORMAT_VideoInfo&&media->cbFormat>=sizeof(VIDEOINFOHEADER)){
            const auto* v=reinterpret_cast<const VIDEOINFOHEADER*>(media->pbFormat);bitmap=&v->bmiHeader;interval=v->AvgTimePerFrame;
        }else if(media->formattype==FORMAT_VideoInfo2&&media->cbFormat>=sizeof(VIDEOINFOHEADER2)){
            const auto* v=reinterpret_cast<const VIDEOINFOHEADER2*>(media->pbFormat);bitmap=&v->bmiHeader;interval=v->AvgTimePerFrame;
        }
        if(!bitmap||bitmap->biWidth<1||bitmap->biWidth>32768||bitmap->biHeight==0||bitmap->biHeight< -32768||bitmap->biHeight>32768)continue;
        // Microsoft 지침대로 지원 해상도는 AM_MEDIA_TYPE에서 읽고 추측한 상한을 만들지 않는다.
        result.push_back({static_cast<int>(bitmap->biWidth),static_cast<int>(std::abs(bitmap->biHeight)),
            static_cast<int>(bitmap->biCompression),interval>0?10000000.0/static_cast<double>(interval):0.0});
    }
    return result;
}
std::vector<CaptureDevice> enumerate(int only){
    Apartment apartment;ComPtr<ICreateDevEnum> devices;ComPtr<IEnumMoniker> list;
    if(FAILED(CoCreateInstance(CLSID_SystemDeviceEnum,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&devices))))
        throw std::runtime_error("Camera device enumeration failed");
    const auto hr=devices->CreateClassEnumerator(CLSID_VideoInputDeviceCategory,&list,0);
    if(hr==S_FALSE)return {};if(FAILED(hr))throw std::runtime_error("Camera device list unavailable");
    std::vector<CaptureDevice> result;ComPtr<IMoniker> moniker;int index=0;
    while(list->Next(1,&moniker,nullptr)==S_OK){
        if(only<0||only==index){
            CaptureDevice d;d.index=index;ComPtr<IPropertyBag> properties;
            if(SUCCEEDED(moniker->BindToStorage(nullptr,nullptr,IID_PPV_ARGS(&properties)))){
                VARIANT name;VariantInit(&name);if(SUCCEEDED(properties->Read(L"FriendlyName",&name,nullptr))&&name.vt==VT_BSTR)d.name=utf8(name.bstrVal);VariantClear(&name);
            }
            try{d.modes=modes(moniker.Get());}catch(const std::exception& e){d.error=e.what();}
            result.push_back(std::move(d));if(only==index)break;
        }
        moniker.Reset();++index;
    }
    return result;
}
}
CaptureMode highest_four_three(const std::vector<CaptureMode>& modes){
    CaptureMode best;
    for(const auto& m:modes){
        if(m.width<640||m.height<480||int64_t(m.width)*3!=int64_t(m.height)*4||!std::isfinite(m.fps)||m.fps<0)continue;
        const auto area=int64_t(m.width)*m.height,bestArea=int64_t(best.width)*best.height;
        if(area>bestArea||(area==bestArea&&((m.fourcc==Mjpg&&best.fourcc!=Mjpg)||
            ((m.fourcc==Mjpg)==(best.fourcc==Mjpg)&&m.fps>best.fps))))best=m;
    }
    if(!best.width)throw std::runtime_error("No advertised 4:3 camera mode at least 640x480; capture blocked");return best;
}
std::vector<CaptureDevice> camera_capabilities(){return enumerate(-1);}
CaptureMode common_capture_mode(const std::vector<CaptureMode>& modes){
    return capture_mode_for_role(modes,0);
}
CaptureMode capture_mode_for_role(const std::vector<CaptureMode>& modes,int role){
    if(role<0||role>2)throw std::runtime_error("Invalid camera role for capture profile");
    const int width=role==1?LEFT_CAPTURE_WIDTH:COMMON_CAPTURE_WIDTH;
    const int height=role==1?LEFT_CAPTURE_HEIGHT:COMMON_CAPTURE_HEIGHT;
    for(const auto& m:modes)if(m.width==width&&m.height==height&&m.fourcc==COMMON_CAPTURE_FOURCC)
        return {width,height,COMMON_CAPTURE_FOURCC,COMMON_CAPTURE_FPS};
    const char* names[]={"TOP","LEFT","RIGHT"};
    throw std::runtime_error(std::string("Required ")+names[role]+" camera mode "+std::to_string(width)+"x"+
        std::to_string(height)+" MJPEG not advertised; capture blocked");
}
CaptureDevice camera_capabilities(int index){
    if(index<0)throw std::runtime_error("Invalid camera index");auto devices=enumerate(index);
    if(devices.empty())throw std::runtime_error("Configured camera index not found: "+std::to_string(index));return devices.front();
}
