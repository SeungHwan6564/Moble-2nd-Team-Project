# 최신 2차 UI와 최종 MCU 제어 결합 보고

기준일: 2026-10-23 KST. **별도 소스 후보 결합·장비 없는 검증. 새 UI의 실제 장비 검증은 미실행.**

사용 설명서는 [MFC 쉬운 사용 설명서](MFC_쉬운_사용설명서_20261023.md), 전체 파일 출처는 [변경 명세](UI_MCU_CHANGES_20261023.md)와 `UI_MCU_SOURCES_20261023.json`을 본다.

## 1. 작업 영역과 원본

- 후보 폴더 이름: `final-mfc-ui-integration-20261023`. 이전 후보와 나란히 만든 독립 소스 복제본이다. 새 Git 브랜치·worktree·커밋은 만들지 않았다.
- 기존 소스: `final-integration-latest-20261022`의 실제 파일 721개. 최신 MFC `4758be3`에 FINAL-01~03·혼합 자동 인식·최신 API965ead3/Flask4922017을 결합한 상태다.
- UI 원본: `MFC_최신전달본_2026-10-22_2차.zip`. 빌드/IDE 캐시를 제외한 68개 원본 파일을 읽기 전용 비교 자료로 추출했다. 원본 ZIP·기존 후보를 덮어쓰지 않았다.
- MCU 규칙 근거: 보존된 `conveyor-label-side-fix-20261022`의 v0.3 `MainAuxController.cpp`와 `main_sorting_test.ino`. 후보의 과거 Arduino 폴더를 최신 펌웨어로 업로드하지 않는다.
- 최신 ZIP에는 과거 Serial/시연용 작업 코드도 포함돼 있으므로 전체 폴더를 그대로 덮어쓰지 않았다. 화면·그리기와 실제 제어/작업 처리의 출처를 파일별로 나눴다.

운영 설정·비밀번호·DB 데이터·기존 미전송 outbox·빌드 캐시를 복사하지 않았다. 검증용 저장 사진과 고정 모델은 유지했다. Git stage/commit/push/PR/병합, 운영 API/DB/Pi 변경은 하지 않았다.

## 2. ZIP에서 유지한 화면과 기능

| 영역 | 최종 처리 |
| --- | --- |
| 메인 메뉴/배치 | 최신 운전·점검/설정·환경 3개 메뉴, 상단 시작/정지, 점검 페이지 공통 상태 카드 |
| 운전 화면 | 5단계 공정 흐름, 확대된 3검사 이미지, 최근 결과 2×2 정보·툴팁, 별도 실시간 카메라 창 |
| 품질 | 3유형 카드·미확인 개수 배지·자동 알림/확인 이력·별도 품질 알림 창. 실제 집계 어댑터 미연결은 수신 대기로 표시 |
| 환경 | 온습도 그래프 2개, 최대300측정/500감사이력, 경고·센서오류·6.5초 만료, 측정/이벤트 CSV, PC 참고 기준 |
| 작업/레시피 | 최신 ZIP의 현재 작업/레시피 선택 2열 방향을 유지하고, 기존 실제 WorkOrders·로컬 초안 편집/선택·혼합 기준을 연결. 시연용 시작/가짜 레시피 적용으로 되돌리지 않음 |
| 알람/관리자 | ZIP 품질 확인 창과 기존 설비 오류·관리자 로컬 메모 창을 유지. 확인/메모와 서버 조치 완료를 구분 |
| 조회 | 최근 DB 검사·특정 양수 DB 회차·조회 중지. 실제 기존 CInspectionReader 오버로드 사용 |
| 수량 | 실제 `productionReceived`와 범위가 있을 때만 표시. 새 일반 조작 버튼과 겹치지 않도록 공정 헤더에 배치. 조회 횟수로 생산 수량을 만들지 않음 |

환경/품질 수신 코드는 단일 Serial·UI 스레드 스냅샷 원칙을 따른다. ENV가 들어와도 장비 FSM/준비 상태의 신선도를 대신 갱신하지 않는다. 환경 ACK가 없는데 적용됐다고 표시하지 않는다.

## 3. 기존 통합본에서 보존한 기능

`CSerialManager`, `CMegaBenchProtocol`, `CVisionIntegration`, `CInspectionWorker`, `CWorkOrderClient`, `CInspectionReader`, `COperatorManagement`의 기존 책임을 유지했다. Serial 전송부·비전 알고리즘·검사 모델·API/DB/Flask 제품 소스는 교체하지 않았다.

- 혼합 작업에서 TOP YOLO가 CAMERA_MODULE/MCP3008/UNKNOWN을 결정한다. 제품마다 작업·레시피 재선택을 강제하지 않는다.
- 카메라 정상 S1 / MCP TOP+SIDE 정상 S2, MCP 라벨 불량의 SIDE 필수·라벨 경로 유지·전체 원인 보존은 v0.3/기존 연결부에 유지된다.
- 현재 로컬 검사 이미지/결과가 일반 latest DB 조회에 덮이지 않도록 최신 UI에 이식했다. HTTP URL이 없는 직접 검사 이미지도 기존 바이트 증거로 표시한다.
- 검사 UUID와 서버 작업/DB 회차, MCU SESSION/PASSAGE/REQUEST를 구분한다. WorkOrderId를 INI 임의 숫자로 대신하지 않는다.
- 단일 Serial 소유, STOP 우선, OS 송신과 MCU 보고 구분, STOP/단절/재부팅 후 늦은 결과 무효화, CameraFresh, 회차 CLEAR/새 START 원칙을 유지했다.
- 상태 조회를 다중 행으로 원자 반영하는 기존 처리와 3초 만료 차단을 유지했다.
- 서버 조회 대상 선택은 latest 또는 양수 DB 회차로 기존 조회기에 전달하며, 잘못된 ID는 송신 전에 차단한다.

## 4. 일반 조작 3개와 명령 대응

일반 조작 버튼은 **운전 화면과 점검·설정** 양쪽에서 같은 처리기를 호출한다. 버튼을 누르기 전에는 명령 순서를 자동 실행하지 않는다.

| 사용자 동작 | 허용 상태/확인 | 내부 명령·완료 조건 |
| --- | --- | --- |
| 운전 준비 | 최신 전체 준비 정보, IDLE, 메인·보조/예약/서보 명령 정지, 명시적 HOME 이동 확인 | STATUS 전체 보고 → 필요 시 MODE BENCH → 필요 시 외부 SESSION echo+STATUS 일치 → 미준비 HOME1/2만 순차 → MODE LIVE 실제 보고 → PONG 확인. **START 없음** |
| 비움 확인·다음 검사 준비 | WAIT_CLEAR, 출력/예약 종료, 작업자의 실제 비움 확인 | 메인 정상: CLEAR. 보조 완료: VERIFYEMPTY의 비움 ACK/보조 상태 확인 후 CLEAR. IDLE·출력 종료 보고 및 전송부 CLEAR 증거 확인. **RESUME/START 없음** |
| 오류 복구 | STOPPED/FAULT, 최신 전체 정보/정지 출력, 원인 조치·실제 비움/정지 확인 | STATUS → 필요 시 BENCH의 HALT/모드 보고 → 필요한 VERIFYEMPTY → RESUME의 BENCH_RETRY_READY/보조 준비 보고 → CLEAR·IDLE. **HOME/LIVE/START 없음** |

이 처리는 `CCommandManager`에 붙은 **사용자 요청 절차**다. 센서→촬영→배출 같은 제품 공정 전이를 MFC에 새로 구현한 것이 아니다. 최종 허용·진행 판단은 기존 Mega FSM이다.

각 명령은 기존 전송기/응답 판정기를 사용한다. 준비 절차의 STATUS는 헤더 한 줄이나 직전 캐시가 아니라 전체 행 종료와 새 준비 보고까지 확인한다. 거부·응답 시간초과·통신 세대 변경·재부팅·현재 조건 소실 시 다음 명령을 발행하지 않는다. 중복 일반/개별 요청은 제한하지만 STOP은 언제든 우선한다. STOP은 절차 자체도 취소해 늦은 HOME 응답이 후속 HOME/LIVE/START를 만들지 못하게 한다.

LIVE heartbeat는 기존 약1초 PING/2.5초 PONG 제한을 유지한다. HOME 보고 기한 등 기존 제한을 UI 편의를 위해 느슨하게 바꾸지 않았다. 준비 완료는 실제 원점 센서·물리 배출 완료의 증거가 아니다.

## 5. 개별 8개 기능의 최종 위치

**점검·설정 → 상세 MCU 점검**의 별도 modeless 창에 보존했다. 같은 CommandManager에 요청하며 별도 Serial 핸들이 없다. 일반 절차 중에는 개별 명령을 끼워 넣을 수 없다.

| 개별 기능 | 실제 v0.3 명령 | 기존 제한·확인 |
| --- | --- | --- |
| SESSION | `SESSION <1~16자 A-Z/0-9/_/->` | BENCH_LOCAL 금지, 정지 IDLE/BENCH, 새 PC 세션 echo와 STATUS 일치 |
| HOME1 | `HOME1` | 외부 세션·정지 BENCH, 사용자 이동 확인, S1 목표 및 HOME_READY |
| HOME2 | `HOME2` | 동일, S2 실제 보고 |
| BENCH | IDLE에서는 `MODE BENCH`, 중단 상태에서는 `BENCH` | 현재 상태에 맞는 원래 명령. 수동 인계 HALT/출력 종료 확인 |
| LIVE | `MODE LIVE` | 유효 외부 SESSION·IDLE·실제 모드 보고/PING |
| VERIFYEMPTY | `VERIFYEMPTY` | 보조 완료/취소·출력 종료·사용자 확인·비움 ACK |
| RESUME | `RESUME` | BENCH·중단 상태·비움 ACK·MCU 실제 복구 응답. 이전 동작 재개 아님 |
| CLEAR | `CLEAR` | 보조 준비/비움·센서 CLEAR·필요한 RESUME 확인 후 IDLE |

상세 창에는 현재 MCU/신선도, BENCH/LIVE, SESSION 확인, HOME1/2, STOP/FAULT/거부 사유, 출력/예약/보조 상태, TOP/SIDE, 마지막 요청 결과를 표시한다. 최신 정보가 없을 때 표시 숫자를 현재 물리 상태로 오인하지 않도록 설명한다. ESTOP은 v0.3에서 입력 보고 계약이 없으므로 ‘정상’으로 만들지 않는다.

기존 수동 컨베이어/서보 시험 UI도 상세 창에 보존했지만, 기존 통합본에서 연결되지 않은 실제 wire 명령을 이번에 새로 만들거나 강제로 활성화하지 않았다. 시연 조작과 실장비 지원을 구분한다. 검토 문서의 서보 점검 UI 변경 보류에 따라 현재 총3서보 표시를 ZIP 과거4슬롯 시연판으로 바꾸지 않았다.

## 6. 실행한 검증

아래는 **이 후보에서 실행한 시험**이다. 숫자는 assertion/검사 단위가 서로 겹치므로 합산해 독립 실험 횟수로 표현하지 않는다.

| 검증 | 결과 / 근거 |
| --- | --- |
| MFC+PC Release x64 / Debug x64 | 모두 빌드 성공. `build/verification/Release-build.log`, `Debug-build.log` (최종 소규모 변경은 `Release-final-build.log`/`Debug-final-build.log`) |
| 새 준비·다음 검사·복구 | 172 assertion 통과. STATUS 전체 보고·SESSION·필요 HOME 순서·이미 준비된 축 생략·모드/PONG·메인 CLEAR·보조 VERIFYEMPTY→CLEAR·복구 BENCH→VERIFYEMPTY→RESUME→CLEAR |
| 새 절차 실패 처리 | 거부·timeout·단절·재부팅 후 후속 발행 없음, RESUME 중 NC ESTOP 거부 시 CLEAR/잠금 해제 없음, PONG 실패 STOP, HOME 대기 중 STOP 뒤 늦은 응답으로 후속 동작 없음. 재연결로 과거 비움 ACK를 잃었을 때 AUX_IDLE을 비움 증거로 가정하지 않고 기존 BENCH 취소 문맥에서 새 ACK를 요구 |
| 최신 UI와 기존 비전 | 86 검사 통과. 3메뉴/그래프/CSV/8개 상세 명령, 미연결 차단, 특정 DB 회차 입력, 1280×800/1600×900 버튼 영역, 로컬 이미지 표시, 검사 중복 소유 차단·STOP·timeout |
| 기존 PC 파이프라인 | Release/Debug 각각43. 저장 사진/실제 고정 ONNX·모의 SIDE, 실제 USB 카메라 아님 |
| 기존 MFC+전송+비전 | 111 (포함된 원래 MemoryChannel94), 기존 FINAL-02 운전113, 작업 바인딩46 |
| CameraFresh / 원자 STATUS | 각각44 / 401 통과 |
| 혼합 카메라→MCP→카메라→MCP | 87 통과. 저장 사진/MemoryChannel. TOP/SIDE·귀속·결과 송신 유지 |
| WorkOrders 실패 HTTP | 11 loopback 사례 통과. 지연·오류·중복/다른 회차 거부 포함 |
| 특정 회차 조회 | 81 loopback assertion 통과 |
| API Release | 빌드 성공. API 제품 소스 변경 없음 |
| 실제 로컬 MySQL/API/Flask | 새 전용 DB/임의 loopback 포트에서 원본 C++48·MFC→실제 저장 연결 종료코드0, 혼합92, 작업87·SQL/Flask5·작업 UI10, 저장/이미지49 및 최신 이력/통계/CSV/품질43 통과 |
| Flask 회귀 | 238 통과. 원본 제품 소스 변경 없음 |
| 환경/품질 모델 | 위172에 포함. 잘못된 ENV/중복 수신 거부·단절 신선도, 실제 집계 seam·최소표본/임계 경계·중복/시연 거부·확인과 수량 분리·만료 표시 |

실제 로컬 저장 영수증: `build/stack-fixtures/5609202a040e406ba5e46be4d483ad2d/result.json`. 자신이 시작한 DB/API만 종료했고 전용 DB 포트가 닫힌 것을 확인했다. 운영 주소에 새 결과를 저장하지 않았다.

UI 검증은 장치 설정을 비운 모의 프로그램에서 수행했다. 화면 렌더링 확인 때만 비활성 preview 창을 잠시 표시·숨겼으며 실제 COM/카메라는 열지 않았다. [화면 캡처](images/mfc-ui-20261023/operation.png)는 실생산 자료가 아니다.

초기 결합 과정의 검사 프로젝트 링크 누락, 잘못된 모의 CLEAR 순서(실제 STATE 응답 빠짐), 테스트의 ComboBox 이벤트 인자 누락을 수정한 뒤 최종 검증을 통과했다. MCU 안전 조건을 제거해서 해결한 것이 아니다.

## 7. DHT11·품질 계약의 현재 한계

### DHT11

최신 ZIP의 환경 UI 수신 계약은 `ENV,1,seq,device_ms,temp_c,humidity_pct,NORMAL|WARNING|CRITICAL|SENSOR_ERROR,muted,valid`다. **현재 기준 v0.3에는 이 송신·DHT11·부저·ENV_SET/ACK가 없다.** 실제 온습도나 MCU 기준 적용 성공으로 표시하지 않는다.

그래프·이력·CSV·경고 상태는 검증된 ENV 입력에서 작동하도록 보존했다. PC 참고 기준 편집은 MCU 제어와 분리하고 원격 MCU 적용 버튼은 미연동으로 남겼다. 향후 같은 Serial 소유 구조에서 프로토콜/주기/입력 오류/재부팅·threshold ACK를 담당자와 정해야 한다. 다른 Uno를 연결했다고 설비 Mega 준비가 된 것으로 간주하지 않는다.

### 품질·관리자

기존 서버에는 `/api/v1/quality/summary`, alerts/조치 API와 Flask 페이지가 있다. **API가 없다는 뜻이 아니다.** 최신 ZIP의 `CQualityMonitor/QualitySummary`는 별도 내부 UI 모델이며, 최신 서버의 품종별 window/최소수량/설정 임계·severity·서버 alert ID를 이 모델에 공급하는 실제 MFC 어댑터는 아직 연결되지 않았다. 이번에는 이를 가짜 집계나 latest 조회 카운트로 대체하지 않았다.

ZIP 고정 기준(100/60분/3%·5%)과 서버의 설정·TEMPORARY 정책, 알림 UUID/서버 ID·로컬 확인/서버 조치의 대응을 정하고 연결해야 한다. 서버 계약·품질 정책을 임의 바꿔 중복 판단을 없앴다고 주장하지 않는다. 운영 자동 감시를 활성화하지 않았다.

## 8. 남은 실물 문제와 다음 시험의 조건

| 항목 | 현재 구분 |
| --- | --- |
| v0.3/기존 정상 경로 | 과거 실물 성공 이력 유지. 이번 UI 결합에서 다시 실물 성공했다고 기록하지 않음 |
| S2 | 마지막 저장 연동 MCP 회차는 AI·저장 성공과 별개로 배출 여유 부족이 관찰됨. 타이밍 실측/조정 보류. 변경 없음 |
| 서보3 | 라벨 불량에서 중앙 유지·무음/무진동 이력. 전원/커넥터/D11/축 진단 결과 미확인. UI 결합으로 해결됐다고 기록하지 않음 |
| ESTOP | 별도 팀원 시험 ZIP과 기준 v0.3 차이 유지. 기준 v0.3 입력 계약 없음. 실제 NC 상태 미조회, 우회 없음 |
| 라벨 DEFECT+SIDE HOLD | 원본 원인/라벨 경로 보존. 미확정 최종 저장 정책을 임의 확정하지 않음 |
| 카메라 USB 재연결 | 분리 감지/신선도 차단 유지. 자동 복구 제약은 기존 재실행 운영 방침 유지 |
| 새 UI의 장비 연동 | 준비·비움·복구 묶음 버튼은 실물 미검증. 일반 모의 검증을 물리 안전 보증으로 취급하지 않음 |

장비 시험은 사용자의 별도 시작 지시 후, 사용 가능한 Mega의 실제 펌웨어/포트와 기존 공정 상태, 경로 비움·기구 간섭·전원 차단 수단을 확인하고 진행한다. 구동부 전원 분리 USB 상태에서 새 UI 연결/상태/거부 표시를 먼저 확인한 뒤 명시적으로 요청한 HOME·운전으로 넘어간다. 이미 완료한 개별 시험 전부를 처음부터 반복하는 계획은 아니다.

이번에 COM 연결·HOME/START/RESUME 실명령·모터/서보·펌웨어 업로드·운영 API 저장·Pi 배포는 실행하지 않았다.

## 9. 담당자 전달 초안

- **양승희:** 최신 운전/환경/품질 화면 유지 여부, 3일반 버튼/8상세 명령 위치, 2열 작업 UI와 실제 WorkOrders 동작, 최소 창 크기 확인 필요. 서버 집계와 품질 UI 모델의 대응은 후속 연결 필요.
- **우지훈:** 기존 WorkOrders/검사 저장·특정 회차 조회 계약은 변경 없음. 품질 summary의 서버 임계/window/severity와 MFC 내부 고정 기준, 환경 메시지와 설비 상태 신선도 분리 검토 필요.
- **김승환:** Flask 제품 소스 변경 없음. 같은 DB 회차·이미지·CSV·통계 회귀 통과. 품질 서버 조치와 MFC 로컬 확인의 의미 구분 유지 필요.
- **메인·보조 담당:** v0.3 수정 없음. 새 묶음 버튼의 실제 응답 순서와 S2/서보3/ESTOP 미해결을 별도 확인해야 함.

이는 보고 초안이며 팀원에게 메시지를 보내거나 GitHub에 게시하지 않았다.

## 10. EXE 실행 시 기본 카메라 설정

사용자 요청으로 `mfc/x64/Release/ManufacturingHMI.exe`만 실행하면 기본 카메라 설정을 읽도록 보완했다. `ManufacturingHMI.cpp::InitInstance`에서 창을 만들기 전에 EXE 위치를 구하고 `Core/CStartupConfiguration.h::ApplyDefaultPipelineConfiguration`으로 EXE 옆 `ManufacturingHMI.ini`를 기존 비전 어댑터에 전달한다. 기존 `CVisionIntegration` 자체는 변경하지 않았다.

명시 `MOBLE_PIPELINE_CONFIG`가 있으면 그 설정이 우선한다. Enabled=0·모의 시험이나 잘못된 명시 경로를 기본 live 설정으로 바꾸지 않는다. 기본 파일이 없으면 경로를 포함한 경고를 표시하고 기본 설정을 활성화하지 않는다. Windows 전역 환경/레지스트리를 바꾸지 않는다.

`integration/pc/MfcIntegration.props::CopyDefaultHmiConfiguration`은 실제 앱 빌드에만 `integration/pc/config/mfc.default.ini`를 배포한다. 이미 EXE 옆 INI가 있으면 덮어쓰지 않는다. Debug/Release 모두 Root=../../..로 같은 모델·레시피를 참조한다. 사용자 설정이 따로 없을 때 기본은 live/TOP0/LEFT1/RIGHT2이며 ApiEnabled=0이다. COM/HOME/운전 시작·운영 업로드 활성화는 자동 실행하지 않는다. 기존 별도 실행기는 보존하되 필수 사용 절차에서 제외했다.

이번에 실제 실행한 검증:

| 항목 | 결과/근거 |
| --- | --- |
| Release/Debug x64 | 모두 빌드 성공. `build/verification/startup-Release-build.log`, `startup-Debug-build.log` |
| 시작 설정 | 48검사 통과. 작업 폴더 독립, 한글/공백 경로, 명시 비활성/누락 경로 우선, 기본 누락 오류, 소스·두 빌드의 설정/자산 경로. `startup-configuration-checks.log` |
| 배포 target | 새 임시 출력 폴더에 실제 MSBuild target 실행. 누락 INI 복사, 사용자 편집 후 target 재실행 시 파일 해시 보존. `startup-deployment-checks.log` |
| 기존 PC/MFC/UI | PC Release/Debug, MFC111(기존94 포함), UI86/실패0 통과. `startup-pc-regressions.log`, `pc-Release.log`, `pc-Debug.log`, `mfc-checks.log`, `ui-compatibility-results.txt` |
| 원본/핵심 보존 | 출처 명세 갱신 후 원본721·보호551 해시 대조. `startup-source-preservation.log` |

이번 검증은 실제 MFC 앱/카메라/COM/장비/운영 API를 열지 않았다. UI 시험은 자체 진입점과 비활성 설정을 사용해 기본 live 설정의 영향을 받지 않는다. 새 EXE를 사용자가 열었을 때 TOP/LEFT/RIGHT가 실제 수신 중인지 확인하는 것은 아직 남아 있다. API·DB·Flask 제품 소스를 바꾸지 않아 이전 저장 검증을 새 실물 성공으로 재기록하지 않는다.
