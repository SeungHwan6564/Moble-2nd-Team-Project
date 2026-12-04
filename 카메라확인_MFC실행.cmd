@echo off
setlocal
cd /d "%~dp0"
set "MOBLE_PIPELINE_CONFIG=%~dp0integration\pc\config\mfc.camera-check.local.ini"
if not exist "%MOBLE_PIPELINE_CONFIG%" exit /b 1
if not exist "%~dp0mfc\x64\Release\ManufacturingHMI.exe" exit /b 1
start "" "%~dp0mfc\x64\Release\ManufacturingHMI.exe"
endlocal