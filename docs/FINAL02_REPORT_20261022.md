# FINAL-02 — MFC와 Mega v0.3 운전 명령 연결 결과

작성일: 2026-10-22 KST. **소프트웨어 연결 및 장비 없는 검증 완료. 실제 Mega 연결·운전은 미실행.**

사용자 최신 확인: Mega는 현재 다른 사람이 사용 중이다. 이번 작업에서는 COM4를 포함한 실제 포트를 열지 않았고, 펌웨어·전원·모터·서보·실카메라를 조작하지 않았다. 이미 완료된 Arduino·카메라 개별 시험을 반복하지 않았다.

## 1. 작업 영역과 유지한 기준

- 작업 폴더: `final-integration-20261022`, 브랜치 `codex/final-integration`.
- HEAD: 최신 양승희 MFC 기준 `4758be3c22d664cb00632578b6616f0066e1a565`, 변경하지 않음.
- FINAL-01의 API·MySQL·Flask·특정 회차 조회·PC 비전 결합을 유지했다.
- 실제 프로토콜 기준은 별도 보존된 `conveyor-label-side-fix-20261022`의 v0.3이다. 이 worktree에 남아 있는 과거 Arduino 코드로 대체하지 않았다.
- Arduino FSM·핀·타이밍·서보 각도·라벨 정책, YOLO 모델/qualified-v2·OpenCV 알고리즘·카메라 관리, API 계약·DB 스키마는 변경하지 않았다.
- Git은 FINAL-01~05 로컬 미커밋 통합 방식을 유지했다. stage/commit/push/PR/병합하지 않았다. 원본 작업 영역과 담당자 브랜치를 수정하지 않았다.

[v0.3 프로토콜 상세](FINAL02_PROTOCOL_V03.md) · [이번 파일·함수 변경표](FINAL02_CHANGE_INDEX.md) · [파일 해시](FINAL02_SOURCES.json) · [양승희 전달 초안](FINAL02_REVIEW_DRAFT.md)

## 2. 실제 연결한 기능

기존 `CSerialManager`의 단일 송수신 경로를 확장하고, `CDataManager`에서 MCU 보고를 해석하며, `CCommandManager`가 사용자 요청과 후속 보고를 연결한다. 제품 이송·검사 순서·분류 여부는 계속 Mega가 결정한다. PC에 별도 공정 FSM을 만들지 않았다.

기존 **점검·설정 → Arduino USB Serial** 영역에 세션 등록, HOME1, HOME2, BENCH, LIVE, 비움 확인, 복구 승인, 회차 정리 버튼을 배치했다. 기존 운전 시작·정지 버튼을 사용한다. 새 페이지를 만들지 않았다. HOME과 비움/복구는 사용자가 확인한 뒤에만 요청하며 연결·재부팅만으로 실행되지 않는다.

| 연결 항목 | MFC 처리 | 확인 근거와 한계 |
| --- | --- | --- |
| 외부 세션 | 새 16자 세션 생성·검증, SESSION 송신 | OS 송신 → 일치하는 SESSION echo → 일치하는 STATUS 필요. echo만으로 준비 완료 아님 |
| MCU 준비 | STATUS 전체 필드, 보조 상태, HOME_READY, 시간·센서 CLEAR 대조 | 일부 STATUS만 남아 다음 명령의 완료로 쓰이지 않도록 새 보고 전체를 기다림 |
| HOME | 명시 HOME1/HOME2 요청 | 목표 명령 echo + 후속 HOME_READY. 축 위치를 계측한 결과가 아님 |
| 운전 시작 | 기존 시작 버튼 → START | 외부 세션·준비·LIVE/PONG 및 기존 작업/레시피/카메라 조건 모두 필요 |
| LIVE 연결 유지 | 약 1초 PING, 세션 PONG 확인 | PC 응답 대기 2.5초·상태 유효 3초. MCU의 기존 5초 가드는 그대로 |
| STOP | 다음 쓰기에서 `!` 최우선, 대기 중 일반 명령·검사 결과 취소 | 진행 중인 OS 쓰기는 회수할 수 없음. HALT와 물리 정지는 별개 |
| 복구 | BENCH / VERIFYEMPTY / RESUME / CLEAR를 별도 요청 | CLEAR의 송신·응답·IDLE·출력/보조 상태가 확인돼야 PC 송신 잠금 해제 |
| 검사 결과 | 기존 TOP_RESULT/SIDE_RESULT/INSPECT_ERROR 유지 | 현재 연결·외부 세션·passage/request/VIEW·검사 대기 상태 일치 필요 |
| 재연결·재부팅 | 세션·준비·검사 문맥 무효화 | STOP 잠금 유지. 자동 HOME/START/RESUME 없음 |

명령 ID를 가진 MCU ACK가 원래 프로토콜에 없으므로 새 ACK를 만들어 표시하지 않았다. 요청 대기·OS 송신 완료·MCU 후속 보고·결과 확인 불가를 구분한다. 주기 STATUS는 마지막 STOP 이력을 덮어쓰지 않는다.

## 3. 실제 명령과 기존 클래스의 대응

| MFC 요청 | MCU wire 명령 | 완료 관측 |
| --- | --- | --- |
| 세션 등록 | `SESSION <1~16자 A-Z/0-9/_/->` | 해당 세션 echo + 전체 STATUS. BENCH_LOCAL 예약값 거부 |
| HOME1 / HOME2 | `HOME1` / `HOME2` | 해당 목표 echo + HOME_READY |
| BENCH/LIVE 전환 | IDLE에서는 `MODE BENCH` / `MODE LIVE` | MODE echo + 전체 STATUS |
| 정지/FAULT에서 BENCH | `BENCH` | BENCH_MANUAL_TAKEOVER HALT + BENCH/정지 출력 보고 |
| 운전 시작 | `START` | 해당 세션의 STATE RESTART_WAIT 또는 WAIT_PRODUCT |
| 연결 유지 | `PING <session>` | `PONG SESSION=<session>` |
| 운전 정지 | `!` | USER_BANG 또는 USER_STOP HALT. 실제 정지 보증 아님 |
| 비움 확인 | `VERIFYEMPTY` | OPERATOR_AUX_EMPTY_ACK + 보조 API_IDLE. 작업자 확인이며 센서 증명 아님 |
| 복구 승인 | `RESUME` | BENCH_RETRY_READY + 보조 READY/STOP_LATCH 해제 보고 |
| 회차 정리 | `CLEAR` | OPERATOR_EMPTY_ACK + STATE IDLE/출력 0 + 전체 준비 보고 |
| 조회 | `STATUS`, `LINK_STATUS`, `HELP` | 기존 형식 해석. HELP 배너는 재부팅과 구분 불가하여 준비 무효화 |
| 검사 응답 | `TOP_RESULT`, `SIDE_RESULT`, `INSPECT_ERROR` | 기존 회차 결합/송신 규칙 유지. 실행 오류를 품질 HOLD로 바꾸지 않음 |

세부 수신 필드·MCU 허용 조건과 원문 출처는 프로토콜 문서를 따른다. PC 제한은 일부 MCU 허용 범위보다 보수적이다. 예를 들어 AI 운전 START는 LIVE, HOME은 정지 BENCH·확인된 외부 세션에서 요청한다.

## 4. 준비·시작·STOP·복구 흐름

### 운전 준비와 시작

사용자가 연결 → 전체 STATUS 확인 → 정지 BENCH에서 세션 등록 → HOME1/HOME2 각각 명시 요청 → 준비 보고 확인 → LIVE 요청 → 해당 세션 PONG 확인 → 작업/레시피·영상 등 기존 시작 조건 확인 → 기존 운전 시작 버튼으로 START 요청.

START의 OS 송신만으로 화면을 운전 상태로 바꾸지 않는다. MCU의 STATE 보고를 사용한다. 센서가 제품을 감지하면 MCU가 회차와 검사 요청을 만들고, 기존 PC 비전 연결부가 해당 요청에만 응답한다.

### STOP

일반 요청 또는 검사 결과 대기 중에도 STOP을 우선한다. 이전 검사 문맥·대기 결과를 무효화하고 후속 상태가 IDLE이라고 해서 STOP 잠금을 임의로 풀지 않는다. HALT 기록과 현재 MCU 보고는 구분한다.

### 복구는 종료 원인에 따라 다름

1. **메인 정상 PASS 완료:** 보조 API_IDLE이므로 VERIFYEMPTY는 MCU가 거부한다. 작업자가 제품·경로를 비웠는지 확인한 뒤 CLEAR.
2. **보조 불량/HOLD 완료:** 작업자 확인 → VERIFYEMPTY → 보조 비움 보고 → CLEAR.
3. **STOP/FAULT 취소:** 필요 시 명시 BENCH → 작업자 확인/VERIFYEMPTY → RESUME → CLEAR. RESUME만으로 PC STOP 잠금을 풀지 않는다.

CLEAR 이후에도 자동 HOME·START·제품 재처리는 없다. 다음 운전은 사용자가 요청한다. 재연결 때는 이전 세션 확인도 무효이므로 새 준비가 필요하다. 완료된 개별 시험을 다시 하라는 의미가 아니다.

## 5. 이번 최종 소스에서 재실행한 검증

| 검증 | 실제 결과 | 범위 |
| --- | --- | --- |
| 통합 MFC x64 Debug / Release | 모두 빌드 성공 | PC 통합 활성 구성 |
| 일반 MFC x64 Release | 빌드 성공 | PC 통합 비활성 구성 호환성 |
| ASP.NET API Release | 빌드 성공, 경고0·오류0 | FINAL-01 서버 소스 유지, 실제 운영 API 실행 아님 |
| FINAL-02 운전 명령 | **113 assertion 통과** | MemoryChannel + v0.3 형식의 응답 fixture. 실제 MCU 실행 아님 |
| 기존 통신·MFC·비전 연결 | **111 assertion 통과** | 기존 기반 94개 포함 |
| PC 비전 회귀 | **Debug 43 / Release 43 통과** | 저장 TOP 이미지의 실제 ONNX 추론·합성 SIDE, 실제 카메라 아님 |
| 숨김 MFC UI 회귀 | **41개, 실패 0** | 기존 화면/작업/레시피/알람·추가 준비 버튼. COM 없음 |
| 저장 포함 PC / MFC 시험 | **48 / 121 통과** | 아래 독립 로컬 API 사용. 기존 기반 검증 포함 |
| 로컬 저장 → 조회·이미지 | **23개 통과** | 전용 MySQL8.2·loopback ASP.NET API·원래 Flask test_client |
| 원본 보존 | **통과** | 원본 Git 작업 영역5개/2219파일, 별도 v0.3 39파일, FINAL-01 변경 허용 범위 대조 |

포함된 기반 assertion을 합산해 전체 독립 시나리오 수로 표현하지 않는다. FINAL-01의 조회 경계81·API 계약/전용 MySQL·Flask65 등 과거 결과는 해당 보고에 보존했다. 이번에는 변경되지 않은 모든 시험을 반복했다고 주장하지 않는다.

운전 시험은 세션 성공/거부/잘못된 문자열, HOME 미준비 차단, 준비 후 START, LIVE PONG/타임아웃, STOP 선점/늦은 결과 폐기, 복구 순서 위반, 재연결/재부팅/다른 세션, 상태 만료, 중복 요청·다른 회차·TOP/SIDE 송신을 확인했다. 모의 운영 입력을 시험에서 명시적으로 제공했다.

로컬 저장 시험은 새 전용 datadir와 임시 포트의 DB/API만 사용했다. passage3건·검사 결과7건과 MFC 특정 회차/Flask/이미지 대응을 확인했고, 소유 프로세스 종료·DB 포트 닫힘도 확인했다. 운영 API/MySQL/Pi는 사용하지 않았다. 새 패키지를 설치하지 않았다.

### 시험 중 발견해 보완한 사항

- 준비 명령 직후 이전 STATUS 부분 보고가 남아 완료로 판단될 수 있어, 다음 명령은 새 준비 정보 전체가 완성된 뒤 완료 처리하도록 수정했다. 최종 113개와 전체 회귀를 다시 통과했다.
- 기존 통신 시험은 새 외부 세션 확인을 전제로 하도록 fixture만 보완했다. STOP 이후 같은 manager의 재연결로 잠금을 풀던 UI fixture는 독립 연결 fixture로 분리했다. 기존94개 검증 조건을 제거하거나 실제 경로 제한을 우회하지 않았다.
- 최초 실패 로그도 로컬 검증 폴더에 보존했다. 현재 통과 결과와 구분한다.

재현 명령(모두 저장소 루트, 기존 설치 도구 사용):

```powershell
cmd.exe /d /c tests\integration\run_final02_checks.cmd
./tests/integration/run_pc_mfc_checks.ps1
python integration/pc/tests/run_storage_stack.py
python tests/integration/final02_preservation.py
```

저장 시험은 FINAL-01과 동일한 기존 Python 의존성·dotnet·MySQL 환경이 필요하다. 도구 경로/환경, 이번 로그·전용 DB 영수증 위치는 로컬 `build/verification/final02-summary.json`에 기록한다. 빌드 산출물·실행 데이터는 Git 게시 대상이 아니다.

## 6. 기존 MFC·비전·API에 미친 영향

실제 통신 경로의 운전 제한을 해제하는 대신 MCU 준비 근거를 추가했다. 시뮬레이션 운전 흐름은 유지한다. 최신 작업/레시피·알람 화면과 API 조회, 검사 소유권/currentInspection, TOP/SIDE 비전 호출·중복 실행 방지·결과 송신은 기존 구조를 유지했다.

준비 버튼은 기존 Serial 카드 안에 추가했다. MANUAL 개별 벨트/서보 조그 명령은 이번 연결 대상이 아니므로 실제 지원으로 표시하지 않는다. 기존 페이지를 새로 설계하지 않았다.

FINAL-01의 특정 DB 회차 조회와 API·이미지 대응은 실제 새 전용 로컬 저장 회귀로 유지됨을 확인했다. 모델/알고리즘·API 계약·스키마·촬영 관리 소스는 FINAL-01 시점과 해시가 같다.

## 7. 실제 Mega 연결 전 남은 조건

**현재 실제 START는 아직 전체 시연 준비 완료가 아니다.** 기존 MFC의 서버 활성 작업·적용 레시피 바인딩은 별도 미완료 항목이다. FINAL-02는 이 제한을 제거하거나 가짜 활성 작업을 만들지 않았다. 실제 제품 운전 전에 운영할 작업·레시피 데이터를 MFC가 실제 API에서 받도록 연결해야 한다. 현재 START가 그 조건에서 차단되면 정상적인 제한이다.

실제 장비를 사용할 수 있을 때 사용자 별도 승인 후:

1. 다른 사용자의 Mega 작업이 끝났는지 확인하고 단독 USB 소유를 확보한다. 현재는 다른 사람이 사용 중이므로 연결하지 않는다.
2. 기존 v0.3을 유지하고 포트는 그때 다시 확인한다. COM4를 상수로 고정하거나 자동 연결하지 않는다.
3. 준비 보고/세션을 먼저 확인하고, HOME·LIVE·START는 사용자가 단계별로 명시 요청한다. 기존 정상 배출 개별 시험 전체를 재시작하지 않는다.
4. 실제 활성 작업/레시피와 PC 비전 소유권·카메라 신선도를 연결한다. 운영 데이터 생성·변경은 별도 승인 대상이다.
5. 정지 수단·제품/기구 상태와 미완료 회차를 확인한다. HOME_READY·출력0·작업자 비움 확인을 물리 센서 증거로 해석하지 않는다.

## 8. FINAL-03에서 확인할 것 — 이번에는 미실행

- 세션·HOME·LIVE 준비 보고 후 실제 시작 버튼의 START가 한 번만 적용되는지.
- TOP INSPECT의 연결/세션/회차/요청과 실제 새 사진·YOLO·TOP_RESULT가 일치하는지.
- 정상 카메라 모듈은 기존 S1 경로, MCP는 MCU의 SIDE 요청 후 실제 LEFT/RIGHT·SIDE_RESULT와 기존 S2 경로로 이어지는지.
- 라벨 불량 MCP가 SIDE를 마친 뒤 라벨 경로를 유지하며 핀 불량 원인도 보존하는지. 펌웨어 정책을 바꾸지 않음.
- 일반 명령/추론 대기와 STOP 경합, 늦은 결과 폐기·복구 후 자동 재출발 없음이 실제 USB에서도 유지되는지.
- 상태/검사/처분/물리 배출·저장 완료를 구분하는지. 운영 API 저장과 같은 회차·이미지 조회는 승인된 다음 범위에서 확인할 것.

LABEL DEFECT + SIDE HOLD의 PC/API 집계 정책은 기존 미정 항목으로 남긴다. 검사 실행 실패를 HOLD로 바꾸지 않는다. MCU boot UUID/명령 ID ACK/배출 센서가 없는 한계도 이번에 프로토콜을 늘려 해결하지 않았다. BENCH의 수동 HOME은 LIVE heartbeat 대상이 아니므로 PC 단절이 즉각적인 물리 정지를 보증하지 않는다.

## 9. 완료와 대기

FINAL-02 소프트웨어 연결·장비 없는 검증은 완료했다. 변경 보고는 초안만 작성했고 양승희 등에게 발송하지 않았다. 실제 Mega 연결·FINAL-03·운영 저장·Git 게시를 시작하지 않고 사용자 다음 지시를 기다린다.
