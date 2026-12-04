@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
for %%R in ("%~dp0..\..") do set "SRC=%%~fR"
set "MFC=%SRC%\mfc\ManufacturingHMI"
if not exist "%SRC%\build\final03-status-checks" mkdir "%SRC%\build\final03-status-checks"
cd /d "%SRC%\build\final03-status-checks"
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /MD /D_AFXDLL /D_UNICODE /DUNICODE /I "%MFC%" /Fe:final03_status_check.exe "%SRC%\tests\integration\final03_status_check.cpp" "%MFC%\Core\CDataManager.cpp" "%MFC%\Core\CQualityMonitor.cpp" "%MFC%\EnvironmentMonitoring\CEnvironmentData.cpp" "%MFC%\Core\COperatorManagement.cpp" "%MFC%\Core\CCommandManager.cpp" "%MFC%\Core\COperatorSequence.cpp" "%MFC%\Communication\CSerialManager.cpp" "%MFC%\Communication\CMegaBenchProtocol.cpp" "%MFC%\Communication\CInspectionParser.cpp" /link /SUBSYSTEM:CONSOLE
if errorlevel 1 exit /b 1
final03_status_check.exe
exit /b %errorlevel%
