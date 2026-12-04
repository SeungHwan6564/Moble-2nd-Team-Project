@echo off
chcp 65001 >nul
setlocal
cd /d "%~dp0"
set "DOTNET_CLI_HOME=%~dp0build\dotnet_home"
set "NUGET_PACKAGES=%~dp0build\nuget_packages"
set "MfcDemo__Enabled=true"
set "AllowedHosts=*"
echo MFC 연결 시험: 포트 5000 / 시험 응답 활성화
echo 다른 PC는 이 서버가 실행된 PC의 LAN IP로 접속하세요.
echo 종료: Ctrl+C. 기존 서버가 5000을 사용 중이면 먼저 해당 서버를 종료하세요.
dotnet run --project src\Manufacturing.Server\Manufacturing.Server.csproj --configuration Release --no-launch-profile -- --urls http://0.0.0.0:5000
pause
endlocal
