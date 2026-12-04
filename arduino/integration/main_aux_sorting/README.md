# 현재 Mega 통합 펌웨어 — 메인·보조·수동·환경·D26 NC

## LIVE 연속 운전 변경 — 2026-10-24 로컬 구현

MFC에서 최초 COM·작업·검사 설정과 운전 준비 후 `START`를 한 번 요청하면 MCU가 연속 운전을 유지한다. 빈 메인 벨트는 새 TOP 감지를 기다리며 계속 회전한다. TOP/SIDE 촬영과 정상 S1/S2 배출에서는 기존처럼 정지하며, 정상 시퀀스·HOME·두 센서 CLEAR·보조 준비가 확인되면 MCU가 다음 한 제품의 투입을 자동 허용한다. **BENCH의 START/TEST는 기존 단일 회차와 운영자 비움 확인 절차를 유지한다.**

불량/HOLD는 기존 설정대로 보조에 전달하고, 메인 전달시간이 끝나도 메인 PWM을 유지한다. 보조 출력·예약·가이드 명령 종료를 확인한 뒤 별도 `mainAuxReleaseCompletedSequence()`로 정상 시퀀스만 정리한다. 운영자 `VERIFYEMPTY`/`CLEAR`를 자동 호출하거나 사람의 비움 확인을 기록하지 않는다. `PHYSICAL_EXIT=UNVERIFIED`를 유지하며 실제 상자 배출·벨트/슈트 비움을 센서로 확인했다는 의미가 아니다. 보조 처리 중에는 다음 제품 투입을 허용하지 않는다.

`STOP`/`!`/`BENCH`/`DETACH`, FAULT, D26 NC 열림, LIVE heartbeat 만료와 부팅에서는 연속 운전을 해제한다. 원인 조치와 명시적인 운전 준비 후 새 START가 필요하며, 버튼 해제·재연결·복구만으로 재출발하지 않는다. LIVE heartbeat의 기존 5000ms, SIDE 검출·검사·이송 제한은 유지한다. 무제품 대기와 보조 종료 대기 중의 빈 메인 회전만 제품 이송 10초 제한에서 분리했고, 다음 준비에서 센서/HOME 등이 5000ms 안에 확인되지 않으면 FAULT로 정지한다. 회차·검사 요청 번호는 자동 회차 정리 때 초기화하지 않는다.

MCU 상태 조회와 운전 상태 변경 때 다음 추가 보고를 보낸다. MFC는 이를 표시하며 자동 START를 반복 전송하지 않는다.

```text
RUN_STATUS V=1 ENABLED=0|1 INPUT_ALLOWED=0|1 PHASE=IDLE|WAIT_PRODUCT|PROCESSING|AUX_FINISH_WAIT|SENSOR_CLEAR_WAIT SESSION=<session> PASSAGE=<number>
```

`INPUT_ALLOWED=1`은 연속 운전의 새 한 제품 투입 대기만 뜻한다. ENABLED=0이면 이 보고의 PHASE=IDLE·INPUT_ALLOWED=0이고, BENCH 상태는 기존 STATE 보고를 따른다. 추가 내부 STATE는 `RUN_AUX_FINISH_WAIT`·`RUN_SENSOR_CLEAR_WAIT`다.

장비 없는 신규 검증은 `tests/continuous_run_mega/run_checks.cmd`의 29그룹이다. 기존 메인96·smoke·S1 guard6·sensor guard3·라벨23·수동22도 통과했다. Mega 컴파일은 Flash 66,686bytes·SRAM 6,889/8,192bytes(84%, 잔여1,303·메모리 경고)이며 실제 compiler dependency에서 이번 소스를 확인했다. **이번 변경은 로컬 구현·호스트 검증·컴파일까지이며 새 COM 연결·업로드·실물 구동을 하지 않았다.** 실제 반복/장시간·기구·배출 확인은 별도다.

이 폴더가 현재 MFC와 연결하는 공식 Mega 실행 소스다. 메인·보조를 각각 업로드하지 않고, 이 폴더의 `main_aux_sorting.ino`를 전체 저장소 구조 안에서 컴파일한다. 경로 정리는 기존 실행 소스를 그대로 옮긴 것이며 공정·핀·시간·각도·프로토콜을 변경하지 않는다.

## 담당별 수정 위치

| 범위 | 저장소 루트 기준 경로 |
| --- | --- |
| 메인·보조 연결, 준비·복구·라벨 정책 | `arduino/integration/main_aux_sorting/MainAuxController.cpp`와 `Settings.h` |
| 수동 제어 계약 | 같은 폴더의 `ManualControl.inc` |
| DHT11 환경·부저 / NC 입력 감시 | 같은 폴더의 `EnvironmentMonitor.inc` / `EstopInput.inc` |
| 메인 센서·정상 S1/S2 코어 | `arduino/bench/main_sorting_test/main_sorting_test.ino` |
| 보조 벨트·가이드 코어 | `sorting/bench/aux_sensorless_main_bridge_D11/` |
| 장비 없는 회귀 시험 | `tests/final_handoff/`와 `tests/integration/main_aux_sorting/` |

기존 `arduino/manual_v03_20261023/`는 안내문만 남긴 이전 경로다. 교체 전 독립 벤치와 이전 안내문은 `archive/standalone/`에 보존하며 현재 통합 프로그램에서는 참조하지 않는다.

## 유지한 설정과 실제 확인 범위

- 메인 D2/D3, 보조 D5/D6, TOP D22·SIDE D24, S1 D12·S2 D13·가이드 D11.
- TOP 670ms·SIDE 900ms·SIDE→S2 2500ms, 메인 PWM128, 필터5ms, S1 180→0→180·S2 0→180→0, 명령 변화율220도/초.
- TOP→보조 8000ms·SIDE→보조4500ms. 메인 출력 시작 후 보조 시작 대기는 각각6000ms·1000ms. 보조 자동 출력9500ms·PWM192·가이드 중앙5°/좌60°/우157°. 오른쪽은 2026-10-23 사용자 조정값이다.
- 라벨 불량도 SIDE를 검사하며 라벨 경로는 유지한다. 라벨·좌우 핀 원본 불량 원인을 함께 보존한다. LABEL→LEFT, PIN→END, LENS→RIGHT.
- 부팅은 자동 구동·서보 attach를 수행하지 않는다. STOP/!는 두 벨트·예약과 추가 서보 명령 진행을 취소한다. 복구 또는 재연결만으로 자동 재출발하지 않는다.
- 2026-10-23 사용자 승인으로 COM4에 v0.4를 업로드하고 `MANUAL_STATUS V=1`·`AUX_RUN_MS=9500`·초기 정지 출력을 조회했다. 오늘 경로 정리에서는 장비 연결·업로드·구동을 하지 않는다.
- 실제 시험의 정상 카메라 배출·렌즈 오판 및 서보3 고장은 `PROJECT_STATUS.md`가 기준이다. 소프트웨어 출력 종료는 물리 정지·수거·축 위치 확인과 다르다.

## 컴파일만 수행

저장소 루트의 PowerShell에서:

```powershell
& .\arduino\integration\main_aux_sorting\compile.ps1
```

기존 설치 Arduino CLI와 Servo 라이브러리를 사용한다. helper는 현재 checkout의 `build/mega`를 기본으로 사용하고, 실제 compiler dependency에 위 메인·보조·수동 소스가 선택됐는지 확인한다. 출력 폴더를 바꾸면서 다른 보존 소스가 선택되는 경우 성공으로 취급하지 않는다. 포트 선택·업로드·장비 명령은 포함하지 않는다.

## 장비 없는 시험

Windows에서 `tests/final_handoff/run_checks.cmd`를 실행한다. 현재 작업 폴더와 관계없이 저장소 루트에서 시험하고 `build/host`에 결과를 남긴다. 기존 메인96·최종 smoke·S1 guard6·센서 guard3·라벨23·수동22그룹을 실행한다. 구형 `tests/integration/main_aux_sorting/test.cpp`의 47그룹은 smoke/guard 시험의 helper로 보존한 과거 기대값이며 현재 독립 통과 결과로 인용하지 않는다.

환경·D26 추가 전 수동판은 프로그램57,852bytes·SRAM6,504/8,192(79%)였다. 현재 컴파일 수치·실제 적용과 미검증은 [환경·NC 적용 기록](../../../docs/ENVIRONMENT_ESTOP_DEPLOYMENT_20261023.md)을 읽는다. 호스트 시험은 실제 전류·기구 간섭·서보3 상태·장시간 안정성을 검증하지 않는다.

## 수동 명령과 안전 계약

```text
MANUAL <external_session> <new_token> MAIN <pwm> <ms>
MANUAL <external_session> <new_token> AUX <signed_pwm> <ms>
MANUAL <external_session> <new_token> SERVO <1|2|3> <0..180>
```

외부 SESSION 일치·새 증가 token·BENCH·IDLE·회차0·예약 및 출력 종료·보조 준비/복구 조건이 필요하다. MFC의 물리 확인을 거쳐 한 번에 한 장치만 움직인다. PWM1..192·시간1..5000ms 제한과 실제 PWM ON 기준 계측을 유지한다. 서보 목표 변경은 자동 HOME/EJECT/preset을 덮어쓰지 않는다.

수동 중 `PING <external_session>`을 약1초마다 보내고 MCU의2500ms heartbeat 제한을 유지한다. `MANUAL_ACK`는 접수, `MANUAL_DONE ... PHYSICAL=UNMEASURED`는 명령 출력/램프 종료다. STOP 이후 기존 명령 재실행·자동 복구는 없다.

현재 소스는 `EstopInput.inc`의 D26 NC 입력 감시를 포함한다. 해제·접점닫힘 LOW, 누름/열림/단선 HIGH로 기존 메인·보조 정지 잠금을 걸며, 버튼 해제만으로 자동 복구하지 않는다. 기존 BENCH·사용자 비움 확인/VERIFYEMPTY·RESUME 성공·CLEAR를 유지한다. 구동 전원을 직접 차단하는 장치와 별개다. [현재 적용·검증 기록](../../../docs/ENVIRONMENT_ESTOP_DEPLOYMENT_20261023.md)과 `docs/MFC_MANUAL_CONTROL_20261023.md`를 읽는다.

## DHT11 환경 추가판 — 2026-10-23

`EnvironmentMonitor.inc`를 기존 단일 Serial·로그 큐에 연결했다. DHT11 DATA=D18, 수동 피에조 부저 신호=D8을 새로 예약한다. 2초 측정/보고·7초 유효기한·체크섬·히스테리시스·센서 오류/부저를 지원하고, 환경 이상이 제품 판정이나 컨베이어 STOP을 자동 발생시키지는 않는다. 기존 메인·보조·서보·센서 핀과 RIGHT157°/보조9500ms는 그대로다.

기존 `ENV,1,...` 9필드로 MFC 환경 탭을 갱신한다. `ENVSTATUS`, 환경 부저만의 `MUTE`/`UNMUTE`, `ENV_SET,wt,wh,ct,ch`를 지원한다. 임계값 변경은 IDLE/BENCH·회차0·모든 장비 출력/수동 명령 종료 상태에서만 허용하고 일치 `ENV_ACK,SET,...` 또는 `ENV_ERR,...`를 반환한다. 값은 RAM에만 저장한다.

기존 환경 설계는 [환경 통합 보고](../../../docs/ENVIRONMENT_MEGA_INTEGRATION_20261023.md), 최신 실제 업로드·수신 결과는 [환경·NC 적용 기록](../../../docs/ENVIRONMENT_ESTOP_DEPLOYMENT_20261023.md)을 읽는다. Uno 단독 스케치로 현재 Mega 전체 펌웨어를 대체하지 않는다.
