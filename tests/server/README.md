# 서버 검증

업데이트: 2026-10-19. 서버를 별도 터미널에서 포트5017·MfcDemo__Enabled=true·DB 미설정으로 실행한 뒤 네 PowerShell 스크립트를 실행한다. 기본 BaseUrl은 http://127.0.0.1:5017이다. 운영DB를 변경하는 시험이 아니다.

- server_api_checks.ps1: 26건
- database_api_checks.ps1: DB 미설정6건
- bundle_api_checks.ps1: 51건
- mfc_api_checks.ps1: 13건

현재 공유본에서 합계96건 통과. 실제 DB 정상 인증·SQL 조회 성공을 검증한 것이 아니다.

서버를 먼저 Release 빌드한 뒤 저장소 루트에서 `dotnet run --project tests/server/mfc_contract/Checks.csproj`로 변환/이미지경로19건을 검증한다. DLL 참조 위치는 build/server/bin/Release/net8.0이다. 이 검증은 DB DTO를 구성한 로컬 로직 시험이다.

상단 촬영 전달 시험은 tests/vision CMake로 별도 빌드한다. OpenCV_DIR을 지정하고 OpenCV DLL이 로드되게 준비한 뒤 top_capture_checks를 실행한다. 공유본25건 통과이며 실제 카메라 촬영/하드웨어 시험과 다르다.
