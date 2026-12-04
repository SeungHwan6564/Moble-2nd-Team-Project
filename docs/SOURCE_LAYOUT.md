> **팀장 통합 기준 — PC 유지 / Pi 별도 준비 (2026-10-24)**
> - `server/api/`: PC에서 실행·검증한 공통 API 소스. PC 실행 방식은 유지한다. Pi 전용으로 덮어쓴 폴더가 아니다.
> - `server/flask_app/`: PC·Pi에서 공통으로 사용하는 Flask 소스. 서버 주소 등 실행 환경 설정을 각각 적용한다.
> - `server/pi_migration/`: 위 공통 소스를 Linux ARM64용으로 빌드하고 Pi 설정·설치·실행을 준비하는 별도 도구와 절차. 독립된 두 번째 API 소스가 아니다.
> - `mfc/`·`integration/pc/`·`vision/runtime/`: 카메라·Arduino를 연결한 Windows 검사 PC에서 실행한다. 서버를 Pi로 옮겨도 이 프로그램까지 Pi로 옮기지 않는다.
> - GitHub에는 소스·설치 도구·문서만 올린다. PC 개인 설정·실행본·실제 검사 사진은 로컬 백업/USB 이전 자료로 보관한다.
> - **실제 Pi 배포는 아직 하지 않았다.** 통합 시 PC와 Pi의 API를 동시에 운영 대상으로 사용하지 말고, 이전 검증 후 MFC·Flask의 API 주소를 Pi로 전환한다. 실패 시 PC 복귀 절차를 따른다.
> - 아래 과거 날짜의 실행·미게시·브랜치 동기화 설명은 이력이다. 현재 통합 범위와 실행 기준은 이 안내를 우선한다.

## 2026-10-24 추가 기준

현재 촬영/전송은 vision/runtime/automatic/camera_modes·camera_frames·transfer_images와 integration/pc를 수정한다. 검사 알고리즘은 기존640×480 기준을 유지한다. MFC 최신 클라이언트는 mfc/ManufacturingHMI, 실제 서버는 server/api, 최신 수정 웹은 server/flask_app, USB 재생성/설치는 server/pi_migration이다.

아래 10/23 이동 해시는 당시 파일 이동 기준이다. 이후 승인된 런타임 수정은 별도 approved_source_updates_20261024.json으로 원래 이동 기록을 보존하면서 대조한다. [이번 변경](UPDATE_20261024.md).

# 현재 수정할 소스 위치

2026-10-23 경로 정리 기준. main과 모든 원격 작업 브랜치를 이 통합 버전으로 맞춘 뒤, 팀원은 자기 브랜치에서 담당 기능을 수정·추가한다. 과거 원본과 커밋 이력은 보존한다.

| 담당 | 실제 수정할 위치 |
| --- | --- |
| 이성민 메인·전체 MCU | `arduino/integration/main_aux_sorting/`, 내장 메인 `arduino/bench/main_sorting_test/main_sorting_test.ino` |
| 조민경 보조·가이드 | `sorting/bench/aux_sensorless_main_bridge_D11/` |
| 홍석민·이성민 TOP | 실행 검사 `vision/runtime/automatic/yolo_top_inspector.*`, 학습 자료 `vision/top_yolo/` |
| 우지훈 SIDE·촬영 | `vision/runtime/side_inspection/`, `vision/runtime/automatic/camera_frames.*`, `vision/runtime/camera_capture/` |
| 우지훈 API | `server/api/` |
| 양승희 MFC | `mfc/ManufacturingHMI/` |
| 김승환 Flask·DB | `server/flask_app/`, `server/database/` |
| 공통 연결·빌드 | `integration/pc/`, `tests/integration/` — 영향 담당자와 통신·검사·저장 계약 협의 |

## 실행과 검증

- MFC: 루트에서 `powershell -ExecutionPolicy Bypass -File integration/pc/build.ps1 -Configuration Release`. `mfc/x64/Release/ManufacturingHMI.exe`와 기존 INI 위치는 그대로다. 카메라 번호·서버 주소·저장 활성은 해당 PC 설정을 사용한다.
- 비전: `integration/pc/CMakeLists.txt`는 `vision/runtime/`만 실행 검사 묶음으로 연결한다. 동일 카메라의 별도 수집기나 별도 COM 소유자를 추가하지 않는다.
- Mega: `arduino/integration/main_aux_sorting/main_aux_sorting.ino`가 진입점이다. 같은 폴더의 `compile.ps1`은 컴파일과 실제 MAIN/AUX 참조 검증만 수행한다. 업로드·구동은 수행하지 않는다.
- MCU 호스트 시험: 루트에서 `cmd /d /c tests\final_handoff\run_checks.cmd`. 모의 센서·모터·서보를 사용한다.
- 이동 검증: `python tests/integration/source_layout_check.py`. 이동 전 파일의 SHA256과 비교해 실제 장비·검사 알고리즘 및 보존 원본이 바뀌지 않았는지 검사한다.

## 보존 자료

`archive/standalone/`에는 경로가 겹치던 과거 메인·보조·독립 촬영/SIDE 시험과 시험 소스를 원문 그대로 보존했다. 현재 수정 위치와 혼동하지 않도록 예전 입구에는 안내 README만 남긴다. 이전 보고서의 경로·해시는 당시 기록이며, 새 위치 대응은 `tests/fixtures/source_layout_20261023.json`에 있다.

이번 정리는 파일 이동과 빌드·시험 참조 및 안내 정리다. 모델, 검사 판정, MCU 공정·통신 규격, 각도·시간·PWM, API·DB 계약을 변경하지 않는다. 서보3 고장, S2 배출 여유, 렌즈 오판, 환경·품질 미연동과 미실행 실물 시험은 기존 후속 작업으로 유지한다.

이동66파일의 현재 해시를 검증했고64개는 이동 전과 바이트 동일하다. 차이가 있는2개는 시험 실행기의 작업 폴더 처리와 README뿐이다. 다른 PC의 Git checkout에서 줄바꿈만 변환된 경우는 별도 LF 정규화 해시로 확인한다. MFC Debug/Release와 기존 PC·Serial·UI·준비/복구·혼합·수동·시작설정·Mega 모의 시험을 통과했으며 Mega HEX는 기존 적용본과 동일하다. 실제 장비·운영 데이터는 이번 정리에서 조작하지 않았다.

## 팀원이 작업을 다시 시작할 때

작업 중인 변경은 먼저 자기 로컬에 보존한다. 깨끗한 상태에서 자기 브랜치를 선택하고 `git pull --ff-only`로 동기화한 뒤 위 표의 실제 실행 소스를 수정한다. 로컬에만 있는 커밋 때문에 fast-forward가 거부되면 reset/force로 버리지 말고 팀장에게 알려 이력을 보존해 합친다. 공통 규칙은 기존대로 팀원 commit/push·보고, 팀장 검토·main 병합이다.
