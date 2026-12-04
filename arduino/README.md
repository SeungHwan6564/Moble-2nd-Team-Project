# Arduino Mega 제어 — 이성민

**현재 기준: 메인 정상품 두 경로 현장 확인 / main_sorting_test v1.4.**

팀원이 인계받거나 병합을 검토할 때는 [작업 보고서](WORK_REPORT.md)를 먼저 읽는다. 설정·핀·재현 명령·검증/미검증·MFC/보조 연결 지점을 한곳에 정리했다.

| 구분 | 현재 상태 |
| --- | --- |
| 카메라 정상 | TOP 정지→정상 입력→S1 배출 경로, 사용자 실물 확인 |
| MCP 정상 | TOP→SIDE 정지→정상 입력→추가2500ms→S2 배출 경로, 사용자 실물 확인 |
| 검사 입력 | BENCH의 TEST 임시 판정 사용, 실제 YOLO/OpenCV 연결은 남음 |
| 보조/불량/HOLD | 준비/응답·메인 전달 접점 구현, 실제 보조 통합은 남음 |
| 검증 | Mega 컴파일·호스트96그룹 + 두 정상 경로 사용자 확인 |

## 사용할 코드

| 목적 | 위치 |
| --- | --- |
| 현재 메인 연동 시험 | [main_sorting_test](bench/main_sorting_test/README.md) / [업로드 스케치](bench/main_sorting_test/main_sorting_test.ino) |
| 센서 정지 전용 보존본 | [sensor_stop_timing_test](bench/sensor_stop_timing_test/README.md) |
| 과거 수동 장치 시험 보존본 | [guide_belt_test](bench/guide_belt_test/README.md) |
| 현재 회귀 시험 | [tests/bench/main_sorting](../tests/bench/main_sorting/README.md) |

별도 스케치를 서로 덮어쓰거나 여러 setup/loop를 합쳐 업로드하지 않는다. 본 메인 시험은 보조 장치를 움직이지 않는다.

## 시작할 때

Mega2560 / Servo1.3.0 / 115200bps / Newline. 설정은 .ino 맨 위 USER SETTINGS에서 관리한다.

제품을 비우고 HOME1 → 실제 정지 확인 → HOME2 → 실제 정지 확인/1초 대기 → STATUS → START 순서다. START 성공 시 메인 벨트가 움직이고 INPUT_ALLOWED=1을 표시하므로 그때 제품1개를 올린다. TOP 대기는 출력 시작부터5초다. 판정 입력 시점/정상 두 경로 재현은 [작업 보고서](WORK_REPORT.md#4-현장-재현-순서)를 따른다.

현재 값: TOP670ms / SIDE900ms / 추가2500ms / PWM128 / FILTER5ms / CLEAR100ms / S1 180→0 / S2 0→180 / V1·V2=220. 시간·명령각과 실측 위치/속도는 구분한다.

[프로젝트 현황](../PROJECT_STATUS.md) · [실물 로그](../docs/HARDWARE_TEST_LOG.md) · [하드웨어 설정](../docs/HARDWARE_LAYOUT.md) · [공통 인터페이스](../docs/INTERFACES.md)

담당 feature/arduino에서 변경·검증·보고를 정리한다. 일반 협업 규칙은 팀원 commit/push·보고 / 팀장 검토·PR·main 병합이다. 이번 정리의 Git 실행 여부는 PROJECT_STATUS를 따른다.

<details>
<summary>이전 시점의 Arduino 안내와 시험 이력 — 현재 상태는 위 내용 우선</summary>

# Arduino Mega 제어

## 상단 상수 초기화 v1.3 — 2026-10-20 16:50 KST

[main_sorting_test](bench/main_sorting_test/README.md)의 USER SETTINGS에 확인된 시간·각도·속도·PWM·FILTER 기본값을 모았다. 부팅 시 장비는 움직이지 않으며 HOME1/HOME2 → 준비 확인 → START만으로 BENCH 정상 시험을 시작한다. 시리얼 SET은 임시 덮어쓰기로 유지한다. Mega/호스트86그룹 통과, 업로드·실물·원격 반영 없음.

## 사용자 최종 메인 교정값 — 2026-10-20 16:33 KST

[메인 시험 사용법](bench/main_sorting_test/README.md)에 재입력 명령을 정리했다. TOP670/SIDE900/추가2500ms, PWM128·FILTER1ms, V1/V2=220, S1 180→0·S2 0→180에서 실제 상자 수거를 사용자 확인했다. 이전 미측정 상태를 갱신하며 전체 AI/AUTO·자동 복귀 반복은 별도다. 코드/부팅 기본값·원격은 변경하지 않았다.

## 위치 교정 v1.2 — 2026-10-20 15:59 KST

[메인 센서/서보 시험](bench/main_sorting_test/README.md)은 TOP/SIDE 정지 뒤 제품을 둔 채 S1/S2를 조절하고 MOVE2 ms로 서보2까지 추가 이송할 수 있다. 교정에는 SESSION·HOME/EJECT·AI·CLEAR가 필요 없다. 전체 START의 준비 조건은 별개다. 현재 TOP670/SIDE900 설정, 서보1 위치/서보2 추가이송은 사용자 확인상 미측정이다. Mega/호스트76그룹만 검증, 실물/원격 반영은 미수행.

## 메인 센서·서보 연동 시험 추가 — 2026-10-20 14:32 KST

[main_sorting_test](bench/main_sorting_test/README.md)를 새로 추가했다. TOP/SIDE 감지 지연정지·검사 결과 분기·서보1 배출·정상MCP 추가이송/서보2 배출·서보 복귀·보조 준비/메인 전달 접점이다. 실제 AI 대신 TEST 판정을 넣어 현장 교정할 수 있다. Mega 컴파일·호스트48그룹 통과, 업로드·실물·AI/MFC/보조 통합은 미검증이다. 기존 벤치들은 보존했다. 아래 '서보 미포함/다음 작업' 문구는 구형 센서 전용 스케치에 대한 당시 설명이다.

- 담당: 이성민 / feature/arduino
- 목적: 센서2개·메인/보조 벨트·총3서보 최신 우선안, 유일한 전체 FSM·기한·충돌 제한·복구. 보조 수행 로직은 조민경과 합의한다. 기존 수동 시험은 bench/guide_belt_test/, 별도 센서 타이밍 시험 준비 코드는 bench/sensor_stop_timing_test/에 있다.
- 상태: 담당 영역을 위한 폴더/안내 구성. 정식 기능 구현·실행 검증 완료가 아니다.

## 실행과 검증 기록

실제 구현 시 필요한 환경/버전, 의존성 목록, 비밀값 없는 설정 예시, 실행 명령, 입출력 예시, 컴파일/자동시험/실물시험 결과와 미검증 사항을 이 문서에 추가한다. 실행하지 않았다면 사유를 남긴다.

[공통 계약](../docs/INTERFACES.md) 변경은 영향 담당자와 사전 합의한다. 다른 담당 영역 수정 사유·영향은 작업 보고로 팀장에게 전달한다. 팀원은 담당 브랜치 commit/push까지, PR 생성·main 병합은 팀장이 담당한다.

기존 구조에서 실행하는 [보존 수동 시험 안내](bench/guide_belt_test/README.md)를 먼저 확인한다. Mega2560·Servo·115200bps/Newline이다. 구형 guide2=-1을 단일 가이드 구조 때문에 채우지 않는다. 개인 시험본 D24 센서 로그 추가를 보존한다. 향후 AUTO 소스는 bench와 분리한다. 이번 관리 환경 구축에서 장치 업로드/구동은 하지 않는다.

다음 작업은 [코드 분석/설계](../docs/ARDUINO_NEXT_STEPS.md)와 [타이밍/분류 시험계획](../docs/HARDWARE_TEST_PLAN.md)을 따른다. 기존 수동본은2가이드/센서없는 코드로 보존했고 새 센서 시험은 별도 파일이다. 최신 구조의 정식 AUTO 구현은 없으며 센서 스탑 타이밍 실물 시험도 아직 진행하지 않았다. 이번 GitHub 갱신에서 .ino 수정·보드 업로드·장비 구동은 하지 않는다.

## 센서2개 정지 타이밍 시험 추가

[새 스케치·전체 사용법](bench/sensor_stop_timing_test/README.md)은 TOP=D22·SIDE=D24 감지LOW와 기존메인D2/D3를 사용한다. SET_TOP/SET_SIDE 명시입력 후 TOP/SIDE를 각각 시험하며, 서보·보조·AI는 구동하지 않는다. 지연값은 리셋 때UNSET으로 돌아간다. Mega컴파일·호스트35그룹 검증 통과, 포트열기·업로드·실물정지위치는 미검증이다. 기존4서보 원본·개인D24 로그수정은 보존했다.


</details>
