#pragma once
#include <afxstr.h>
#include <vector>

struct QualityAlert
{
    CString id, productType, defectType, relatedProcess;
    CString status = L"REQUESTED";
    CString createdAt, inspectionId, note;
    int validCount = 0;
    int defectCount = 0;
    int excludedCount = 0;
    double rate = 0;
    double threshold = 0;
    std::vector<CString> timeline;
};
