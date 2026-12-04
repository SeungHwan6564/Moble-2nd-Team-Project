@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
for %%R in ("%~dp0..\..") do set "SRC=%%~fR"
set "MFC=%SRC%\mfc\ManufacturingHMI"
rem Preserve the same original saved LEFT/RIGHT frames in a clean candidate.
if not exist "%SRC%\build\mixed-fixtures" mkdir "%SRC%\build\mixed-fixtures"
copy /y "%SRC%\tests\fixtures\mixed_saved_frames\left.png" "%SRC%\build\mixed-fixtures\left.png" >nul
if errorlevel 1 exit /b 1
copy /y "%SRC%\tests\fixtures\mixed_saved_frames\right.png" "%SRC%\build\mixed-fixtures\right.png" >nul
if errorlevel 1 exit /b 1
if not exist "%SRC%\build\mixed-checks" mkdir "%SRC%\build\mixed-checks"
cd /d "%SRC%\build\mixed-checks"
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /MD /D_AFXDLL /D_UNICODE /DUNICODE /I "%MFC%" /I "%SRC%\integration\pc\include" /I "C:\opencv\build\include" /Fe:mixed_auto_check.exe "%SRC%\tests\integration\mixed_auto_check.cpp" "%MFC%\Core\CDataManager.cpp" "%MFC%\Core\CQualityMonitor.cpp" "%MFC%\EnvironmentMonitoring\CEnvironmentData.cpp" "%MFC%\Core\COperatorManagement.cpp" "%MFC%\Core\CCommandManager.cpp" "%MFC%\Core\COperatorSequence.cpp" "%MFC%\Core\CVisionIntegration.cpp" "%MFC%\Communication\CWorkOrderClient.cpp" "%MFC%\Communication\CApiClient.cpp" "%MFC%\Communication\CSerialManager.cpp" "%MFC%\Communication\CMegaBenchProtocol.cpp" "%MFC%\Communication\CInspectionParser.cpp" /link /SUBSYSTEM:CONSOLE "%SRC%\build\pc\Release\pc_integration.lib" "C:\opencv\build\x64\vc16\lib\opencv_world4130.lib" winhttp.lib bcrypt.lib ole32.lib
if errorlevel 1 exit /b 1
set "PATH=C:\opencv\build\x64\vc16\bin;%PATH%"
mixed_auto_check.exe "%SRC%" "%~1"
exit /b %errorlevel%
