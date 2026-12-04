#pragma once
#include <afxwin.h>
#include <cstdint>
#include <memory>
#include <vector>

// Latest live frame from the capture module, not a product judgement.
// The capture module owns the device; it shares an immutable encoded image
// (JPEG/PNG) with AI and HMI. A worker must post to the UI thread before publish.
// Overlay rectangles use source-image pixel coordinates. They may change on
// every frame and never imply a confirmed inspection or an output command.
struct CameraFrameSnapshot
{
    CString channel; // TOP / LEFT / RIGHT
    std::uint64_t sequence = 0;
    ULONGLONG receivedTick = 0; // Local monotonic receive time, not wall time.
    bool connected = false;
    bool demo = false;
    CString processingState = L"DISCONNECTED";
    std::shared_ptr<const std::vector<BYTE>> encodedImage;
    std::vector<CRect> overlays;
};
