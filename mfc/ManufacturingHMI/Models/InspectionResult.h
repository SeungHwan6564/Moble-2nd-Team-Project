#pragma once
#include <afxstr.h>
#include <vector>

struct InspectionResult
{
    CString id, jobId, productType, recipeId, recipeVersion;
    CString topStatus, leftStatus, rightStatus;
    CString finalResult, routeCode, defectText;
    CString dischargeStatus = L"UNCONFIRMED";
    std::vector<CString> defectTypes;
    std::vector<int> missingPins; // Product-level confirmed numbers 1..16.
    bool missingPinsReceived = false; // Empty verified list differs from no field received.
    // Only authoritative storage receipts may change UNKNOWN into a success.
    // A live image, local display or Arduino ACK does not establish persistence.
    CString localImageSaveState = L"UNKNOWN";
    CString serverTransferState = L"UNKNOWN";
    CString databaseSaveState = L"UNKNOWN";
    CString storageReceiptId;
    CString topImageUrl, leftImageUrl, rightImageUrl;
    // Optional validated image metadata. Empty paths mean no local bitmap;
    // render only if the corresponding image inspection ID matches this id.
    // An HTTP URL alone must never be treated as an already received image.
    CString topImageInspectionId, leftImageInspectionId, rightImageInspectionId;
    CString topImagePath, leftImagePath, rightImagePath;
};

struct ProductionSummary
{
    int total = 0;
    int pass = 0;
    int defect = 0;
    int hold = 0;
};
