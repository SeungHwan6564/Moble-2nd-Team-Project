@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 90
pushd "%~dp0..\.."
if errorlevel 1 exit /b 91
if not exist "build\host" mkdir "build\host"
cl /nologo /std:c++17 /EHsc /utf-8 /D_CRT_SECURE_NO_WARNINGS /I tests\bench\main_sorting\stubs /Fo"build\host\continuous_run_mega.obj" /Fe"build\host\continuous_run_mega.exe" tests\continuous_run_mega\test.cpp >"build\host\continuous_run_mega-build.log" 2>&1
if errorlevel 1 (
 type "build\host\continuous_run_mega-build.log"
 popd
 exit /b 1
)
"build\host\continuous_run_mega.exe" >"build\host\continuous_run_mega-run.log" 2>&1
set continuous_exit=%errorlevel%
type "build\host\continuous_run_mega-run.log"
popd
exit /b %continuous_exit%
