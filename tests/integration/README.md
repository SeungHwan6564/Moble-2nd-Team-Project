# 통합 검증

## 실제 USB 확인 결과 추가 — 2026-10-21 10:54 KST

사용자가 기존 Mega 펌웨어·구동부 외부 전원 분리 상태에서 MFC 연결/STATUS·TOP/SIDE·STOP/HALT·주기 조회 후 기록 유지·해제를 확인했고, 재연결은 초기 실패 후 최종 재시험 정상으로 보고했다. 원인 해결·장시간 안정성·실물 STOP 경합/물리 정지·실제 구동·AI/전체 AUTO를 검증한 것은 아니다. [최신 실제 결과](../../docs/INTEGRATION_CHANGELOG.md)와 [양승희 작업요청](../../docs/양승희_MFC_작업요청_20261021.md)을 참조한다.

아래 장비 없는 시험의 ‘실제 USB/UI 미시험’은 해당 모의 검증 시점의 범위다. 이번 게시 준비에서는 검증 완료본과 현재 C++/헤더/시험15개 및 빌드 설정2개의 해시 일치를 확인했다. 새 소스 변경이나 빌드·시험 재실행을 한 것으로 기록하지 않는다.

## MFC↔Mega 장비 없는 검증 추가 — 2026-10-21

[mfc_mega_serial_check.cpp](mfc_mega_serial_check.cpp)는 실제 통신/해석/명령/상태 클래스를 MemoryChannel로 검증한다. 실제 포트·카메라·네트워크·장비를 열지 않는다. [변경/검증 보고](../../docs/INTEGRATION_CHANGELOG.md).

- 최종 결과: **PASS 94 device-free checks**. API 파서 기존 계약7예시를 포함한다.
- 검증: 분할/CRLF/여러 줄/과대 입력, STATUS/STATE/센서 스냅샷/INSPECT, 잘못된 회차·중복·이전 연결, STOP pending 우선·송신 대기열 우선, STOP 뒤 운전 보고 차단·FAULT 보존, 타임아웃/IO 오류·종료, 기존 시연/조회 구분, 전체 메모리 통신 경로.
- 별도로 기존 [메인 MCU 호스트 검증](../bench/main_sorting/README.md) **96그룹**을 통과했다. 실제 Mega·물리 정지·배출을 검증한 결과가 아니다.
- MFC Debug/Release x64 빌드 성공. 실제 UI 클릭·Win32 COM 드라이버·USB·AI·자동 배출·DB는 미시험이다.

Visual Studio C++/MFC가 준비된 **x64 개발자 PowerShell**에서 저장소 루트를 기준으로 실행한다. 새 패키지 설치는 필요 없다. 아래 테스트의 모든 Connect는 메모리 채널이며 실제 장치 Open을 호출하지 않는다.

~~~powershell
$repoRoot = (Get-Location).Path
$testBuild = Join-Path $env:TEMP 'mfc-mega-device-free'
New-Item -ItemType Directory -Force -Path $testBuild | Out-Null
$mfc = Join-Path $repoRoot 'mfc/ManufacturingHMI'
Push-Location $testBuild
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /MD /D_AFXDLL /D_UNICODE /DUNICODE /I "$mfc" /Fe:mfc_mega_serial_check.exe "$repoRoot/tests/integration/mfc_mega_serial_check.cpp" "$mfc/Core/CDataManager.cpp" "$mfc/Core/CCommandManager.cpp" "$mfc/Communication/CSerialManager.cpp" "$mfc/Communication/CMegaBenchProtocol.cpp" "$mfc/Communication/CInspectionParser.cpp" /link /SUBSYSTEM:CONSOLE
if ($LASTEXITCODE -ne 0) { throw '모의 시험 빌드 실패' }
& ./mfc_mega_serial_check.exe
if ($LASTEXITCODE -ne 0) { throw '모의 시험 실패' }
Pop-Location
~~~

MFC 앱 자체의 Debug/Release 빌드는 기존 mfc/README.md의 방법을 사용한다. 앱은 사용자가 연결 버튼을 누르기 전 COM을 열지 않는다. 이번 단계의 실제 연결 시험도 별도 명시 시작 전에는 진행하지 않는다.

아래는 최초 전체 통합 시험 계획이다. ‘실행 가능한 시험 없음’은 당시 기록이며 위 장비 없는 통신 시험이 추가됐다.

- 담당: 이성민 조율 / 각 담당자 공동
- 목적: 정상2경로·불량3경로·HOLD, 만료/중복/이전 회차 결과·추가 투입·통신/AI/Pi 저장 실패·재시작/명시복구를 검증한다. 현재 실행 가능한 통합 테스트는 없으며 이 README는 시험 계획이다.
- 상태: 담당 영역을 위한 폴더/안내 구성. 정식 기능 구현·실행 검증 완료가 아니다.

## 실행과 검증 기록

실제 구현 시 필요한 환경/버전, 의존성 목록, 비밀값 없는 설정 예시, 실행 명령, 입출력 예시, 컴파일/자동시험/실물시험 결과와 미검증 사항을 이 문서에 추가한다. 실행하지 않았다면 사유를 남긴다.

[공통 계약](../../docs/INTERFACES.md) 변경은 영향 담당자와 사전 합의한다. 다른 담당 영역 수정 사유·영향은 작업 보고로 팀장에게 전달한다. 팀원은 담당 브랜치 commit/push까지, PR 생성·main 병합은 팀장이 담당한다.
