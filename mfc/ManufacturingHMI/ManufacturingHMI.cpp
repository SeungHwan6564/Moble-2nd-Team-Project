#include "pch.h"
#include "ManufacturingHMI.h"
#include "ManufacturingHMIDlg.h"
#ifdef MOBLE_PC_INTEGRATION
#include "Core/CStartupConfiguration.h"
#endif

BEGIN_MESSAGE_MAP(CManufacturingHMIApp, CWinApp)
END_MESSAGE_MAP()

CManufacturingHMIApp theApp;
CManufacturingHMIApp::CManufacturingHMIApp() {}

BOOL CManufacturingHMIApp::InitInstance()
{
    INITCOMMONCONTROLSEX controls{sizeof(INITCOMMONCONTROLSEX), ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&controls);
    CWinApp::InitInstance();
    SetRegistryKey(L"MobleTeam");
    AfxEnableControlContainer();
#ifdef MOBLE_PC_INTEGRATION
    // Resolve from the EXE, never from Explorer's or a shortcut's working folder.
    wchar_t executableFile[32768]{};
    const DWORD length = ::GetModuleFileNameW(nullptr, executableFile, _countof(executableFile));
    std::wstring startupError;
    if (length == 0 || length >= _countof(executableFile))
        startupError = L"프로그램 위치를 확인하지 못해 기본 카메라 설정을 적용할 수 없습니다.";
    else
        hmi_startup::ApplyDefaultPipelineConfiguration(executableFile, startupError);
    if (!startupError.empty())
        AfxMessageBox(startupError.c_str(), MB_OK | MB_ICONWARNING);
#endif
    CManufacturingHMIDlg dialog;
    m_pMainWnd = &dialog;
    dialog.DoModal();
    return FALSE;
}
