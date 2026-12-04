#pragma once
#include <afxwin.h>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

// ASP.NET Core read contract. It is independent of MCU state and live cameras.
struct ApiCameraResult
{
    CString role, status = L"PENDING", imageUrl, inspectedAt, reason;
    std::vector<int> missingPins;
    std::vector<CString> defectCodes;
    CString imageState = L"WAITING"; // WAITING/READY/NONE/NOT_REQUIRED/ERROR/MISSING
    CString imageError;
    DWORD imageTransportError = 0; // Image GET transport failure; HTTP errors remain separate.
    std::shared_ptr<const std::vector<BYTE>> imageBytes;
};

struct ApiInspectionSnapshot
{
    CString dataSource, inspectionId, componentType, executionStatus, finalJudgment;
    std::optional<std::int64_t> passageId;
    std::array<ApiCameraResult, 3> cameras;
    ApiInspectionSnapshot()
    {
        cameras[0].role = L"TOP"; cameras[1].role = L"LEFT"; cameras[2].role = L"RIGHT";
    }
};

struct ApiReadEvent
{
    enum class Kind { Health, Inspection, Images, Failure, NoInspection };
    Kind kind = Kind::Failure;
    std::uint64_t generation = 0, requestSequence = 0;
    bool success = false;
    int httpStatus = 0;
    DWORD transportError = 0; // WinHTTP/Windows failure; separate from HTTP status and inspection FAULT.
    CString error;
    std::shared_ptr<const ApiInspectionSnapshot> inspection;
};
