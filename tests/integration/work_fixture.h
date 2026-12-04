#pragma once
#include <filesystem>
// Explicit mock operational input for device-free unit/UI tests only.
// Actual HTTP integration tests must use the server-returned ServerWorkOrder instead.
inline void BindMockWork(CDataManager& data,const std::filesystem::path& root,const CString& product=L"MCP3008"){
    data.LoadLocalWorkRecipes((root/"integration/pc/config/work_recipes.ini").c_str());
    data.visionModelVersion=L"YOLO26n-28aeacd-20261021";
    data.visionCriteriaVersion=L"whole-product-4classes-conf060-qualified-v2";
    data.ConnectWorkOrders(L"http://127.0.0.1:1",1);
    WorkOrderEvent e;e.generation=1;e.sequence=1;e.success=e.found=true;e.operation=L"CURRENT";
    e.work.id=701;e.work.name=L"Explicit unit fixture";e.work.status=L"RUNNING";
    e.work.recipeToken=product==L"MIXED"?L"MIXED_AUTO@qualified-v2":product==L"MCP3008"?L"MCP_TOP_SIDE@qualified-v2":L"CAM_TOP@qualified-v2";
    e.work.startedAt=e.work.createdAt=L"2026-10-22T00:00:00Z";
    data.ApplyWorkOrderEvent(e,GetTickCount64());
}
