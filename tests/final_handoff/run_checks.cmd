@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 90
pushd "%~dp0..\.."
if errorlevel 1 exit /b 91
if not exist "build\host" mkdir "build\host"
set final_result=0
call :check main96 tests\bench\main_sorting\test.cpp
call :check smoke tests\final_handoff\smoke.cpp
call :check s1_guard tests\integration\main_aux_sorting\test_s1_beam_guard.cpp
call :check sensor_guard tests\integration\main_aux_sorting\repro_sensor_servo_guard.cpp
call :check label_side tests\final_handoff\label_side.cpp
call :check manual tests\final_handoff\manual.cpp
set final_exit=%final_result%
popd
exit /b %final_exit%
:check
cl /nologo /std:c++17 /EHsc /utf-8 /D_CRT_SECURE_NO_WARNINGS /I tests\bench\main_sorting\stubs /Fo"build\host\%~1.obj" /Fe"build\host\%~1.exe" %~2 >"build\host\%~1-build.log" 2>&1
if errorlevel 1 (
 echo BUILD_FAILED %~1
 type "build\host\%~1-build.log"
 set final_result=1
 exit /b 0
)
"build\host\%~1.exe" >"build\host\%~1-run.log" 2>&1
set case_exit=%errorlevel%
echo TEST %~1 EXIT=%case_exit%
type "build\host\%~1-run.log"
if not "%case_exit%"=="0" set final_result=1
exit /b 0
