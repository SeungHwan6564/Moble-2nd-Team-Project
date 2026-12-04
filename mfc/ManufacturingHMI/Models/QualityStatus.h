#pragma once
#include <afxstr.h>
#include <cstdint>
#include <vector>

// Server-owned rates and levels. MFC never derives severity from a rate/count.
enum class QualityLevel { Unavailable, Collecting, Normal, Caution, InspectionRequested };

struct QualityCard
{
    CString code, label, componentType;
    std::uint64_t validCount = 0, defectCount = 0;
    bool hasCounts = false, hasRate = false;
    double rate = 0.0;
    QualityLevel level = QualityLevel::Unavailable;
};

struct QualityNotice
{
    CString id, code, label, componentType, processName;
    CString occurredAt, occurredKst, severity, status, message, checkGuide;
    QualityLevel level = QualityLevel::Unavailable;
    std::uint64_t validCount = 0, defectCount = 0;
    bool hasCounts = false, hasRate = false;
    double rate = 0.0;
};

struct QualityAlertList
{
    std::vector<QualityNotice> items;
    bool atLimit = false;
};

struct QualitySummary
{
    std::vector<QualityCard> cards;
    CString generatedAt;
};

struct QualityAckResponse
{
    bool saved = false;
    CString alertId, status;
};

