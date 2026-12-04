#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "Core/CStartupConfiguration.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;
int checks = 0;
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
    ++checks;
}
std::wstring configEnvironment() {
    wchar_t value[32768]{};
    ::GetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG", value, _countof(value));
    return value;
}
struct RestoreEnvironment {
    std::wstring old = configEnvironment();
    ~RestoreEnvironment() {
        ::SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG", old.empty() ? nullptr : old.c_str());
    }
};

int wmain(int argc, wchar_t** argv) {
    RestoreEnvironment restore;
    const auto initialDirectory = fs::current_path();
    const auto fixture = initialDirectory / (L"startup-fixture-" + std::to_wstring(::GetCurrentProcessId()) +
        L"-" + std::to_wstring(::GetTickCount64()));
    bool fixtureCreated = false;
    int result = 0;
    try {
        check(argc == 2, "repository argument required");
        const fs::path repo = fs::absolute(argv[1]);
        const auto output = fixture / L"실행 파일 폴더";
        const auto other = fixture / L"다른 작업 폴더";
        check(!fs::exists(fixture), "fixture must be new");
        fs::create_directories(output);
        fixtureCreated = true;
        fs::create_directories(other);
        const auto exe = output / L"ManufacturingHMI.exe";
        const auto ini = output / L"ManufacturingHMI.ini";
        const auto source = repo / L"integration/pc/config/mfc.default.ini";
        check(fs::is_regular_file(source), "default source exists");
        fs::copy_file(source, ini);
        fs::current_path(other);
        ::SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG", nullptr);
        std::wstring error = L"old error";
        check(hmi_startup::ApplyDefaultPipelineConfiguration(exe, error), "EXE default accepted");
        check(error.empty(), "success clears error");
        check(configEnvironment() == ini.wstring(), "EXE directory selected independently of CWD");
        check(configEnvironment().find(L"실행 파일 폴더") != std::wstring::npos, "Unicode and spaces retained");

        const auto disabled = other / L"disabled.ini";
        std::ofstream(disabled) << "[Integration]\nEnabled=0\n";
        ::SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG", disabled.c_str());
        check(hmi_startup::ApplyDefaultPipelineConfiguration(exe, error), "explicit disabled configuration accepted");
        check(configEnvironment() == disabled.wstring(), "explicit disabled configuration never replaced");
        check(::GetPrivateProfileIntW(L"Integration", L"Enabled", -1, configEnvironment().c_str()) == 0,
              "disabled remains disabled");

        const auto missingOverride = other / L"missing.ini";
        ::SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG", missingOverride.c_str());
        check(hmi_startup::ApplyDefaultPipelineConfiguration(exe, error), "explicit path retains existing adapter validation");
        check(configEnvironment() == missingOverride.wstring(), "missing explicit config cannot fall back to live cameras");

        ::SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG", nullptr);
        const auto missingExe = other / L"ManufacturingHMI.exe";
        check(!hmi_startup::ApplyDefaultPipelineConfiguration(missingExe, error), "missing default reported");
        check(error.find((other / L"ManufacturingHMI.ini").wstring()) != std::wstring::npos,
              "missing default error identifies exact path");
        check(configEnvironment().empty(), "missing default does not enable camera configuration");

        for (const auto& deployment : {repo / L"integration/pc/config", repo / L"mfc/x64/Release", repo / L"mfc/x64/Debug"}) {
            const auto file = deployment / (deployment.filename() == L"config" ? L"mfc.default.ini" : L"ManufacturingHMI.ini");
            check(fs::is_regular_file(file), "source/Release/Debug INI exists");
            check(::GetPrivateProfileIntW(L"Integration", L"Enabled", 0, file.c_str()) == 1, "vision enabled");
            const auto apiEnabled = ::GetPrivateProfileIntW(L"Integration", L"ApiEnabled", 2, file.c_str());
            if (deployment.filename() == L"config")
                check(apiEnabled == 0, "factory template never enables inspection upload");
            else
                check(apiEnabled == 0 || apiEnabled == 1, "existing deployed upload choice retained; test does not start adapter");
            check(::GetPrivateProfileIntW(L"Integration", L"CamerasConfirmed", 0, file.c_str()) == 1, "existing mapping selected");
            check(::GetPrivateProfileIntW(L"Integration", L"TopDevice", -1, file.c_str()) == 0, "TOP0");
            check(::GetPrivateProfileIntW(L"Integration", L"LeftDevice", -1, file.c_str()) == 1, "LEFT1");
            check(::GetPrivateProfileIntW(L"Integration", L"RightDevice", -1, file.c_str()) == 2, "RIGHT2");
            wchar_t value[1024]{};
            ::GetPrivateProfileStringW(L"Integration", L"Mode", L"", value, _countof(value), file.c_str());
            check(std::wstring(value) == L"live", "live camera mode");
            ::GetPrivateProfileStringW(L"Integration", L"Root", L"", value, _countof(value), file.c_str());
            const auto root = fs::weakly_canonical(deployment / value);
            check(root == fs::weakly_canonical(repo), "source and deployed INIs resolve project root");
            ::GetPrivateProfileStringW(L"Integration", L"ModelConfig", L"", value, _countof(value), file.c_str());
            check(fs::is_regular_file(root / value), "existing model configuration resolves");
            ::GetPrivateProfileStringW(L"Integration", L"RecipeCatalog", L"", value, _countof(value), file.c_str());
            check(fs::is_regular_file(root / value), "existing recipe catalog resolves");
        }
        std::cout << "PASS startup configuration: " << checks << " checks; no dialogs, cameras, COM or API opened\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL startup configuration after " << checks << " checks: " << e.what() << '\n';
        result = 1;
    }
    fs::current_path(initialDirectory);
    // Only this process's explicitly-created fixture is removed.
    if (fixtureCreated && fs::weakly_canonical(fixture).parent_path() == fs::weakly_canonical(initialDirectory))
        fs::remove_all(fixture);
    return result;
}
