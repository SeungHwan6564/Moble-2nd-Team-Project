#pragma once
#include "../Models/CameraFrame.h"
#include <atlbase.h>
#include <atlimage.h>
#include <wincodec.h>
#include <array>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

// Validates received image bytes; never opens a camera or calls a UI object.
// One worker and one replaceable pending sample per channel bound the backlog.
class CCameraStatusProbe
{
public:
    struct Result
    {
        std::uint64_t sequence = 0;
        ULONGLONG receivedTick = 0;
        bool decoded = false;
    };
    CCameraStatusProbe() = default;
    CCameraStatusProbe(const CCameraStatusProbe&) = delete;
    CCameraStatusProbe& operator=(const CCameraStatusProbe&) = delete;
    ~CCameraStatusProbe()
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_stopping = true;
            for (auto& pending : m_pending) pending.reset();
        }
        m_ready.notify_one();
        if (m_worker.joinable()) m_worker.join();
    }

    bool Submit(size_t channel, const CameraFrameSnapshot& frame)
    {
        if (channel >= 3) return false;
        const wchar_t* channels[] = {L"TOP", L"LEFT", L"RIGHT"};
        if (frame.channel != channels[channel] || !frame.connected || frame.demo || !frame.sequence || !frame.receivedTick
            || !frame.encodedImage || frame.encodedImage->empty()
            || frame.encodedImage->size() > MaxBytes)
        { Reset(channel); return false; }
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_stopping) return false;
        auto& key = m_lastSubmitted[channel];
        if (frame.sequence == key.sequence)
            return frame.receivedTick == key.receivedTick && key.bytes.lock() == frame.encodedImage;
        if (frame.sequence < key.sequence || frame.receivedTick < key.receivedTick) return false;
        if (!m_worker.joinable())
        {
            try { m_worker = std::thread([this] { Run(); }); }
            catch (...) { return false; }
        }
        key = {frame.sequence, frame.receivedTick, frame.encodedImage};
        m_pending[channel] = Job{channel, m_generation[channel], frame.sequence,
            frame.receivedTick, frame.encodedImage};
        m_ready.notify_one();
        return true;
    }

    void Reset(size_t channel)
    {
        if (channel >= 3) return;
        std::lock_guard<std::mutex> lock(m_mutex);
        ++m_generation[channel];
        m_pending[channel].reset(); m_lastSubmitted[channel] = {}; m_results[channel] = {};
    }

    Result Get(size_t channel) const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return channel < 3 ? m_results[channel] : Result{};
    }

private:
    static constexpr size_t MaxBytes = 24u * 1024u * 1024u;
    struct Key
    {
        std::uint64_t sequence = 0;
        ULONGLONG receivedTick = 0;
        std::weak_ptr<const std::vector<BYTE>> bytes;
    };
    struct Job
    {
        size_t channel;
        std::uint64_t generation, sequence;
        ULONGLONG receivedTick;
        std::shared_ptr<const std::vector<BYTE>> bytes;
    };
    mutable std::mutex m_mutex;
    std::condition_variable m_ready;
    std::thread m_worker;
    bool m_stopping = false;
    size_t m_next = 0;
    std::array<std::optional<Job>, 3> m_pending;
    std::array<Key, 3> m_lastSubmitted;
    std::array<Result, 3> m_results;
    std::array<std::uint64_t, 3> m_generation{1, 1, 1};

    bool HasPending() const
    {
        for (const auto& pending : m_pending) if (pending) return true;
        return false;
    }

    static bool Decode(IWICImagingFactory* factory, const std::shared_ptr<const std::vector<BYTE>>& bytes)
    {
        if (!factory || !bytes || bytes->empty() || bytes->size() > MaxBytes) return false;
        const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes->size());
        if (!memory) return false;
        void* target = GlobalLock(memory);
        if (!target) { GlobalFree(memory); return false; }
        memcpy(target, bytes->data(), bytes->size()); GlobalUnlock(memory);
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
            if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height))) return false;
            if (!width || !height || width > 8192 || height > 8192
                || static_cast<std::uint64_t>(width) * height > 16u * 1024u * 1024u) return false;
        }
        LARGE_INTEGER start{};
        if (FAILED(stream->Seek(start, STREAM_SEEK_SET, nullptr))) return false;
        CImage image;
        return SUCCEEDED(image.Load(stream)) && !image.IsNull()
            && image.GetWidth() == static_cast<int>(width) && image.GetHeight() == static_cast<int>(height);
    }

    void Run()
    {
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        {
            CComPtr<IWICImagingFactory> factory;
            if (SUCCEEDED(initialized)) factory.CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER);
            for (;;)
            {
                std::optional<Job> job;
                {
                    std::unique_lock<std::mutex> lock(m_mutex);
                    m_ready.wait(lock, [this] { return m_stopping || HasPending(); });
                    if (m_stopping) break;
                    for (size_t offset = 0; offset < 3; ++offset)
                    {
                        const size_t channel = (m_next + offset) % 3;
                        if (!m_pending[channel]) continue;
                        job = std::move(m_pending[channel]); m_pending[channel].reset();
                        m_next = (channel + 1) % 3; break;
                    }
                }
                bool decoded = false;
                try { decoded = job && Decode(factory, job->bytes); }
                catch (CException* error) { error->Delete(); }
                catch (...) {}
                if (!job) continue;
                std::lock_guard<std::mutex> lock(m_mutex);
                if (!m_stopping && job->generation == m_generation[job->channel]
                    && job->sequence >= m_results[job->channel].sequence)
                    m_results[job->channel] = {job->sequence, job->receivedTick, decoded};
            }
        }
        if (SUCCEEDED(initialized)) CoUninitialize();
    }
};
