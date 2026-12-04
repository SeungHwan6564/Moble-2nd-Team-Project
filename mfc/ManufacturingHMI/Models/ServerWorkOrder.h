#pragma once
#include <afxstr.h>
#include <cstdint>

// Server fields only. Product/recipe catalog and machine state are not API fields.
struct ServerWorkOrder {
    int id=0;
    CString name, recipeToken, status, startedAt, endedAt, createdAt;
};
struct WorkOrderEvent {
    std::uint64_t generation=0, sequence=0;
    ULONGLONG receivedTick=0; // Worker receipt time; pumping an old event must not refresh it.
    CString operation, error;
    bool success=false, found=false, mutation=false;
    ServerWorkOrder work;
};
struct WorkBinding {
    ServerWorkOrder server;
    CString baseUrl, error=L"서버 작업 미확인";
    std::uint64_t generation=0, sequence=0, revision=0;
    ULONGLONG receivedTick=0;
    bool fresh=false, pending=false;
};
struct InspectionWorkBinding {
    int id=0;
    CString product, recipeToken, modelVersion, criteriaVersion, baseUrl;
    std::uint64_t revision=0;
};
struct WorkStorageRecord {
    int workId=0;
    CString inspectionId,requestId,dbPassageId,outcome;
};
