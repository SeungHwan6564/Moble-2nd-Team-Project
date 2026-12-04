# FINAL-02 — 실제 Mega v0.3 Serial 계약 대조

기준: 별도 보존된 `conveyor-label-side-fix-20261022`의 MainAuxController.cpp와 main_sorting_test.ino. 이 문서에서 언급하는 펌웨어는 현재 worktree의 과거 Arduino 파일이 아니다. FINAL01_SOURCES.json의 firmware_reference 해시와 대조한다. 원문 읽기만 했으며 수정·컴파일·업로드하지 않았다.

## 명령·응답과 조건

| MCU 명령 | 원문 처리 조건·실제 응답 | MFC 접점 |
| --- | --- | --- |
| `SESSION name` | MainCore IDLE에서 1~16자 A-Z/0-9/_/-. BENCH_LOCAL 예약 금지. `SESSION=<name>: use a fresh ...` 출력. 다른 이름이면 회차/요청 카운터 초기화, heartbeatSeen=false | 세션 등록 버튼이 GUID 기반 새16자 이름 생성. OS 송신→해당 이름 echo→STATUS 이름 일치 후 확인. 전송/echo만으로 확인하지 않음 |
| `MODE BENCH/LIVE` | IDLE에서만 변경. `MODE=BENCH` 또는 `MODE=LIVE`. LIVE 진입 자체가 START 아님 | 기존 명령 관리자의 SET_MODE 요청을 실제 wire로 변환. 완전한 STATUS에서 MODE 확인 |
| `BENCH` | 통합 dispatch가 LIVE 해제 및 haltAll. 메인/보조 취소, `HALT REASON=BENCH_MANUAL_TAKEOVER`. FAULT는 해제하지 않음 | LIVE에서 STOP/FAULT 복구 전 명시 BENCH 요청. IDLE의 일반 모드 변경과 구분. 자동 실행 안 함 |
| `HOME1/HOME2` | IDLE 또는 정지 BENCH의 수동 허용 조건. 등록 HOME 각도로 moveAxis. `S1/2 TARGET_CMD=...` 및 상태의 `HOME_READY`. 첫 attach 위치·속도 제한은 물리 보증 아님 | 정지 BENCH·외부 세션·보조 준비 확인 후 명시 버튼. target echo와 후속 HOME_READY 보고 대조. 자동 HOME 없음 |
| `START` | IDLE, 세션·TOP/SIDE/MOVE2 시간, HOME1/2, 두 센서100ms CLEAR, 카운터 미소진. LIVE는 외부 SESSION+5초 미만 PING 필요. 통합은 auxReady 및 handoff NONE/EMPTY_CONFIRMED 필요 | 기존 운전 시작 버튼→START. 별도 PC 공정 FSM 없음. `STATE=RESTART_WAIT` 또는 `STATE=WAIT_PRODUCT` 관측을 요청 결과로 기록. 모터 실측 완료가 아님 |
| `PING name` | 외부 등록 세션과 같으면 `PONG SESSION=name`; 다르면 `ERROR SESSION_MISMATCH` | LIVE에서 약1초마다 단일 Serial writer로 전송. 일반 명령 대기 중에도 유지. 다른 세션 PONG 무시 |
| `STOP` / `!` | `!`는 수신 문자 단계에서 즉시 haltAll. 양 벨트·예약·서보 추가 명령 취소. `STATE=STOPPED/FAULT`, `HALT REASON=USER_BANG/USER_STOP ...` | 우선 `!\n` 송신. 일반/검사 대기열 폐기. 이미 시작된 OS 쓰기는 되돌릴 수 없으며 다음 쓰기에서 STOP 우선. HALT만으로 물리 정지 판정 안 함 |
| `VERIFYEMPTY` | 메인 allOutputsOff, WAIT_CLEAR/STOPPED/FAULT. 보조 API_DONE(6) 또는 API_CANCELLED(7)에서 auxConfirmEmpty 성공 필요. `OPERATOR_AUX_EMPTY_ACK PHYSICAL_SENSOR_PROOF=0 ...` | 사용자 실제 비움 확인 다이얼로그 후 요청. 보조 IDLE(0) 보고 대조. 센서 증명으로 표시하지 않음 |
| `RESUME` | 정지 BENCH, 보조 API_IDLE·needsEmptyConfirmation=false. Aux resume 후 MainCore 정지 복구 확인. 기존 제품 회차가 있으면 STOPPED, 없으면 IDLE. `BENCH_RETRY_READY: ... old AUTO stays aborted` | VERIFYEMPTY 확인 후 별도 요청. 보조 STOP_LATCH0·READY1 보고 필요. 이것만으로 PC STOP 잠금 해제하지 않음 |
| `CLEAR` | 통합 auxReady/handoff 조건, 메인 정지·서보 명령 정지·두 센서 CLEAR. `OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE=...` 후 `STATE=IDLE` | 비움 확인 후 별도 요청. writer의 실제 CLEAR 송신/echo/IDLE 근거와 전체 출력/보조 준비 보고가 모두 맞아야 명시 PC 복구 완료. 자동 START 없음 |

메인 정상 PASS는 보조 API_IDLE이므로 VERIFYEMPTY가 거부된다. 이때는 실제 비움 확인 후 CLEAR를 사용한다. 불량/HOLD 보조 완료는 VERIFYEMPTY→CLEAR, STOP/FAULT 취소는 필요 시 BENCH→VERIFYEMPTY→RESUME→CLEAR다. 세 경로를 한 순서로 억지로 통일하지 않는다.

## 준비 상태 수신

v0.3 STATUS는 한 줄이 아니다. 통합 LINK_STATUS/LINK_AUX, STATUS 헤더, MAIN_PWM, SET_TOP/SIDE/MOVE2, S1/S2 MOVING·HOME_READY, TOP/SIDE_CLEAR, 마지막 CLEAR_MS 줄을 모아 확인한다. 필요한 필드가 빠지거나 전체 수신이 늦으면 준비 미확인이다.

- STATUS 헤더: `STATUS STATE=... MODE=... SESSION=... PASSAGE=... REQUEST=...`
- 상태 전이: `STATE=... SESSION=... PASSAGE=... MOTOR_PWM=...`
- 검사 요청: `INSPECT SESSION=... PASSAGE=... REQUEST=... VIEW=TOP|SIDE_LEFT_RIGHT PRODUCT=...`
- LINK_AUX의 API phase: IDLE0/PREPARING1/SETTLING2/PREPARED3/WAIT_OUTPUT4/RUNNING5/DONE6/CANCELLED7.
- 준비 명령을 보낸 뒤 이전 부분 STATUS로 완료 처리하지 않도록 새 준비 보고 전체를 기다린다.
- HOME_READY와 PWM0은 MCU의 명령/출력 보고다. 물리 위치·벨트 정지·상자 배출·DB 저장의 증거가 아니다.

## 검사 결과 송신

- `TOP_RESULT session passage request CAMERA_MODULE|MCP3008|UNKNOWN PASS|DEFECT|HOLD`
- `SIDE_RESULT session passage request left right`
- `INSPECT_ERROR session passage request`

MainCore matchRequest는 externalSessionBound, 세션·현재 passage·현재 request·WAIT_TOP_RESULT/WAIT_SIDE_RESULT·현재 기한을 확인한다. MFC도 연결 세대·외부 세션 확인·현재 상태·회차/요청/VIEW를 대조한다. UNKNOWN은 HOLD와 함께만 사용한다. 실행 실패는 INSPECT_ERROR이며 품질 HOLD로 바꾸지 않는다. TOP 이후 SIDE 이동/검사 필요 여부와 배출은 계속 MCU가 결정한다.

## 기한·무효화

- MCU: processActive LIVE에서 PING이 없거나 마지막 PING 이후5초 이상이면 PC_HEARTBEAT_TIMEOUT FAULT. 통합 보조 후처리 중에도 해당 가드를 유지한다.
- PC 추가 정책: 약1초 PING, 응답 대기2.5초, 상태/전체 준비 보고3초 유효성. 이 값은 MCU 설정을 바꾼 것이 아니다. 기한이 지나면 운전 요청을 차단하고 가능한 연결에서 STOP 요청을 우선한다.
- UI가 멈추면 PC PING도 멈추고 MCU의 독립5초 가드가 남는다. PC/OS/물리 정지 시간을 보증하지 않는다.
- 단절/재연결: 세대·외부 세션·준비·검사 문맥 무효. STOP 잠금 유지. 자동 SESSION/HOME/START/RESUME 없음.
- 부팅 배너 또는 확인된 세션의 불일치: 준비/진행 명령·이전 검사 문맥 무효. MCU는 부팅 UUID를 별도로 주지 않으므로 banner/세션/세대와 새 외부 SESSION을 사용한다.
- HELP도 같은 MAIN_SORTING_TEST 배너를 출력하므로 재부팅과 구분할 추가 wire 정보가 없다. 보수적으로 준비를 무효화한다. 운전 중 HELP를 준비 유지용으로 사용하지 않는다.

## 작업·레시피 조건의 범위

실제 START는 위 MCU 조건뿐 아니라 기존 MFC의 API 연결·활성 작업·품종/레시피·실제 카메라 신선도·검사 소유권 조건을 유지한다. FINAL-02 시험은 이 운영 입력을 명시적인 모의 스냅샷으로 제공한다. 실제 작업/레시피 API 바인딩은 아직 기존 미완료 항목이며, 실제 START 전 연결되어야 한다. 이를 임의의 참값·가짜 작업으로 우회하지 않았다.
