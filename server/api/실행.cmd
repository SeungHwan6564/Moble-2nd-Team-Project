@echo off
chcp 65001 >nul
cd /d "%~dp0src\Manufacturing.Server"
set "DOTNET_CLI_HOME=%~dp0build\dotnet_home"
set "DOTNET_CLI_TELEMETRY_OPTOUT=1"
set "NUGET_PACKAGES=%~dp0build\nuget_packages"
where dotnet >nul 2>nul
if errorlevel 1 (
    echo .NET SDK가 없습니다. 서버 개발가이드의 실행 준비를 확인해 주세요.
    pause
    exit /b 1
)
echo 상태 확인: http://127.0.0.1:5000/api/v1/health
echo 종료하려면 이 창에서 Ctrl+C를 누르세요.
dotnet run --project Manufacturing.Server.csproj --configuration Release --no-launch-profile
set "result=%errorlevel%"
if not "%result%"=="0" pause
exit /b %result%
