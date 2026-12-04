# LIVE 연속 운전 — 로컬 구현·장비 없는 검증

2026-10-24. 작업 영역은 현재 `final-mfc-merged-20261024` 후보이며 기준 Git 게시본은 main `2610adc`다. 직전 온습도 단일 저장 개선을 보존했다. **이번 연속 운전은 로컬 코드·빌드·모의 시험까지이며 Mega 업로드·COM 연결·실제 구동·운영 데이터·Git 게시는 하지 않았다.**

## 사용자가 요청한 운전 방식

1. 실제 COM·서버·작업·카메라를 연결한다.
2. **운전 준비**를 요청한다. 필요한 SESSION·HOME1/2·LIVE를 MCU 응답 순서로 확인한다. 이미 확인된 원점은 반복하지 않는다.
3. **운전 시작을 한 번** 누르면 LIVE 연속 운전을 유지한다. 빈 메인 벨트는 제품을 기다리며 계속 회전한다.
4. `투입 가능`일 때 제품을 한 개씩 수동 투입한다. 기존 TOP/SIDE 정지 촬영·안정화·분류 준비·정상 S1/S2 배출에 필요한 정지는 유지한다.
5. 정상 제품은 기존 서보 배출·복귀와 센서 미감지 등이 확인되면 MCU가 다음 제품 대기로 돌아간다.
6. 불량/HOLD는 기존 전달 시간과 보조9.5초를 유지한다. **메인 전달시간이 끝나도 빈 메인은 계속 회전하고, 보조 출력·예약·가이드 명령 종료가 확인된 뒤 다음 투입을 자동 허용한다.**

일반 화면은 새 펌웨어 지원 보고를 받으면 회차별 `비움 확인·다음 검사 준비`와 별도 `오류 복구`를 숨기고 **운전 준비**로 정리한다. 구 펌웨어와 BENCH의 단일 회차 시험은 기존 동작·명령을 유지한다. 상세 MCU 점검의 SESSION/HOME1/HOME2/BENCH/LIVE/VERIFYEMPTY/RESUME/CLEAR 개별 명령은 삭제하지 않았다. 연속 운전 중 충돌하는 개별 요청은 차단한다.

별도의 투입 차단 기구를 추가하지 않는다. 보조 처리 중에는 `보조 배출 중 · 메인 운전 유지 · 다음 투입 대기`, 다음 제품을 받을 수 있으면 `투입 가능`으로 안내한다. 입력 허용은 MCU 보고를 받아 표시하며 PC가 다음 START를 반복 송신하지 않는다.

## 정지·오류 이후

STOP·FAULT·NC 입력·통신 감시 만료·재부팅은 연속 운전을 해제한다. NC 버튼 해제나 연결 복원만으로 재출발하지 않는다.

사용자가 원인 조치·물리 정지·실제 비움과 필요한 HOME 움직임을 확인하고 **운전 준비**를 요청하면, 기존 `필요 BENCH → VERIFYEMPTY → RESUME → CLEAR → IDLE` 응답을 확인한 뒤 필요한 SESSION/HOME/LIVE 준비를 잇는다. 거부·기한 초과·단절이면 다음 명령을 중단한다. 원점과 LIVE 준비가 끝나도 **START는 별도 사용자 요청**이다. 기존 개별 오류 복구는 계속 IDLE에서 끝난다.

MCU가 재부팅 후 IDLE을 보고하더라도 PC/Serial이 이전 STOP 잠금을 유지한 경우, 운전 준비에서 MCU 취소 상태를 다시 확인한 뒤 같은 명시적 복구를 거쳐야 잠금이 풀린다. NC 접점이 열려 있거나 출력·상태가 불명확하면 이 절차를 강행하지 않는다.

## MCU에서 바꾼 범위

기존 메인 FSM에 통합 전용 두 상태 `RUN_AUX_FINISH_WAIT`, `RUN_SENSOR_CLEAR_WAIT`를 추가하고, 그 안에서 전달 완료·보조 종료·다음 투입 준비를 구분한다. 별도의 MFC 제품 공정 FSM을 만들지 않았다.

- LIVE의 승인된 START만 연속 운전을 켠다. BENCH START/TEST는 기존 단일 회차다.
- 빈 TOP 투입대기에는 기존5초 미투입 오류와10초 제품 이송 제한을 적용하지 않는다. 기다린 시간이 다음 제품 이송 제한을 소모하지 않게 TOP 감지 시각을 사용한다.
- TOP670ms·SIDE900ms·정상 MCP 추가2500ms와 기존 촬영/서보 대기는 유지한다.
- TOP→보조8000ms·보조 시작 지연6000ms, SIDE→보조4500ms·보조 시작 지연1000ms, 보조9500ms를 유지한다. 보조 종료 대기에서 메인을 정지시켰다 재시작하지 않는다.
- SIDE 검출·검사·제품 이송·보조 자체 기한과 LIVE heartbeat5000ms, STOP/NC 처리 순서는 유지한다. 정상 시퀀스 후 센서/HOME 등의 다음 준비가5000ms 내 확인되지 않으면 FAULT로 정지한다.
- 보조의 새 `mainAuxReleaseCompletedSequence()`는 API_DONE·출력/예약0·가이드 종료·래치 해제 조건을 대조한 뒤 **정상 명령 시퀀스만 해제**한다. 취소된 보조는 기존 운영자 확인과 복구가 필요하다.
- 운영자 `VERIFYEMPTY`/`CLEAR`를 자동 호출하지 않으며, `OPERATOR_CONFIRMED=0`·`PHYSICAL_EXIT=UNVERIFIED`를 유지한다. 타이머/출력 종료는 실제 상자 배출 센서 증명이 아니다.
- 정상 자동 회차 경계에서 SESSION·다음 passage·request 카운터는 유지한다. 품종·라벨 SIDE 필수·복수 불량 원인·경로 정책을 변경하지 않았다.

새 보고 형식은 다음과 같다. 의미·형식·필드 개수·범위를 MFC에서 검증한다.

```text
RUN_STATUS V=1 ENABLED=0|1 INPUT_ALLOWED=0|1 PHASE=IDLE|WAIT_PRODUCT|PROCESSING|AUX_FINISH_WAIT|SENSOR_CLEAR_WAIT SESSION=<session> PASSAGE=<number>
```

`ENABLED=1`은 운전 유지, `INPUT_ALLOWED=1`은 새 한 제품 투입 허용이다. 보고가 만료되거나 세션/회차/연결 세대가 다르면 투입 허용으로 표시하지 않는다. RUN_STATUS 수신이 STATUS/PONG·출력 증거를 대신 갱신하지 않는다. 지원 펌웨어의 START는 기존 STATE와 실제 운전 활성 보고를 함께 확인하며 중복 요청을 차단한다.

## 비전·저장과 자동 회차

정상 다음 제품 대기에서는 직전 완료 사진·판정을 유지한다. 다음 제품의 실제 TOP 요청에서 새 검사 UUID·회차·레시피 연결로 교체한다. STATE와 RUN_STATUS가 나뉘어 도착하는 사이에도 완료 사진 보존만 허용하며 투입 가능을 추정하지 않는다. STOP·단절·다른 세션·미완료 회차 변경·만료에는 기존 취소를 유지한다.

저장 HTTP는 기존 비동기 처리다. 검사 UUID·업로드 request UUID·본문·사진·작업/목적지와 늦은 응답은 원래 회차에 귀속한다. 이전 대기열2개 초과 때 완성된 요청을 버리던 부분을 바꿨다. 이미 끝난 추가1개는 불변 요청으로 보존하고, 더 받기 전에 기존 STOP 경로로 저장 적체를 보고한다. 보존한 업로드는 배경에서 계속 처리하며 운전은 자동 재개하지 않는다. 새 TOP 검사 전에도 적체 한계를 확인한다.

이 대기열 보완은 실행 중 자료 유실을 막는 제한된 역압 처리다. 모든 RAM 대기 자료의 강제 종료·정전 복구 보장을 새로 구현한 것은 아니다. 기존 outbox·저장 API·자동 재시도 계약은 변경하지 않았다. 검사 판정·시퀀스 종료·물리 배출·DB 저장은 계속 구분한다.

## 실제 변경 파일

| 영역 | 파일·주요 접점 |
| --- | --- |
| MCU 통합 | `arduino/integration/main_aux_sorting/MainAuxController.cpp`, `Settings.h`, 신규 `ContinuousRun.inc`: LIVE START 연속 유지·완료 후 자동 다음·보고·취소 |
| 메인 코어 | `arduino/bench/main_sorting_test/main_sorting_test.ino`: 통합 전용 조건부 hook·추가 상태·빈 벨트 감시 분리. 독립 메인과 BENCH는 기존 동작 |
| 보조 코어 | `sorting/bench/aux_sensorless_main_bridge_D11/aux_sensorless_main_bridge_D11.ino`: 정상 시퀀스 해제 함수만 추가, 기존 운영자 확인/시간/각도 보존 |
| MCU 빌드·사용법 | 통합 폴더 `compile.ps1`, `README.md`: 새 include의 실제 의존 경로 확인·운전 구분 |
| MFC 상태/파서 | `Models/MachineStatus.h`, `Core/CDataManager.cpp/.h`, `Communication/CMegaBenchProtocol.cpp/.h`: 보고 검증·세대/기한·중복 시작/수동 제한 |
| Serial/명령 | `Communication/CSerialManager.cpp/.h`, `Core/CCommandManager.cpp/.h`: 단일 소유·START 보고 확인·STOP·기존 결과 잠금 유지 |
| 준비·복구 | `Core/COperatorSequence.cpp`: 명시적 운전 준비에서 기존 복구와 필요한 HOME/LIVE 연결. 자동 START 없음 |
| 화면 | `Dialogs/CConfigDlg.cpp`, `CMonitoringDlg.cpp`, `COperatorWidgets.cpp`: 투입 가능/대기·분류 단계·일반 버튼 정리 |
| 비전/저장 접점 | `Core/CVisionIntegration.cpp/.h`: 정상 대기 사진 유지·회차 연결 분리·대기열 유실 방지. 기존 알고리즘/API 불변 |
| MCU 신규 시험 | `tests/continuous_run_mega/test.cpp`, `run_checks.cmd`, `README.md` |
| MFC 신규 시험 | `tests/integration/continuous_run_control_check.cpp`, `run_continuous_run_checks.cmd` |
| 비전/저장 신규 시험 | `tests/integration/continuous_run_vision_check.cpp`, `run_continuous_run_vision_checks.cmd` |
| 기존 시험 보완 | `tests/integration/operator_sequence_check.cpp`, `mfc_ui_integration_check.cpp` |

## 이번에 실행한 검증

| 시험 | 결과 |
| --- | --- |
| MFC Debug/Release x64 | 최종 소스 빌드 성공 |
| Mega 컴파일·실제 포함 소스트리 대조 | PASS; Flash66,686B, SRAM6,889/8,192B(84%, 잔여1,303B·메모리 경고 유지) |
| 새 MCU 연속 운전 | 29그룹 PASS. 긴 빈벨트 대기·정상2종·라벨/핀·렌즈/HOLD·보조 중 메인 유지·ID·STOP/NC/기한/시각순환 |
| 기존 MCU 회귀 | 메인96·S1예외6·sensor3·라벨23·수동22·smoke 모두 PASS |
| 새 MFC 연속 운전 | 120 assertions PASS; 추가 보고·실제 START 응답·반복·늦은 결과·중복·세대·만료·정지 |
| 새 비전/저장 연결 | 145 assertions PASS; CAMERA→MCP→CAMERA 단일START, 완료사진 유지·분할 수신3경계·서로 다른 UUID·저장 적체 보존/STOP/drain |
| 운전 준비·회차·복구 | 230 assertions PASS; 기존 회귀·통합 준비·거부/NC·유지된 STOP 잠금 |
| 환경 / NC / 수동 / STATUS 조립 | 177 / 125 / 136 / 401 assertions PASS |
| 기존 FINAL-02 | 113 assertions PASS |
| 기존 PC Debug/Release / MFC 연결 | 각43 / 111 PASS |
| 네이티브 UI | 122 checks, compatibility_failures=0 |

검증 자료는 로컬 `build/verification/continuous-run-20261024/`다. 비전/저장4건의 sender는 주입 모의이며 실제 네트워크/DB 저장0이다. 원래 UUID·본문·사진·URL 보존과 응답 분리를 확인했다. 기존 저장 사진·실제 ONNX·합성 SIDE·MemoryChannel·Arduino host stub만 사용했다. 초기 비전142개에는 STATE/RUN 분할 경계가 없어 보완 후145개를 확인했다. 준비/복구 시험에서 STOP 완료를 일반 REPORT_RECEIVED로 기대하던 새 fixture는 HALT_REPORTED와 구분하도록 정정한 뒤 검증했다.

## 실행 파일과 실제 장비 적용

- MFC: `mfc/x64/Release/ManufacturingHMI.exe`. 개인 INI와 카메라/모델/저장 설정을 유지한다.
- Mega: `arduino/integration/main_aux_sorting/main_aux_sorting.ino`. 전체 저장소 구조를 유지한다.
- 이전 온습도 단일 저장 변경도 새 소스에 포함한다. 모델·OpenCV·YOLO 판정·서버·운영 DB·Pi는 수정하지 않았다.

**새 펌웨어는 아직 Mega에 올리지 않았다.** 구 펌웨어에는 RUN_STATUS가 없으므로 새 MFC만 실행해도 연속 운전으로 바뀌지 않으며 기존 단일 회차 동작을 유지한다. 실제 적용 후에는 기존 완료된 개별 시험 전체를 다시 시작하지 않고, 새 접점인 START1회 반복·보조 중 메인 유지·운전 준비 복구·동시 환경 설정·STOP/NC와 회차별 저장을 확인한다. 물리 배출 반복성·S2/S3 여유·부저 무음·메모리 여유의 실물 안정성은 모의 성공과 구분한다.
