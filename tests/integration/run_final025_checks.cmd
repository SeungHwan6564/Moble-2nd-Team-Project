@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
for %%R in ("%~dp0..\..") do set "SRC=%%~fR"
set "MFC=%SRC%\mfc\ManufacturingHMI"
if not exist "%SRC%\build\final025-checks" mkdir "%SRC%\build\final025-checks"
cd /d "%SRC%\build\final025-checks"
cl /nologo /Zi /std:c++17 /EHsc /W4 /utf-8 /MD /D_AFXDLL /D_UNICODE /DUNICODE /I "%MFC%" /I "%SRC%\integration\pc\include" /Fe:final025_work_check.exe "%SRC%\tests\integration\final025_work_check.cpp" "%MFC%\Core\CDataManager.cpp" "%MFC%\Core\CQualityMonitor.cpp" "%MFC%\EnvironmentMonitoring\CEnvironmentData.cpp" "%MFC%\Core\COperatorManagement.cpp" "%MFC%\Core\CCommandManager.cpp" "%MFC%\Core\COperatorSequence.cpp" "%MFC%\Core\CVisionIntegration.cpp" "%MFC%\Communication\CWorkOrderClient.cpp" "%MFC%\Communication\CApiClient.cpp" "%MFC%\Communication\CSerialManager.cpp" "%MFC%\Communication\CMegaBenchProtocol.cpp" "%MFC%\Communication\CInspectionParser.cpp" "%MFC%\Communication\CInspectionReader.cpp" /link /DEBUG /MAP:final025.map /SUBSYSTEM:CONSOLE "%SRC%\build\pc\Release\pc_integration.lib" "C:\opencv\build\x64\vc16\lib\opencv_world4130.lib" winhttp.lib bcrypt.lib ole32.lib
if errorlevel 1 exit /b 1
set "PATH=C:\opencv\build\x64\vc16\bin;%PATH%"
final025_work_check.exe "%SRC%" "%~1"
exit /b %errorlevel%
