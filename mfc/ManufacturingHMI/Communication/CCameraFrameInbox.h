#pragma once
#include "../Models/CameraFrame.h"
#include "../Core/CDataManager.h"
#include <array>
#include <mutex>
#include <optional>

// Capture-worker -> UI handoff: one newest frame per camera, never a playback
// backlog. The capture owner supplies immutable JPEG/PNG/BMP bytes and sequence
// numbers monotonic for the application session. No camera or UI is opened here.
class CCameraFrameInbox
{
public:
    bool Publish(const CameraFrameSnapshot& input)
    {
        const int channel = ChannelIndex(input.channel);
        if (channel < 0 || input.sequence == 0 || input.receivedTick == 0) return false;
        if (input.connected && (!input.encodedImage || input.encodedImage->empty()
            || input.encodedImage->size() > 24u * 1024u * 1024u || input.overlays.size() > 4096)) return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_closed) return false;
        const auto index = static_cast<size_t>(channel);
        if (input.sequence <= m_sequences[index] || input.receivedTick < m_ticks[index]) return false;
        CameraFrameSnapshot frame = input;
        if (!frame.connected)
        {
            frame.encodedImage.reset(); frame.overlays.clear(); frame.demo = false;
            frame.processingState = L"DISCONNECTED";
        }
        m_sequences[index] = frame.sequence;
        m_ticks[index] = frame.receivedTick;
        m_latest[index] = std::move(frame);
        return true;
    }

    // UI thread only: drain into PublishCameraFrame, or DisconnectCamera when
    // connected=false. Taking a frame does not reset its sequence watermark.
    bool TryPop(CameraFrameSnapshot& frame)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& pending : m_latest)
        {
            if (!pending) continue;
            frame = std::move(*pending); pending.reset(); return true;
        }
        return false;
    }

    // Call on the UI thread (main timer or visible preview timer).
    size_t DrainTo(CDataManager& data)
    {
        std::array<std::optional<CameraFrameSnapshot>, 3> batch;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            batch.swap(m_latest);
        }
        size_t count = 0;
        for (const auto& pending : batch)
        {
            if (!pending) continue;
            const auto& frame = *pending;
            if (frame.connected) data.PublishCameraFrame(frame);
            else data.DisconnectCamera(frame.channel);
            ++count;
        }
        return count;
    }

    // The owner closes the inbox before destroying its UI-owned data. Capture
    // adapters may retain a shared_ptr; late frames are rejected safely.
    void Close()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_closed = true;
        for (auto& frame : m_latest) frame.reset();
    }
private:
    static int ChannelIndex(const CString& channel)
    {
        if (channel == L"TOP") return 0;
        if (channel == L"LEFT") return 1;
        if (channel == L"RIGHT") return 2;
        return -1;
    }
    std::mutex m_mutex;
    bool m_closed = false;
    std::array<std::optional<CameraFrameSnapshot>, 3> m_latest;
    std::array<std::uint64_t, 3> m_sequences{};
    std::array<ULONGLONG, 3> m_ticks{};
};
