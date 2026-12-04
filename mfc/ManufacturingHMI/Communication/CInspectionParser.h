#pragma once
#include "../Models/ApiInspection.h"

// UTF-16 input after the HTTP layer's strict UTF-8 conversion. On failure,
// output is unchanged, so a partially parsed product can never reach the UI.
bool ParseInspectionJson(const CString& json, ApiInspectionSnapshot& output, CString& error);
CString ApiJudgmentLabel(const ApiInspectionSnapshot& inspection);
CString ApiCameraStatusLabel(const CString& status);
CString ApiDefectLabel(const CString& code);
// Only the server's public top-level code/message, never arbitrary error bodies.
CString ApiServerErrorLabel(const CString& json);
CString ApiServerErrorCode(const CString& json);
