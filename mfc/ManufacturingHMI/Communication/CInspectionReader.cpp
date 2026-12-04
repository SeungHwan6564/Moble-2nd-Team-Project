#include "pch.h"
#include "CInspectionReader.h"
#include "CApiClient.h"
#include "CInspectionParser.h"
#include <atlbase.h>
#include <atlimage.h>
#include <wincodec.h>
#include <chrono>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace
{
    bool SameProduct(const ApiInspectionSnapshot& current, const ApiInspectionSnapshot& previous)
    {
        return current.dataSource == previous.dataSource && current.inspectionId == previous.inspectionId &&
            current.passageId == previous.passageId && current.componentType == previous.componentType;
    }

    bool SameImageMetadata(const ApiCameraResult& current, const ApiCameraResult& previous)
    {
        return current.role == previous.role && current.status == previous.status &&
            current.imageUrl == previous.imageUrl && current.inspectedAt == previous.inspectedAt &&
            current.reason == previous.reason && current.missingPins == previous.missingPins &&
            current.defectCodes == previous.defectCodes;
    }

    // A successful download is not yet a usable image. Inspect dimensions before
    // allocating a decoded bitmap, then fully decode on this HTTP worker. Only
    // verified bytes may replace the last good photograph in a channel.
    bool DecodableImage(const std::vector<BYTE>& bytes)
    {
        if (bytes.empty() || bytes.size() > 24u * 1024u * 1024u) return false;
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        struct Apartment
        {
            HRESULT result;
            ~Apartment() { if (SUCCEEDED(result)) CoUninitialize(); }
        } apartment{ initialized };
        if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return false;
        CComPtr<IWICImagingFactory> factory;
        if (FAILED(factory.CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER))) return false;
        const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes.size());
        if (!memory) return false;
        void* target = GlobalLock(memory);
        if (!target) { GlobalFree(memory); return false; }
        memcpy(target, bytes.data(), bytes.size()); GlobalUnlock(memory);
        CComPtr<IStream> stream;
        if (FAILED(CreateStreamOnHGlobal(memory, TRUE, &stream))) { GlobalFree(memory); return false; }
        UINT width = 0, height = 0;
        {
            CComPtr<IWICBitmapDecoder> decoder;
            if (FAILED(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder))) return false;
            GUID format{};
            if (FAILED(decoder->GetContainerFormat(&format)) ||
                (format != GUID_ContainerFormatBmp && format != GUID_ContainerFormatJpeg && format != GUID_ContainerFormatPng)) return false;
            CComPtr<IWICBitmapFrameDecode> frame;
            if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) ||
                !width || !height || width > 8192 || height > 8192 ||
                static_cast<std::uint64_t>(width) * height > 16u * 1024u * 1024u) return false;
        }
        LARGE_INTEGER start{};
        if (FAILED(stream->Seek(start, STREAM_SEEK_SET, nullptr))) return false;
        CImage image;
        return SUCCEEDED(image.Load(stream)) && !image.IsNull() &&
            image.GetWidth() == static_cast<int>(width) && image.GetHeight() == static_cast<int>(height);
    }
}

CInspectionReader::~CInspectionReader()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_terminate = true; m_enabled = false;
        if (m_config.cancelled) m_config.cancelled->store(true);
        m_inbox.clear();
    }
    m_wake.notify_all();
    if (m_worker.joinable()) m_worker.join();
}

std::uint64_t CInspectionReader::Start(const CString& base, const CString& path,bool once,bool healthOnly,std::shared_ptr<const ApiInspectionSnapshot> seed)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_config.cancelled) m_config.cancelled->store(true);
    m_config = {base, path, once,healthOnly,++m_generation, std::make_shared<std::atomic_bool>(false),std::move(seed)};
    m_enabled = true; m_inbox.clear();
    if (!m_worker.joinable()) m_worker = std::thread(&CInspectionReader::Run, this);
    m_wake.notify_all();
    return m_generation;
}

std::uint64_t CInspectionReader::Start(const CString& base,std::int64_t passageId)
{
    if(passageId<=0){
        const auto generation=Stop();std::lock_guard<std::mutex> lock(m_mutex);
        ApiReadEvent event;event.generation=generation;event.error=L"회차 ID는 양의 정수여야 합니다.";
        m_inbox.push_back(std::move(event));return generation;
    }
    CString path;path.Format(L"/api/v1/mfc/inspections/%lld",static_cast<long long>(passageId));
    return Start(base,path);
}

std::uint64_t CInspectionReader::Stop()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_config.cancelled) m_config.cancelled->store(true);
    m_enabled = false; m_inbox.clear(); ++m_generation;
    m_wake.notify_all();
    return m_generation;
}

bool CInspectionReader::TryPop(ApiReadEvent& event)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_inbox.empty()) return false;
    event = std::move(m_inbox.front()); m_inbox.pop_front(); return true;
}

void CInspectionReader::Emit(const RequestConfig& config, ApiReadEvent event)
{
    if (config.cancelled->load()) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_enabled || m_terminate || m_generation != config.generation) return;
    event.generation = config.generation;
    // A UI that is temporarily busy only needs the latest cycle, never a backlog.
    if (!m_inbox.empty() && m_inbox.back().requestSequence != event.requestSequence) m_inbox.clear();
    m_inbox.push_back(std::move(event));
}

void CInspectionReader::Run()
{
    std::unique_lock<std::mutex> lock(m_mutex);
    while (!m_terminate)
    {
        m_wake.wait(lock, [&] { return m_terminate || m_enabled; });
        if (m_terminate) break;
        const RequestConfig config = m_config;
        const auto sequence = ++m_sequence;
        m_busy.store(true);
        lock.unlock();
        try { ReadCycle(config, sequence); }
        catch (...)
        {
            ApiReadEvent event; event.requestSequence = sequence;
            event.error = L"검사 결과 수신 중 내부 오류 · 최신 정보 확인 불가";
            Emit(config, std::move(event));
        }
        m_busy.store(false);
        lock.lock();
        if(config.once&&m_generation==config.generation)m_enabled=false;
        m_wake.wait_for(lock, std::chrono::seconds(1), [&] {
            return m_terminate || !m_enabled || m_generation != config.generation;
        });
    }
    m_busy.store(false);
}

void CInspectionReader::ReadCycle(const RequestConfig& config, std::uint64_t sequence)
{
    if (m_cachedGeneration != config.generation)
    {
        m_cachedGeneration = config.generation;
        m_cachedInspection = config.seed ? std::make_shared<ApiInspectionSnapshot>(*config.seed) : nullptr;
    }
    const auto previous = m_cachedInspection;
    // A transient failure keeps this generation's last confirmed images. A new
    // product/changed channel below still cannot borrow another binding's bytes.
    CApiClient client; client.SetBaseUrl(config.base);
    const auto eventFor = [&](ApiReadEvent::Kind kind, const ApiResponse& response)
    {
        ApiReadEvent event; event.kind = kind; event.requestSequence = sequence;
        event.success = response.success; event.httpStatus = response.statusCode;
        event.transportError = response.transportError;
        event.error = response.error; return event;
    };
    const auto health = client.CheckHealth(config.cancelled.get());
    Emit(config, eventFor(ApiReadEvent::Kind::Health, health));
    if (!health.success || config.cancelled->load()||config.healthOnly) return;
    const auto response = client.Get(config.path, config.cancelled.get());
    if (config.cancelled->load()) return;
    if (!response.success)
    {
        const CString code=ApiServerErrorCode(response.body);
        const bool empty = response.statusCode == 404 && (code==L"NO_INSPECTIONS" ||
            (config.path!=LatestPath&&code==L"PASSAGE_NOT_FOUND"));
        if (empty) m_cachedInspection.reset();
        Emit(config, eventFor(empty ? ApiReadEvent::Kind::NoInspection : ApiReadEvent::Kind::Failure, response));
        return;
    }
    ApiInspectionSnapshot snapshot; CString error;
    if (!ParseInspectionJson(response.body, snapshot, error))
    {
        auto event = eventFor(ApiReadEvent::Kind::Failure, response);
        event.success = false; event.error = L"검사 응답 형식 오류 · " + error;
        Emit(config, std::move(event)); return;
    }
    const CString demoPrefix = L"/api/v1/mfc/demo/inspections/";
    const bool demoPath = config.path.Left(demoPrefix.GetLength()) == demoPrefix;
    if ((demoPath && snapshot.dataSource != L"DEMO") || (!demoPath && snapshot.dataSource != L"DATABASE"))
    {
        auto event = eventFor(ApiReadEvent::Kind::Failure, response);
        event.success = false; event.error = L"조회 경로와 data_source가 다릅니다. 시험 / 실제 응답을 확인해 주세요.";
        Emit(config, std::move(event)); return;
    }
    const CString databasePrefix = L"/api/v1/mfc/inspections/";
    if (config.path.Left(databasePrefix.GetLength()) == databasePrefix &&
        config.path.Mid(databasePrefix.GetLength()) != L"latest")
    {
        const CString idText = config.path.Mid(databasePrefix.GetLength());
        wchar_t* end = nullptr;
        const auto requestedId = _wcstoi64(idText, &end, 10);
        if (idText.IsEmpty() || !end || *end || requestedId <= 0 ||
            !snapshot.passageId || *snapshot.passageId != requestedId)
        {
            auto event = eventFor(ApiReadEvent::Kind::Failure, response);
            event.success = false; event.error = L"요청한 회차와 응답 passage_id가 다릅니다. 현재 결과로 표시하지 않습니다.";
            Emit(config, std::move(event)); return;
        }
    }
    for (size_t i = 0; i < snapshot.cameras.size(); ++i)
    {
        auto& camera = snapshot.cameras[i];
        camera.imageBytes.reset(); camera.imageError.Empty(); camera.imageTransportError = 0;
        if (camera.status == L"NOT_REQUIRED") camera.imageState = L"NOT_REQUIRED";
        else if (camera.status == L"PENDING") camera.imageState = L"WAITING";
        else if (camera.status == L"ERROR") { camera.imageState = L"ERROR"; camera.imageError = camera.reason; }
        else if (camera.imageUrl.IsEmpty()) camera.imageState = L"NONE";
        else camera.imageState = L"WAITING";
        if (previous && SameProduct(snapshot, *previous) && !camera.imageUrl.IsEmpty() &&
            camera.status != L"PENDING" && camera.status != L"NOT_REQUIRED" && camera.status != L"ERROR")
        {
            const auto& oldCamera = previous->cameras[i];
            if (SameImageMetadata(camera, oldCamera) && oldCamera.imageBytes)
            {
                camera.imageState = oldCamera.imageState;
                camera.imageBytes = oldCamera.imageBytes;
                camera.imageError = oldCamera.imageError;
                camera.imageTransportError = oldCamera.imageTransportError;
            }
        }
    }
    auto inspection = eventFor(ApiReadEvent::Kind::Inspection, response);
    inspection.inspection = std::make_shared<const ApiInspectionSnapshot>(snapshot);
    // A new product or changed channel is empty immediately. Unchanged channels
    // of this same product remain visible while their images are revalidated.
    Emit(config, std::move(inspection));
    for (auto& camera : snapshot.cameras)
    {
        if (config.cancelled->load()) return;
        if (camera.imageUrl.IsEmpty() || camera.status == L"PENDING" || camera.status == L"NOT_REQUIRED" || camera.status == L"ERROR") continue;
        auto image = client.GetBinary(camera.imageUrl, config.cancelled.get());
        if (config.cancelled->load()) return;
        const bool unchangedBytes = image.success && camera.imageBytes && *camera.imageBytes == image.bytes;
        if (image.success && (unchangedBytes || DecodableImage(image.bytes)))
        {
            camera.imageState = L"READY";
            camera.imageError.Empty(); camera.imageTransportError = 0;
            // URLs are still fetched every cycle: a server may update bytes at
            // the same URL. Reuse the allocation only when the bytes match too.
            if (!camera.imageBytes || *camera.imageBytes != image.bytes)
                camera.imageBytes = std::make_shared<const std::vector<BYTE>>(std::move(image.bytes));
        }
        else
        {
            // Matching prior bytes remain visible as a last good image, with the
            // failure state intact. They are retried next cycle, never marked READY.
            camera.imageTransportError = image.transportError;
            camera.imageState = image.statusCode == 404 ? L"MISSING" : L"ERROR";
            camera.imageError = image.success ? CString(L"이미지 디코딩 실패") :
                image.statusCode == 404 ? CString(L"이미지 없음 (HTTP 404)") : image.error;
        }
    }
    auto images = eventFor(ApiReadEvent::Kind::Images, response);
    images.inspection = std::make_shared<const ApiInspectionSnapshot>(std::move(snapshot));
    if (!config.cancelled->load()) m_cachedInspection = images.inspection;
    Emit(config, std::move(images));
}
