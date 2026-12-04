#pragma once

#include <filesystem>
#include <string>
#include <system_error>

// Called only by the real application entry point. Device-free test hosts do
// not opt into live cameras merely by constructing a dialog or vision adapter.
namespace hmi_startup {
inline bool ApplyDefaultPipelineConfiguration(
    const std::filesystem::path& executableFile, std::wstring& error)
{
    error.clear();
    // Explicit launch/test configuration takes precedence, including Enabled=0.
    if (::GetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG", nullptr, 0) != 0)
        return true;

    const auto config = executableFile.parent_path() / L"ManufacturingHMI.ini";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(config, ec)) {
        error = L"기본 카메라 설정 파일을 찾거나 읽을 수 없습니다.\n" +
            config.wstring() + L"\n실행 파일과 함께 제공된 ManufacturingHMI.ini를 확인해 주세요.";
        return false;
    }
    // Process-local only: no persistent Windows environment or registry change.
    if (!::SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG", config.c_str())) {
        error = L"카메라 시작 설정을 적용하지 못했습니다. Windows 오류: " +
            std::to_wstring(::GetLastError());
        return false;
    }
    return true;
}
} // namespace hmi_startup
