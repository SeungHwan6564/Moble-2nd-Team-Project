# 메인 센서 정지·검사 분기·정상 서보 배출 시험

**현재 버전 v1.4. 카메라/MCP 정상품 두 경로를 사용자 실물 확인했다.** 실제 AI 대신 TEST 임시 판정으로 진행한 메인 벤치 결과이며, 전체 MFC/AI/보조/DB 통합은 다음 단계다.

[이성민 작업 보고 — 설정·전체 순서·연결할 부분](../../WORK_REPORT.md) / [업로드할 .ino](main_sorting_test.ino) / [회귀 시험96그룹](../../../tests/bench/main_sorting/README.md)

## 빠른 시작

Mega2560, 115200bps, Newline. 제품을 비우고 한 줄씩 입력한다. HOME1/HOME2 각각 실제 서보가 멈춘 것을 확인하고 두 번째 HOME 뒤1초 기다린다.

~~~text
HOME1
HOME2
STATUS
START
~~~

START 성공 시 메인 벨트가 PWM128로 움직이며 INPUT_ALLOWED=1을 표시한다. 제품1개를 바로 올려 TOP이5초 안에 감지하게 한다. TOP 감지→670ms 이동→정지/안정화 후 WAIT_TOP_RESULT에서 제품에 맞게 하나만 입력한다.

| 제품·입력 시점 | 입력 | 다음 동작 |
| --- | --- | --- |
| 카메라, WAIT_TOP_RESULT | TEST CAM_PASS | S1 180→0 배출→180 복귀 |
| MCP, WAIT_TOP_RESULT | TEST MCP_PASS | 재이송→SIDE 감지→900ms 이동/정지→WAIT_SIDE_RESULT |
| MCP, WAIT_SIDE_RESULT | TEST SIDE_PASS | 추가2500ms 이동/정지→S2 0→180 배출→0 복귀 |

WAIT_CLEAR에서는 실제 수거/빈 경로를 확인하고 CLEAR를 입력한다. 다음 제품은 새 START로 시작한다. TEST는 판정 입력을 대체하며 실제 검사 AI를 실행하지 않는다.

## 지금 사용할 설정과 확인 기준

- TOP670 / SIDE900 / 추가2500ms, PWM128, V1·V2=220, S1 HOME180/EJECT0·S2 HOME0/EJECT180.
- FILTER5ms·CLEAR100ms. 현재 소스/직전 STATUS의5ms를 사용하며 과거 FILTER1ms 수거 기록은 이력으로 보존한다.
- START_NOT_READY의 READY 줄에서0인 항목이 부족한 조건이다. HOME_READY는 명령 기반 준비 판정이며 위치 센서 확인은 아니다.
- TOP_LOW/SIDE_LOW는 원시 입력, FILTERED_LOW는 채택된 감지다. 5ms 미만 LOW는 감지와 CLEAR 모두에서 무시하며, 채택된 HIGH100ms 후 CLEAR가 된다.
- 부팅 자동 구동은 없다. 셋업값은 맨 위 USER SETTINGS에서 로드하고 시리얼 SET은 RAM 임시 변경이다.
- STOP/!는 메인 진행·예약을 취소한다. BENCH 수동 교정에서는 제품을 그대로 두고 S1/S2와 MOVE2를 쓸 수 있다. 전체 AUTO 중단 회차는 빈 경로 확인/CLEAR 후 새 START로 진행한다.
- SET_TRANSFER는 아직UNSET이며 보조 구동은 이 스케치에 없다. 실제 불량/HOLD 전달 전에 보조 준비/완료와 위치별 전달시간을 연결해야 한다.

Mega 컴파일 Flash30,194·SRAM4,756 bytes, 호스트96그룹 통과. 사용자 정상2종 실물 확인과 별개로 반복 수량/정지 오차·실제 AI·보조·MFC·저장은 미검증이다. 현재 .ino는 성공 보고 후 변경하지 않았다.

<details>
<summary>상세 명령 참고와 v1.1~v1.4 작성 이력 — 현재 결과·설정은 위 내용 우선</summary>

# 메인 센서 정지 + 검사 결과 분기 + 정상 서보 배출 시험

## v1.4 — TOP_CLEAR/SIDE_CLEAR 필터 통일 (2026-10-20 17:11 KST)

현재 파일의 FILTER=5ms를 유지한다. 5ms 미만 LOW는 제품 감지와 빈 상태 판정에서 함께 제외한다. 5ms 이상 LOW는 점유로 채택하고, HIGH로 복귀한 뒤100ms가 지나야 CLEAR=1이 된다. 이전에는 짧은 원시 LOW도100ms 타이머를 다시 세어 START를 계속 막을 수 있었다.

부팅 메시지 MAIN_SORTING_TEST v1.4를 확인한다. 빈 벨트에서 HOME1 → 실제 정지 확인 → HOME2 → 실제 정지 확인 → STATUS → START 순서다. START가 성공하면 벨트가 PWM128로 움직이며 INPUT_ALLOWED=1을 표시한다. 그때 제품1개를 올리고, 센서 감지 후670ms 이송/정지해 WAIT_TOP_RESULT가 되면 TEST CAM_PASS 또는 TEST MCP_PASS를 보낸다. MCP는 SIDE 감지 후900ms 정지/WAIT_SIDE_RESULT에서 TEST SIDE_PASS를 보낸다. 이후2500ms 추가 이송·S2 배출/복귀를 수행한다. 다음 제품은 수거/빈 경로를 확인하고 CLEAR → 새 START로 진행한다. TOP 센서 대기는 출력 시작부터5000ms다.

START_NOT_READY 아래 READY 줄은 0인 항목이 부족한 조건이다. STATUS의 TOP_LOW/SIDE_LOW는 원시 입력, TOP_FILTERED_LOW/SIDE_FILTERED_LOW는 채택된 감지 상태, TOP_HIGH_MS/SIDE_HIGH_MS는 채택된 HIGH 경과시간이다. 필터 미만 RAW LOW 중에는 LOW=1/CLEAR=1이 잠깐 함께 나올 수 있다. LED 밝기는 읽지 않는다.

민감도는 빈 벨트에서 오검출 없이 MCP와 카메라 모듈을 반복 검출할 수 있게 맞춘다. 희미한 LED를 유지하는 것 자체가 목표가 아니다. FILTER를 크게 해서 빈 벨트 신호를 숨기면 짧은 MCP 감지도 사라질 수 있으므로 우선5ms/clear100ms를 유지하고 위치·감도를 조정한다. 과거 현장 교정 FILTER1ms 기록과 이번5ms 후보를 구분한다. v1.4 실물 성능은 미검증이다.

## v1.3 — 코드 맨 위 USER SETTINGS에서 초기값 관리 (2026-10-20 16:50 KST)

초기값을 매번 시리얼로 입력할 필요 없다. main_sorting_test.ino 맨 위 USER SETTINGS 블록을 수정하고 업로드하면 부팅 시 적용된다.

| 설정 상수 | 기본값 |
| --- | --- |
| DEFAULT_PWM / DEFAULT_FILTER_MS | 128 / 5ms (현재 시험값; 이전 현장 교정은1ms) |
| DEFAULT_TOP_DELAY_MS | 670ms |
| DEFAULT_SIDE_DELAY_MS | 900ms |
| DEFAULT_SIDE_TO_SERVO2_MS | 2500ms |
| DEFAULT_HOME_DEG / DEFAULT_EJECT_DEG | S1=180→0, S2=0→180 |
| DEFAULT_SPEED_DPS | V1/V2=220 |
| DEFAULT_AI_TIMEOUT_MS | 120000ms, 현장 TEST 입력 대기용 |
| DEFAULT_SENSOR_TIMEOUT_MS | 5000ms |
| DEFAULT_SETTLE_MS / DEFAULT_SERVO_HOLD_MS / DEFAULT_SERVO_SETTLE_MS | 각각300ms, 코드 대기값이며 별도 계측값 아님 |

**부팅 시 설정만 로드하며 벨트/서보는 움직이지 않는다.** 제품을 비운 상태에서 HOME1을 실행해 멈춘 것을 보고 HOME2를 실행한다. 두 HOME_READY=1과 센서 clear를 확인한 뒤 START로 정상 시험을 시작한다. HOME은 실제 이동, 설정 로드는 위치 센서 확인이 아니다.

~~~text
HOME1
HOME2
STATUS
START
~~~

BENCH의 TEST 판정 시험은 SESSION 입력도 필요 없다. BENCH_LOCAL은 임시 입력 전용 이름이므로, 외부 TOP_RESULT/SIDE_RESULT/INSPECT_ERROR/AUX_READY와 LIVE 운전은 PC가 재사용하지 않는 새 SESSION을 명시 등록해야 한다. 기본 이름으로 이전 부팅 결과를 받아들이지 않는다. LIVE는 SESSION 후 PING도 필요하다.

SET_TOP/SET_SIDE/SET_MOVE2/V1/V2/각도 명령은 임시 덮어쓰기로 유지한다. 재시작하면 USER SETTINGS의 값으로 돌아온다. 아직 미측정인 보조 전달시간은 SET_TRANSFER=UNSET으로 유지한다. 이번 v1.3 컴파일/모의 검증과 사용자 이전 현장 수거 확인을 구분한다.

[전체 복사 가능한 스케치](main_sorting_test.ino). Mega2560 / Servo 1.3.0 / **115200bps, Newline**.
기존 센서 정지 전용·4서보 수동·조민경 보조 코드는 수정하지 않았다. 이 파일을 새로 업로드해야 아래 명령을 사용할 수 있다.

## 지금 필요한 위치 교정: 센서 정지 → 제품 그대로 → 서보 조절 (v1.2)

SESSION·HOME/EJECT 등록·AI 판정 없이 진행한다. 115200bps/Newline, 한 줄씩 입력한다. 부팅 문구 MAIN_SORTING_TEST v1.4를 확인한다.

**10/20 사용자 최종 확인:** TOP670ms / SIDE900ms / 추가이송2500ms, PWM128 / FILTER1ms / V1·V2=220. 카메라는 S1 180→0, MCP는 SIDE 뒤2500ms 추가이송 후 S2 0→180에서 실제 상자 수거를 확인했다. 자동 복귀 반복·실제 AI/전체 AUTO는 별도다.

카메라 모듈을 TOP에서 멈추고 제품을 그대로 둔 채 S1 절대각/상대각을 조절한다.

~~~text
SET_TOP 670
TOP
~~~

멈춘 뒤 S1 각도, S1 +1, S1 -5 등으로 시험한다. 각도는 실제 기구에 맞는 숫자를 사용한다. 제품이 TOP 센서 아래에 남아 LOW여도 서보를 조작할 수 있다. HOME을 실행하지 않아도 개별 각도 조절은 가능하다.

MCP는 SIDE에서 멈춘 다음 현재 위치에서 추가 이송 거리를 시험한다.

~~~text
SET_SIDE 900
SIDE
~~~

멈춘 뒤 아래처럼 입력한다. **2500ms는 이번 사용자 현장 확인값**이다.

~~~text
MOVE2 2500
~~~

추가 이송이 끝나 벨트가 멈춘 뒤 S2 각도, S2 +1, S2 -5 등으로 시험한다. MOVE2 ms는 실제 PWM 적용부터 시간을 세고 정지하며 서보를 자동으로 치지 않는다. MOVE2만 입력하면 저장된 SET_MOVE2 시간을 사용한다. MOVE2 ms는 SET_MOVE2 RAM값도 갱신한다. 반복 입력하면 매번 현재 위치에서 더 이동하므로 같은 출발점 비교가 필요하면 새 SIDE 시험으로 재현한다.

STOP 후에도 BENCH에서 벨트 출력이 OFF면 S1/S2·속도·설정 조절을 허용한다. 제품을 치우거나 CLEAR를 할 필요 없다. TOP/SIDE/MOVE2도 STOPPED에서 새 명령으로 시험할 수 있고 자동 공정은 재개하지 않는다. 모터 구동/예약 중에는 새 서보 이동을 거부하며, 서보 명령 이동 중에는 새 벨트 이동을 거부한다.

자동 공정 대기나 LIVE에서 위치 교정으로 바꾸려면 BENCH를 한 번 입력한다. 이 명령은 자동 공정/검사요청/예약을 취소하고 그 자리에서 멈출 뿐 새 장치를 움직이지 않는다. 기존 회차는 중단 상태로 남기고 늦은 AI 결과는 거부한다. FAULT 후 벨트 재시험은 제품/장치를 확인한 뒤 RESUME으로 명시 승인한다. 센서를 비우라는 조건은 새 TOP/SIDE 감지 시험의 대상 센서에만 적용되며, 정지 후 서보/MOVE2에는 적용하지 않는다.

## TOP / SIDE 단독 교정 참고 (v1.1 동작 유지)

서보 각도·HOME·SESSION·AI 판정 없이 기존처럼 센서1개씩 정지 시간을 교정한다. 기본 MODE BENCH에서 IDLE/STOPPED일 때 해당 SET값만 입력하면 된다. 아래300/450은 설명용 예시다.

~~~text
SET_PWM 128
SET_TOP 300
TOP
~~~

TOP(D22) 새 감지 후300ms 기준으로 출력OFF하고 IDLE로 끝난다. 검사 요청·서보 배출·보조 구동은 없다. 제품을 대상 센서에서 치워 HIGH100ms 이상 유지한 다음 SET_TOP 새값 → TOP으로 반복한다. 정상 종료 때 CLEAR는 필요 없다.

~~~text
SET_SIDE 450
SIDE
~~~

SIDE(D24)도 같은 방식이다. 대상이 아닌 센서 신호는 이 독립 교정 시험에 영향을 주지 않는다. 움직이는 서보가 있으면 먼저 명령 이동을 끝내야 한다. 이미 멈춰 있는 서보를 새로 attach하거나 움직이지 않는다.

두 명령 모두 출력OFF 후1초 재출력 간격, 필터 확인된 첫LOW 기준 시간, 센서대기/총구동 기한, STOP/!를 유지한다. 시험 중 설정 변경은 거부한다. STOP/FAULT 후 경로를 확인한다. 위치 교정 재시험은 BENCH/RESUME에서 명시 실행하고, 중단된 전체 회차의 비움 처리는 CLEAR를 사용한다. 실제 정지 위치·오차는 사용자가 측정한다. LOG의 CALIBRATION_DONE/DONE_OUTPUT_OFF는 물리정지 성공 판정이 아니다.

교정에 사용한 SET_TOP/SET_SIDE/SET_PWM은 같은 RAM 설정이어서 이후 START 통합 시험에도 적용된다. START는 로드된 기본값과 두 서보 HOME 완료·센서 clear를 확인하고 검사/배출을 이어간다. BENCH TEST는 별도 SESSION/각도 등록을 요구하지 않는다. TOP/SIDE는 교정, START는 통합 시험이다.

## 이번 코드로 하는 일

- START → 메인 운전 → 작업자가 제품1개 투입 → TOP 유효 LOW → 설정 지연 후 출력 OFF → 안정화 대기 → TOP 검사 요청.
- 카메라 모듈 PASS → 서보1 배출 → 잠시 유지 → 복귀.
- MCP TOP PASS → 재이송 → SIDE 유효 LOW → 독립 지연 후 출력 OFF → 좌우 검사 요청 → 좌우 PASS → SET_MOVE2만큼 추가 이송 → 정지·안정화 → 서보2 배출·유지·복귀.
- 불량/HOLD → 정상 서보 생략 → 보조 경로 준비 요청 → 현재 회차·경로의 AUX_READY를 받은 뒤 SET_TRANSFER만큼 메인 이송.
- 각 경로 종료 후 WAIT_CLEAR. 배출 센서가 없으므로 실제 수거·비움을 사람이 확인하고 CLEAR 후 새 START로 다음1개를 시험한다. 시간이 지났다는 이유로 다음 제품을 자동 허용하지 않는다.

**AI/카메라/MFC/DB 및 보조 구동은 아직 연결하지 않았다.** PC 결과 입력용 접점을 제공하며 TEST 명령은 현재 검사 요청에 임시 판정을 주입한다. 실물 분류 성공이나 최종 MFC 통신 규격으로 확정한 것이 아니다.

## 핀과 시작 상태

| 장치 | 코드 배정 |
| --- | --- |
| 메인 모터 A-IA / A-IB | D2 / D3, 기존 정방향 출력 |
| TOP / SIDE 센서 | D22 / D24, 감지 LOW, INPUT |
| 정상 카메라 배출 서보1 / 정상 MCP 배출 서보2 | D12 / D13, 기존 메인 서보 핀 |
| 보조 D5/D6·가이드 D10 | LOW 초기화 후 구동하지 않음 |

실제 신호선과 논리 서보1·2 대응을 대조한다. 서보·모터 전원은 기존 외부 분리 전원과 공통 GND를 사용하며 Mega 5V에서 모터/서보를 공급하지 않는다. 추가 전류 용량을 검증한 것은 아니다.

부팅 시 벨트 OFF·서보 미attach이며, 시간·각도·속도는 맨 위 상수에서 로드한다. 실제 위치는 HOME/개별 각도 명령 전까지 미확인이다. 자동 왕복·자동 시작이 없다. 첫 절대 각도/HOME 명령은 실제 축 위치를 모르므로 속도 제한을 보장할 수 없다. 처음에는 기구와 확인된 안전 각도를 기준으로 개별 조작한다.

## 1. START 통합 시험용 서보 각도 등록 — 위치 교정에는 불필요

IDLE 또는 BENCH의 정지 상태에서 아래 명령으로 조절한다. 꺾쇠 값은 실제 확인한 숫자로 바꾼다.

| 명령 | 의미 |
| --- | --- |
| S1 100 / S2 100 | 절대 명령각. 100도는 설명용 예시 |
| S1 +1 / S1 -1 / S1 +5 / S1 -5 | 현재 목표 기준 미세 조절. 서보2는 S2 |
| V1 220 / V2 220 | 명령 변화율, 도/초. 기본220, 0~360, 0=목표 즉시 전송 |
| RANGE1 20 160 / RANGE2 20 160 | 허용 범위 축소. 현재 명령/등록 위치가 새 범위 밖이면 거부 |
| SET_HOME1 <복귀각> / SET_EJECT1 <배출각> | 서보1 각도 등록만 함, 이 명령은 움직이지 않음 |
| SET_HOME2 <복귀각> / SET_EJECT2 <배출각> | 서보2 각도 등록만 함 |
| HOME1 / HOME2 | 해당 등록 복귀각으로 이동 |
| STATUS | 목표각·출력 설정각·이동 여부·등록각·HOME_READY 표시 |

HOME과 EJECT는 서로 달라야 한다. 두 서보를 개별 HOME으로 보내고 명령 이동·설정 안정화 대기가 끝나 HOME_READY=1인지 확인한다. 이는 위치 센서로 확인한 실제 원점이 아니다. 메인 S1=180→0·S2=0→180은 사용자 현장 확인값이며 보조 가이드 각도와 별개다.

## 2. 사용자가 조정할 핵심 시간

| 명령 | 기준과 역할 |
| --- | --- |
| SET_TOP ms | TOP 센서 유효 감지 첫 LOW 샘플부터 메인 출력 OFF까지. 0~5000ms |
| SET_SIDE ms | SIDE 센서 유효 감지 첫 LOW 샘플부터 메인 출력 OFF까지. 0~5000ms |
| SET_MOVE2 ms | SIDE 검사에서 양쪽 PASS 후, **실제 PWM 재출력 시각부터** 서보2 위치까지 이동. 0~5000ms. 0은 추가 출력 없이 바로 안정화 |
| SET_PWM n | 모든 메인 이송의 PWM. 1~192, 기본128. 실측 속도가 아님 |
| SET_TRANSFER ms | 보조 준비 확인 뒤 메인→슈트 전달용 이송. 1~5000ms. 불량/HOLD 이송 전 별도 설정 필요 |
| SET_SETTLE ms | 모터 출력 OFF 후 검사/서보를 시작하기까지 대기. 기본300ms, 실측값 아님 |
| SET_SERVO_HOLD ms | 배출 명령 위치에서 복귀 전 대기. 기본300ms |
| SET_SERVO_SETTLE ms | 서보 명령 이동 완료 뒤 대기. 기본300ms, 축 도착 확인이 아님 |
| SET_TIMEOUT ms | 센서 기다림 기한. 100~10000ms, 기본5000ms |
| SET_AI_TIMEOUT ms | 검사 결과·보조 준비·미정 정책 입력 대기 기한. 100~120000ms, 기본120000ms |
| SET_FILTER ms | 센서 LOW/HIGH 안정 확인시간. 1~100ms, 기본1ms |

설정은 IDLE 또는 BENCH의 STOPPED/FAULT에서 벨트 출력이 OFF일 때 변경한다. 공정/벨트 구동 중에는 설정을 거부하며 기존 타이머를 연장하지 않는다. 시리얼의 RAM 덮어쓰기는 재시작/재업로드 시 맨 위 상수값으로 돌아간다. PWM·제품 자세·기구가 바뀌면 시간과 정지 위치를 다시 대조한다.

필터가 통과된 LOW의 첫 샘플 시각을 원점으로 쓴다. 설정 지연이 필터보다 짧아도 확인 전 소급 정지할 수 없다. 모터 재출력 전 기존1초 출력OFF 간격은 유지하며, SET_MOVE2/TRANSFER 타이머에는 그 대기시간을 포함하지 않는다. 모터 연속 출력은10초 상한이다.

## 3. 카메라 정상 경로 시험

제품을 비운 상태에서 HOME1 → 실제 멈춤 확인 → HOME2 → 실제 멈춤 확인 → STATUS를 한 줄씩 실행한다. 두 HOME_READY=1, TOP_CLEAR=1, SIDE_CLEAR=1이면 START로 벨트를 시작한다. 기본 시간·각도·속도는 이미 로드됐다.

~~~text
START
~~~

INPUT_ALLOWED=1 뒤 카메라 모듈1개를 바로 투입한다. WAIT_TOP_RESULT가 나오면:

~~~text
TEST CAM_PASS
~~~

S1이180→0으로 배출 후180으로 복귀하는지 관찰한다. 실제 상자 수거와 WAIT_CLEAR를 확인하고 센서/경로가 비어 있으면 CLEAR로 다음 제품을 준비한다. 실제 AI 대신 임시 판정을 넣는 시험이다. 복귀/위치 교정은 BENCH에서 별도로 할 수 있다.

## 4. MCP 정상 경로와 서보2 거리 시험

새 START로 제품을 투입하고 TOP 정지·검사 대기에서:

~~~text
TEST MCP_PASS
~~~

메인이 다시 움직이고 SIDE 감지 후 SET_SIDE 기준으로 멈춘다. WAIT_SIDE_RESULT에서:

~~~text
TEST SIDE_PASS
~~~

좌우 PASS 임시 입력이다. 기존 출력OFF 간격이 끝난 뒤 실제 PWM 출력부터 SET_MOVE2만큼 더 이동하고, 정지·안정화 후 서보2가 배출·유지·복귀한다. SET_SIDE는 **촬영 위치**, SET_MOVE2는 **촬영 위치에서 배출 위치까지**이므로 서로 따로 맞춘다. 완료 후 CLEAR → SET_MOVE2 새값 → 새 START로 반복한다.

## 5. 불량/HOLD 및 보조 전달 접점

| 현재 대기 | 임시 입력 | 동작 |
| --- | --- | --- |
| TOP | TEST CAM_LENS_MISSING | CAM_LENS_MISSING 경로의 보조 준비 대기 |
| TOP | TEST TOP_HOLD | 품종 불확실 HOLD, 정상 서보 미사용 |
| TOP | TEST MCP_LABEL_MISSING | 라벨 누락 보존. 정책 미선택이면 WAIT_LABEL_POLICY |
| SIDE | TEST LEFT_PIN_MISSING / TEST RIGHT_PIN_MISSING | 좌우 원본 판정 분리, MCP_PIN_MISSING 보조 준비 대기 |
| SIDE | TEST SIDE_HOLD | 품질 불확실 HOLD 보조 준비 대기 |
| 보조 준비 | TEST AUX_READY | 사람이 보조 경로/비움을 확인한 벤치용 준비 입력. SET_TRANSFER 설정 시 메인 전달 시작 |

이 스케치는 보조 벨트·가이드를 움직이지 않는다. 조민경 모듈이 같은 Mega에 아직 병합되지 않았으므로 **본 스케치를 올린 상태에서 보조 코드도 동시에 실행된다고 생각하면 안 된다.** 실제 보조 연동 전에는 수용 가능한 상태를 별도로 확인한 제한된 전달 시험만 한다. 전체 AUTO에는 보조 준비·실행·완료/실패·비움 연동이 추가로 필요하다.

MCP 상부 라벨 불량 후 측면 검사 정책은 임의 확정하지 않았다. LABEL_POLICY DIRECT(측면SKIPPED)/SIDE(측면추가)를 벤치에서 명시 선택해야 한다. 선택하지 않으면 정지 대기한다. 라벨+핀 동시 불량 또는 DEFECT+HOLD 혼합도 WAIT_ROUTE_CHOICE에서 멈추며 CHOOSE MCP_LABEL_MISSING/MCP_PIN_MISSING/HOLD로 명시 결정한다. 기존 불량 비트/좌우 결과는 보존한다. 이 선택을 팀의 최종 정책으로 기록하지 않는다.

## 6. 나중에 MFC·C++ 검사를 연결할 입력

현재는 현장 시험용 줄단위 접점이며 공통 최종 wire format은 별도 합의한다. MFC가 유일한 COM 소유자이고 C++ 검사 결과를 이 요청에 맞춰 전달하는 방향이다. Mega가 다음 상태와 출력 허용을 결정한다.

~~~text
INSPECT SESSION=FIELD_1020_01 PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN
TOP_RESULT FIELD_1020_01 1 1 CAMERA_MODULE PASS
~~~

MCP SIDE 요청의 실제 REQUEST 값을 읽어서:

~~~text
SIDE_RESULT FIELD_1020_01 1 2 PASS DEFECT
~~~

- TOP 품종: CAMERA_MODULE/MCP3008/UNKNOWN, UNKNOWN은 HOLD만 허용.
- 검사 판정: PASS/DEFECT/HOLD. TOP DEFECT는 품종에 따라 라벨/렌즈 누락, SIDE DEFECT는 핀 누락이다.
- SIDE는 LEFT·RIGHT를 모두 전달해야 한다. 카메라 모듈 SIDE는 NOT_REQUIRED이고 실행하지 않는다.
- 촬영/추론/통신 실행 실패는 INSPECT_ERROR session passage request로 FAULT 처리한다. 품질 불량으로 바꾸지 않는다.
- 이전 세션·회차·요청, 잘못된 검사 단계, 이미 소비된 결과는 거부한다. 재전송으로 서보를 재실행하지 않는다.
- 보조 준비: AUX_READY session passage MCP_LABEL_MISSING/MCP_PIN_MISSING/CAM_LENS_MISSING/HOLD. 회차/목표 경로가 맞아야 메인 전달을 시작한다. 장치 명령을 받았다는 ACK를 준비 완료로 대신 전달하면 안 된다.
- 외부 결과/LIVE의 SESSION은 PC가 **재사용하지 않는 새 이름**을 제공해야 한다. BENCH_LOCAL 기본 이름은 TEST 전용이며 외부 결과·오류·AUX 준비 응답을 받지 않는다. MCU 재시작에 걸친 고유성은 이 스케치만으로 보장하지 않는다. 최종 MFC 연결 시 세션 발급/수신 버퍼 정리·명령ID를 공통 계약에 맞춰야 한다.
- MODE LIVE는 START 전 PING session 및 이후5초 미만 주기 heartbeat를 요구한다. 단절 시 출력OFF·FAULT, 자동 재개 없음. MODE BENCH는 사람이 시리얼로 시험하는 기본 모드이며 heartbeat 단절 검출을 하지 않는다. LIVE에서 TEST 판정은 금지한다.

## 정지·복구·측정상의 한계

STOP 또는 !는 메인 출력·예약 재출발·서보 명령 시퀀스를 취소한다. 서보는 마지막 출력 설정점을 유지하며 실제 축은 그 점까지 움직일 수 있다. DETACH는 신호도 해제해 유지 토크가 사라질 수 있다. 하드웨어 비상정지·즉각적 물리 정지를 보장하지 않는다.

STOPPED/FAULT에서 자동 복귀/재개하지 않는다. BENCH에서는 벨트 OFF 상태에서 새 개별 서보 명령을 허용한다. FAULT 후 모터 재시험은 상태 확인과 RESUME이 필요하다. 기존 전체 AUTO를 다시 시작할 때는 미완료 제품/경로 확인 → CLEAR → HOME 준비 → 새 START가 필요하며, 중단한 AUTO 회차를 그대로 이어서 처리하지 않는다.

TOP 재진입, SIDE의 예상보다 이른 감지, 센서 미감지, 검사/준비 지연, 잘린/과도한 시리얼 입력은 제한 또는 FAULT로 처리한다. 두 센서만으로 센서를 지나지 않는 위치의 추가 투입까지 감지할 수는 없다. 센서 채터링이 반복되면 FILTER와 실제 배치를 대조한다.

로그는 비차단 RAM 큐로 전송하며 PC/UART가 막혀도 제어 기한을 기다리지 않는다. LOG_DROPPED가 증가하면 기록 불완전이다. 출력이 잦아든 뒤 STATUS로 현재 회차/요청·설정·상태를 확인한다. 영상·모터 파형·실제 정지/배출 시각을 이 로그로 계측한 것은 아니다.

## 이번 검증

- Mega2560 / arduino:avr1.8.8 / Servo1.3.0 컴파일 통과: Flash29,726/253,952 bytes, SRAM4,748/8,192 bytes. 새 스케치 경고 없음. 최초 전체 코어 빌드의 new.cpp 미사용 인수 경고는 별개다.
- [실제 스케치 포함 호스트 시험](../../../tests/bench/main_sorting/README.md) **86그룹 통과**. 센서·지연·서보 분기·추가이송 출력시각·STOP·중복/이전 결과·HOLD/FAULT·LIVE 단절·UART 막힘·millis 순환 등.
- Servo2객체는 설치된 라이브러리의 Mega Timer5 구간을 사용하며 메인 D2/D3 PWM Timer3과 충돌하지 않는 배정이다. 실제 파형·전원 부하 검증은 아니다.
- 포트 열기·업로드·실물 작동·정지 위치/반복성·실제 AI·MFC·보조 통합·DB 저장은 이번에 수행하지 않았다. 기존 스케치3개 해시를 보존했다. 커밋·푸시·PR·병합 없음.


</details>
