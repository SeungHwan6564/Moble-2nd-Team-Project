@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
for %%R in ("%~dp0..\..\..") do set "SRC=%%~fR"
set "MFC=%SRC%\mfc\ManufacturingHMI"
set "TESTROOT=%SRC%"
if defined MfcFixtureRoot set "TESTROOT=%MfcFixtureRoot%"
if not "%~2"=="" set "OpenCvRoot=%~2"
if not defined OpenCvRoot set "OpenCvRoot=C:\opencv\build"
set "PATH=%OpenCvRoot%\x64\vc16\bin;%PATH%"
rem A fresh checkout has no generated image fixtures. Prepare them without devices or HTTP.
if not exist "%TESTROOT%\build\pc-fixtures\left.png" (
    "%SRC%\build\pc\Release\pipeline_checks.exe" "%TESTROOT%"
    if errorlevel 1 exit /b 1
)
if not exist "%SRC%\build\pc-tests" mkdir "%SRC%\build\pc-tests"
cd /d "%SRC%\build\pc-tests"
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /MD /D_AFXDLL /D_UNICODE /DUNICODE /I "%MFC%" /I "%SRC%\integration\pc\include" /Fe:mfc_pipeline_checks.exe "%SRC%\integration\pc\tests\mfc_pipeline_checks.cpp" "%MFC%\Core\CDataManager.cpp" "%MFC%\Core\CQualityMonitor.cpp" "%MFC%\EnvironmentMonitoring\CEnvironmentData.cpp" "%MFC%\Core\COperatorManagement.cpp" "%MFC%\Core\CCommandManager.cpp" "%MFC%\Core\COperatorSequence.cpp" "%MFC%\Core\CVisionIntegration.cpp" "%MFC%\Communication\CSerialManager.cpp" "%MFC%\Communication\CMegaBenchProtocol.cpp" "%MFC%\Communication\CInspectionParser.cpp" "%MFC%\Communication\CApiClient.cpp" "%MFC%\Communication\CWorkOrderClient.cpp" "%MFC%\Communication\CInspectionReader.cpp" /link /SUBSYSTEM:CONSOLE "%SRC%\build\pc\Release\pc_integration.lib" "%OpenCvRoot%\x64\vc16\lib\opencv_world4130.lib" winhttp.lib bcrypt.lib ole32.lib
if errorlevel 1 exit /b 1
set "PATH=%OpenCvRoot%\x64\vc16\bin;%PATH%"
mfc_pipeline_checks.exe "%TESTROOT%" "%~1"
exit /b %errorlevel%
