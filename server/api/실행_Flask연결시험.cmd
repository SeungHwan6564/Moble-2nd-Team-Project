@echo off
chcp 65001 >nul
setlocal
cd /d "%~dp0"
set "DOTNET_CLI_HOME=%~dp0build\dotnet_home"
set "DOTNET_CLI_TELEMETRY_OPTOUT=1"
set "NUGET_PACKAGES=%~dp0build\nuget_packages"
set "MfcDemo__Enabled=false"
set "MfcDemo__PhotoPreviewEnabled=false"
set "AllowedHosts=*"
where dotnet >nul 2>nul
if errorlevel 1 (
    echo .NET SDK가 없습니다.
    pause
    exit /b 1
)
echo Flask LAN test: HTTP port 5000 / DEMO disabled
echo Keep the existing DB SSH tunnel open.
echo Stop the previous API server before running this file.
echo Stop: Ctrl+C
dotnet run --project src\Manufacturing.Server\Manufacturing.Server.csproj --configuration Release --no-launch-profile -- --urls http://0.0.0.0:5000
set "result=%errorlevel%"
if not "%result%"=="0" pause
exit /b %result%