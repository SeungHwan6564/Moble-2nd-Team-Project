@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
for %%R in ("%~dp0..\..") do set "SRC=%%~fR"
if not exist "%SRC%\build\startup-checks" mkdir "%SRC%\build\startup-checks"
cd /d "%SRC%\build\startup-checks"
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /MD /I "%SRC%\mfc\ManufacturingHMI" /Fe:startup_configuration_check.exe "%SRC%\tests\integration\startup_configuration_check.cpp"
if errorlevel 1 exit /b 1
startup_configuration_check.exe "%SRC%"
exit /b %errorlevel%
