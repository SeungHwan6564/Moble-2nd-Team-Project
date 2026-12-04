#pragma once
#include "ApiInspection.h"
#include "../Communication/CMegaBenchProtocol.h"

// UI-thread snapshot of one MCU passage. Never a DB/MCU result receipt.
struct CurrentInspectionState
{
    bool hasContext = false;
    bool stale = false;
    MegaRequestContext context;
    int serverWorkOrderId=0;
    int candidateWorkOrderId=0;
    CString localRecipeToken;
    CString workRecipeToken; // Server work scope is distinct from applied product recipe.
    CString phase = L"IDLE";
    CString stateText = L"검사 요청 대기";
    std::shared_ptr<const ApiInspectionSnapshot> inspection;
};
