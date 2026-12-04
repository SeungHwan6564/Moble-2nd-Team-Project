@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
for %%R in ("%~dp0..\..") do set "SRC=%%~fR"
set "MFC=%SRC%\mfc\ManufacturingHMI"
if not exist "%SRC%\build\environment-checks" mkdir "%SRC%\build\environment-checks"
cd /d "%SRC%\build\environment-checks"
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /MD /D_AFXDLL /D_UNICODE /DUNICODE /I "%MFC%" /Fe:environment_control_check.exe "%SRC%\tests\integration\environment_control_check.cpp" "%MFC%\Core\CDataManager.cpp" "%MFC%\Core\CQualityMonitor.cpp" "%MFC%\EnvironmentMonitoring\CEnvironmentData.cpp" "%MFC%\Core\COperatorManagement.cpp" "%MFC%\Core\CCommandManager.cpp" "%MFC%\Core\COperatorSequence.cpp" "%MFC%\Communication\CSerialManager.cpp" "%MFC%\Communication\CMegaBenchProtocol.cpp" "%MFC%\Communication\CInspectionParser.cpp" /link /SUBSYSTEM:CONSOLE
if errorlevel 1 exit /b 1
environment_control_check.exe
exit /b %errorlevel%
