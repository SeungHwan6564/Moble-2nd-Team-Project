@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
for %%R in ("%~dp0..\..") do set "SRC=%%~fR"
set "MFC=%SRC%\mfc\ManufacturingHMI"
if not exist "%SRC%\build\reader-checks" mkdir "%SRC%\build\reader-checks"
cd /d "%SRC%\build\reader-checks"
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /MD /D_AFXDLL /D_UNICODE /DUNICODE /I "%MFC%" /Fe:inspection_reader_check.exe "%SRC%\tests\integration\inspection_reader_check.cpp" "%MFC%\Communication\CInspectionReader.cpp" "%MFC%\Communication\CApiClient.cpp" "%MFC%\Communication\CInspectionParser.cpp" /link /SUBSYSTEM:CONSOLE winhttp.lib
exit /b %errorlevel%
