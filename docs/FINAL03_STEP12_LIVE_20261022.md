# FINAL-03 STEP 1〜2 — 운영 혼합 작업·비구동 통신 기록

최초 기록: 2026-10-22 18:04 KST. 최신 상태는 이 문서의 후속 기록과 PROJECT_STATUS.md를 우선한다.

현재 단계: **혼합 작업3 전환·v0.3 복원·MFC SESSION/3카메라 실제 수신 확인 완료. 운영 API 재접속 불가로 최신 작업 바인딩은 미완료. 실제 구동은 별도 승인 대기.**

## 범위와 보존

이번 요청은 STEP 1 운영 혼합 작업 준비와 STEP 2 실제 비구동 통신까지다. 이미 완료한 Arduino·카메라 개별 시험은 반복하지 않는다. 소스 변경/빌드/펌웨어 업로드·모터/서보/HOME/START/CLEAR/RESUME·운영 검사 신규 저장·Git 게시는 하지 않는다. 운영 작업 변경과 COM 개방은 각각 사용자 명시 승인이 필요하다. 원본 및 로컬 미커밋 전략을 유지한다.

실제 최종 기준: codex/final-integration / 4758be3c22d664cb00632578b6616f0066e1a565. FINAL-01/02/02.5/03과 MIXED_AUTO_RESTORE 보고를 실제 소스와 대조했다. 혼합 복구 manifest의 제품/설정13파일과 시험10파일의 해시가 현재 소스와 일치한다. Git HEAD/브랜치 불변, staged 파일 없음.

## A. 운영 API 실제 조회

모든 요청은 `http://192.168.0.101:5000`에 대한 GET이며 운영 POST는 아직 없다.

| 시각 KST | 경로 | HTTP | 실제 의미 |
| --- | --- | --- | --- |
| 17:59:45 | /api/v1/health | 200 | API 실행 중. DB NOT_CHECKED, ready_for_inspections=false |
| 17:59:47 | /api/v1/work-orders/current | 503 | WORK_ORDER_DATABASE_UNAVAILABLE, 현재 작업 미확인 |
| 17:59:50 | /api/v1/work-orders/2 | 503 | 작업2 미확인 |
| 18:00:18 | /api/v1/database/health | 503 | DATABASE_UNAVAILABLE / UNAVAILABLE |
| 18:03:28 | /api/v1/health | 200 | 사용자 SSH 재연결/서버 재실행 후 API 응답 |
| 18:03:29 | /api/v1/database/health | 200 | CONNECTED/SELECT1 성공. schema_verified=false, ready_for_inspections=false |
| 18:03:29 | /api/v1/work-orders/current | 200 | ID2 / FINAL03_CAM_01 / CAM_TOP@qualified-v2 / RUNNING |
| 18:03:29 | /api/v1/work-orders/2 | 200 | 같은 ID2, ended_at=null |
| 18:03:29 | /api/v1/mfc/inspections/latest | 200 | 기존 DB 회차1/MCP3008/DEFECT 조회. 세 image_url은 null |

사용자는 SSH 연결이 끊겼었으며 재연결 후 서버를 열었다고 보고했다. 복구 전후 HTTP 결과는 확인했지만 원격 로그/터널 자체를 에이전트가 직접 관측한 것은 아니다. SSH 터널 창은 API를 쓰는 동안 유지해야 한다.

원시 근거는 로컬 build/verification/final03-step12-api-readonly.json, final03-step12-db-health.json, final03-step12-api-after-tunnel.json이다.

현재 활성 혼합 작업은 없다. current는 작업2만 반환했고 기존 계약은 활성 작업 하나를 제한한다. **모든 과거 작업 목록 조회 API는 없으므로 종료된 혼합 작업의 존재 여부까지는 확인할 수 없다.** 작업번호를 추측하거나 여러 작업을 무작위 조회하지 않는다. 기존 회차1은 조회되지만 작업2의 전체 검사 목록·서버 이미지 파일 보존은 현재 API 결과만으로 확인 불가다. 위 image_url null을 삭제 증거로 해석하지 않는다.

## B. 운영 전환 계획 — 승인 전 전송 금지

실행 직전 current/작업2를 재조회한다. 이미 같은 혼합 RUNNING 작업이 있으면 중복 생성하지 않는다. 다른 작업 또는 상태가 예상과 다르면 중단하고 보고한다.

1. `POST /api/v1/work-orders/2/finish`, 빈 본문. 실제 Repository는 work_orders.id2의 status를 COMPLETED, ended_at을 서버 시각으로 갱신한다. passages/results/images를 수정·삭제하는 SQL은 없다. 최초 종료 시각을 유지하는 재요청 계약이 있다.
2. 종료 응답과 current를 확인한 뒤 `POST /api/v1/work-orders/start`, JSON:

```json
{
  "request_id": "bc19fd99c2084dc4be6e1dbf3e77f557",
  "name": "FINAL03_MIXED_20261022",
  "recipe_version": "MIXED_AUTO@qualified-v2"
}
```

현재 계약은 생성+RUNNING을 한 요청으로 처리한다. 별도 생성 API/별도 장비 START가 아니다. 응답201 STARTED 또는 동일 요청의200 ALREADY_STARTED와 실제 work_order_id/name/token/status를 대조한다. 새 ID를 예측하지 않는다. 불명확한 응답에 새 UUID로 무조건 재전송하지 않는다.

3. GET current, GET 새 반환ID, GET2로 상태를 다시 확인하고 MFC가 같은 ID/token을 실제 API에서 읽도록 연결한다. 검사 제출 POST는 하지 않는다.

초안 원본: build/verification/final03-step12-transition-draft.json. 사용자가 이 전환을 승인하기 전에는 실제 POST를 전송하지 않는다.

## C. 최종 MFC 실행 준비

| 항목 | 확인 결과 |
| --- | --- |
| 실행 파일 | mfc/x64/Release/ManufacturingHMI.exe, 2026-10-22 17:35:08 KST 빌드 |
| EXE SHA256 | 92ceddf9ac256b65ec076365d443f75be00cb77487eed01c81af3262abf22d37 |
| 실제 설정 후보 | integration/pc/config/mfc.final03-camera.local.ini. 환경변수 MOBLE_PIPELINE_CONFIG로 지정 |
| 설정 | Enabled1 / live / TOP0 LEFT1 RIGHT2 / CamerasConfirmed1 / 기존 고정 qualified-v2 / 로컬 work_recipes.ini |
| 업로드 | ApiEnabled0 / ApiMode validate. 이번 단계에서 검사 POST 비활성 |
| 작업 관리 | CConfigDlg의 CWorkOrderClient는 별도 소유. ApiEnabled0은 CVisionIntegration의 검사 업로드만 막고 WorkOrders 조회는 막지 않음. 작업 쓰기는 별도 사용자 승인 필요 |
| 혼합 기본값 | 기존 CJobRecipeDlg의 혼합 자동 인식과 MIXED_AUTO@qualified-v2. CameraRecipe/McpRecipe는 기존 두 qualified-v2 기준 |
| 이번 실제 MFC 실행/카메라 | 아직 미실행. 기존 사용자 실물 성공 이력은 보존. 현재 수신 상태를 새로 관측했다고 기록하지 않음 |
| 작업 ID/token 표시 | 실제 MFC 연결 후 확인 필요. 운영 작업2에 MCP 저장 금지 |

설정/소스 및 실행 파일 점검 근거: build/verification/final03-step12-runtime-ready.json. 새 빌드나 제품 코드 변경은 필요하지 않았다.

## D. Mega 비구동 통신 준비

Windows 읽기 전용 장치 조회에서 Arduino Mega2560(COM4)이 보인다. 포트를 열어 확인한 결과는 아니다. 현재 다른 팀원 점유·구동 전원·잔류 제품·정지·전원 차단 수단은 이번 요청에서 아직 사용자 확인 전이다.

COM 연결은 CSerialManager의 DTR_ENABLE 때문에 Mega를 리셋할 수 있다. 모터·서보 외부 전원 분리, USB/센서 유지와 정지·비움 확인 후 별도 COM 개방 승인을 받아야 한다. 기존 MFC/시리얼 모니터 프로세스 조회에서는 실행 항목이 없었으나 다른 PC 점유까지 증명하지 않는다.

통합 프로토콜은 보존된 실제 v0.3 소스와 FINAL02_PROTOCOL_V03.md를 대조했다. SESSION은 IDLE에서 1~16자 대문자/숫자/_/-이며 BENCH_LOCAL 예약이다. SESSION 등록은 카운터·외부 연결 문맥/heartbeat를 바꾸지만 모터·서보 동작은 호출하지 않는다. 새 세션 이름 echo와 동일 SESSION의 완전한 STATUS 보고를 모두 확인해야 접수 확인이다.

예정 확인: 실제 v0.3 표식/STATUS/LINK_STATUS, MODE/SESSION, MAIN/AUX 출력0, STOP/FAULT·TOP/SIDE 상태, 준비 필드와 SESSION 접수. HOME 미실행이면 HOME_READY0/0과 START 차단은 정상이다. 실제 잘못된 SESSION·START 명령을 주입해 장비를 시험하지 않고 UI 차단과 기존 모의 거부 근거를 구분한다. 단절/재연결은 현재 세션/준비를 무효화하며 자동 HOME/START/RESUME를 수행하지 않는다.

**현재 실제 COM 개방/SESSION 송신/MCU 응답 확인은 미실행이다.** 이번 범위에서는 HOME1/HOME2/START/CLEAR/RESUME를 실행하지 않는다.

## E. 다음 정상 카메라 전체 공정의 조건

STEP 1〜2 성공만으로 실제 START하지 않는다. 별도 승인 후 혼합 작업 RUNNING/실제 ID·토큰 일치/3대 실제 프레임/외부 SESSION·MCU 준비/서보 HOME/MAIN·AUX 상태/두 센서 CLEAR/정상 카메라 모듈1개·작업자 준비가 필요하다.

v0.3의 DEFAULT_SENSOR_TIMEOUT_MS=5000은 SEEK_TOP(WAIT_PRODUCT)의 motorAt, 즉 실제 모터 출력 시작 시각부터 잰다. 재시작 출력 대기 시간과 구분한다. 아직 제품 준비가 안 됐는데 START를 먼저 누르도록 안내하지 않는다. 제품을 손에 준비하고 기구 위험 범위 밖에서 START 후 지정 투입 위치에 하나만 놓는다. 시간 초과 시 급하게 밀어 넣지 않고 기존 오류/비움 확인 절차를 따른다. 이번 단계에서 실제 투입/구동은 하지 않는다.

현재 필수 대기: 운영 전환 승인/완료, Mega 사용·비구동 상태 확인 및 COM 승인, 실제 MFC 화면·준비 수신 확인. 라벨 DEFECT+SIDE HOLD 최종 집계/저장 정책은 별도 미확정이다. 카메라 USB 재연결 자동 복구 보류/MFC 재실행 제한은 유지한다. 운영 이미지 제공/저장 권한 전체는 읽기 health만으로 완료로 표시하지 않는다.

## F. 승인 후 실제 수행 — 2026-10-22 18:10 KST

사용자 ‘승인 — 혼합 작업으로 전환’에 따라 전송 직전 current/작업2/기존 최신 검사 GET을 재확인했다. 실제 POST는 다음2개만 수행했다.

| 작업 | 실제 HTTP/응답 | 후속 검증 |
| --- | --- | --- |
| POST /api/v1/work-orders/2/finish | 200 FINISHED/saved=true, 작업2 COMPLETED | GET2로 COMPLETED/종료시각 확인. 토큰 CAM_TOP 보존 |
| POST /api/v1/work-orders/start | 201 STARTED/saved=true, 새 실제 ID3 | GET current와 GET3가 동일한 새 작업 반환 |

새 실제 작업: **3 / FINAL03_MIXED_20261022 / MIXED_AUTO@qualified-v2 / RUNNING**, 시작시각2026-10-22 18:07:11.512708 KST. 이전 작업2 종료 후 current404를 확인하고 생성했다. 기존 최신 검사 GET은 전후 동일했다. 회차/이미지 전체 파일 수를 전후 계측한 것은 아니며, 작업 Repository는 이들에 쓰는 SQL이 없다. 검사 제출 POST/하드웨어 명령 없음. 근거: build/verification/final03-step12-transition-execution.json.

최종 Release MFC를 기존 live INI/ApiEnabled0으로 실행했다. PID26716, AI 품질검사 설비 HMI 창 응답 확인. 근거: build/verification/final03-step12-mfc-launch.json. 새 카메라 프레임·MFC 작업 표시·MCU 보고는 아직 사용자 관측을 받기 전이다. 별도 EXE/이전 빌드로 대체하지 않았다.

사용자가 ‘준비 완료 — COM4·SESSION 비구동 시험 승인’으로 Mega 사용 가능·설비 정지/비움·외부 모터/서보 전원 분리·시리얼 모니터 종료·즉시 전원 분리 수단을 확인했다. 이 승인은 COM/SESSION까지만이며 HOME/LIVE/START/CLEAR/RESUME는 포함하지 않는다.

현재 도구는 네이티브 MFC 버튼을 직접 조작할 수 없어, 사용자가 같은 MFC에서 API 연결 테스트→작업3 조회→COM4/115200 직접 선택/연결→세션 등록을 한 번에 조작하도록 안내했다. 결과를 아직 받지 않았으므로 실제 COM 개방/MCU 접수/READY 성공으로 기록하지 않는다. 포트를 별도 프로그램으로 열어 MFC 단일 소유권을 우회하지 않았다.

## G. 실제 통신 부분 결과·세션 버튼 차단 — 2026-10-22 18:14 KST

사용자가 ‘상태 수신이 된 뒤 세션 등록의 클릭이 막혀있어’라고 보고했다. 승인된 비구동 MFC 연결에서 상태 수신을 확인한 사용자 관측이다. 포트 명세/원시 STATUS·LINK_STATUS/펌웨어 표식·외부 SESSION 접수·현재 출력값은 아직 전문을 받지 않았다. SESSION 성공/통신 준비 완료로 기록하지 않는다. 운영 작업3의 API 성공과 이 장비 제한을 구분한다.

원인 조사에서 혼합 복구 직전 보존본과 현재 코드를 비교했다. CCommandManager.cpp·CSerialManager.cpp·CConfigDlg.cpp는 파일 SHA/내용이 동일하고, CDataManager의 MegaPreparationBlockedReason·ApplyMegaMessage·ApplyPreparationReport도 정확한 함수 경계 기준 동일하다. 근거: build/verification/final03-step12-session-gate-comparison.json. 이 사실만으로 다른 통합 경로/실제 수신 상태에 문제가 없다고 단정하지 않는다.

실제 버튼은 CCommandManager::CanSubmit(SESSION, PC_PREVIEW)→MegaPreparationBlockedReason을 사용한다. 최신 연결뿐 아니라 완전 STATUS 준비정보·출력/예약/서보 정지·IDLE·PC STOP잠금 해소·보조 준비/비움·BENCH가 필요하다. HOME_READY0 자체는 SESSION 차단 조건이 아니다. 최신 상태 수신 표시만 보고 SESSION이 가능하다고 안내했던 것은 조건 확인이 부족했다.

현재 SESSION/준비정보 줄, 현재 MCU 보고 STATE, BENCH/LIVE 표시만 요청했다. 배선 재확인·개별 시험 반복·재부팅·HOME/복구/START를 요구하지 않았다. 제품 코드/설정은 변경하지 않았으며 실제 원인을 확정한 뒤 최소 수정이 필요하면 별도 사용자 승인을 받는다.

## H. 사용자 현재 STOPPED 확인 — 2026-10-22 18:16 KST

사용자 원문: ‘Session = 확인 = 0 / 현재 MCU 보고 : STOPPED / 3번은 뭘 말하는지를 모르겠는데’. SESSION 이름은 제공되지 않았고 확인값0이다. MODE·준비정보·HOME·AUX phase·STOP 원인 전문은 미제공이다.

CDataManager::MegaPreparationBlockedReason은 SESSION 앞 공통 조건에서 reportedMcuState==IDLE과 PC stopRequested==false를 요구한다. 실제 STOPPED 보고는 이 조건을 만족하지 않으므로 세션 버튼 차단 조건 하나가 확정됐다. STOPPED의 발생 원인, 다른 동시 차단 조건, 실제 펌웨어 표식은 아직 확인 불가다. 코드 회귀나 사용자의 특정 조작 때문이라고 단정하지 않는다.

MODE 위치는 점검·설정의 아래 왼쪽 ‘점검 모드’ 상자 맨 위 띠라고 설명했다. 추가 타이핑 대신 현재 점검·설정 화면 전체를 받아 현재 MCU/보조/모드/준비 표시를 한 번에 확인할 예정이다. 복구나 리셋은 아직 실행하지 않는다. 현재 승인 범위는 COM/SESSION이고 첨부 지시는 CLEAR/RESUME 등을 금지했으므로 실제 복구가 필요하면 상태에 맞는 최소 순서를 먼저 제시하고 별도 승인을 받는다. 제품 코드 수정도 승인 전 하지 않는다.

## I. 화면 확인과 비구동 복구 승인 — 2026-10-22 18:21 KST

사용자가 제공한 실제 MFC 화면(표시 시각18:17:13)을 확인했다. 증거는 로컬 build/verification/final03-step12-screen-181713.png와 screen-observation.json에 보존한다.

| 항목 | 화면에서 실제 확인 |
| --- | --- |
| 연결 | COM4/115200, 최신 Arduino 상태 수신 |
| 문맥 | SESSION=BENCH_LOCAL, 확인0, HOME1/2=0/0, 준비정보1 |
| MCU | BENCH · MCU 시험 모드 / 현재 MCU 보고 STOPPED |
| 출력 표시 | 메인·보조 정지 출력. 서보 보고 UNKNOWN. 물리 정지/위치를 계측한 결과 아님 |
| 버튼 | 비움 확인 활성, 복구 승인·회차 정리·세션 등록 비활성 |
| 카메라 | TOP/LEFT 영상 수신, RIGHT 미연결 |
| 서버 | health 응답 확인·기존 DB passage:1 표시. 화면에 작업3 정보는 없어 API의 작업3 검증과 구분 |

준비정보 수신 누락을 원인으로 확정할 상황이 아니다. 화면의 준비정보1과 BENCH가 확인됐고, STOPPED가 IDLE 전제에 어긋난다. 비움 확인 활성은 복구의 첫 단계 허용과 일치한다. 실제 정지 발생 원인/펌웨어 표식/원시 LINK_AUX 전체는 여전히 미확인이다. RIGHT 미연결은 후속 START 제한이며 SESSION의 IDLE 제한과 구분한다.

실제 v0.3 MainAuxController/메인/보조 원본을 읽고 복구가 추가 모터/서보 구동을 요청하지 않음을 확인했다. VERIFYEMPTY는 사용자 확인 후 보조 상태를 IDLE/비움 확인으로 바꾼다. RESUME는 정지 BENCH에서 잠금/회차 상태를 정리하며 과거 동작을 재시작하지 않는다. CLEAR는 정지/센서 CLEAR 조건 확인 후 회차를 비우고 IDLE로 전환한다. MFC도 완료 보고를 받아 다음 버튼을 허용하고 CLEAR 뒤 STOP 잠금을 해제한다.

첨부 STEP 2에서 CLEAR/RESUME를 금지했으므로 추가 승인 없이 실행하지 않았다. 사용자 ‘승인 — 비구동 복구 후 세션 등록’을 받은 뒤, 현재 COM 연결에서 비움 확인→복구 승인→회차 정리→현재 MCU IDLE 확인→세션 등록을 한 번에 안내했다. 각 단계 버튼이 비활성/오류면 멈추도록 했다. HOME/LIVE/START·구동은 계속 금지다. 현재 실제 복구/세션 접수 결과는 아직 사용자 관측 대기다. 소스·설정·펌웨어를 수정하지 않았다.

## J. 실제 거부 원인과 승인된 펌웨어 복원 — 2026-10-22 18:40 KST

사용자는 복구 승인 후 회차 정리가 활성화되지 않았다고 화면을 보냈다. 실제 거부 문구는 `REJECT RESUME: NC ESTOP input still OPEN`이었다. 사용자는 비상정지 버튼이 아직 미연결이며, 다른 팀원이 NC 비상정지 버튼 추가 시험 펌웨어를 업로드한 뒤 현재 시험을 이어갔다고 설명했다. 따라서 보존된 v0.3과 실제 플래시가 같다는 초기 전제가 잘못됐다. 일반 복구 조작을 반복한 것으로 해결할 문제가 아니었다.

사용자 ‘우리가 진행하고 있는 코드를 기준으로 다시 업로드’ 지시와 ‘MFC 종료 완료 — USB만 유지’를 받고 기존 v0.3 복원을 수행했다. 현재 시험 펌웨어의 ESTOP 입력을 배선으로 우회하거나 소스에서 임의 제거하지 않았다. 팀원의 원본 파일/브랜치를 변경하지 않았으며 장비 플래시만 사용자 지정 기준으로 복원했다.

| 항목 | 실제 결과 |
| --- | --- |
| 소스 | 별도 보존 conveyor-label-side-fix-20261022의 main_aux_sorting v0.3 LABEL_SIDE_REQUIRED. 39개 원본 해시 일치 |
| 설정 유지 | TOP670/SIDE900/MOVE2 2500/PWM128/FILTER5, S1 180→0/S2 0→180·speed220, TOP전달8000/SIDE4500·보조9500, 라벨SIDE필수·라벨경로 고정 |
| Mega 컴파일 | arduino:avr:mega / AVR1.8.8, 성공. Flash54948/253952, 전역RAM6308/8192·잔여1884. 기존 메모리 사용 경고를 로그에 보존 |
| 산출물 위치 | 이 최종 작업 영역의 build/step12-restore-v03. 원본 소스/원본 build는 덮어쓰지 않음 |
| 업로드 | CLI에서 COM4 Mega를 재식별, 사용자 승인 후 --verify 업로드 종료코드0 |
| 실물 부팅 조회 | MFC 종료 상태의 임시 COM 소유에서 STATUS만 송신. 실제 v0.3 LABEL_SIDE_REQUIRED 표식 확인. IDLE/BENCH, MAIN_PWM0, AUX PWM0/PENDING0/READY1/STOP_LATCH0 |
| 수거/정책 보고 | LABEL_POLICY=SIDE, LABEL_ROUTE_FIXED1/DIRECT_ALLOWED0, HOME1/2 아직0/0. TOP/SIDE CLEAR1 |
| 종료 | 임시 조회 포트를 finally로 닫은 뒤 기존 최신 MFC/동일 INI 재실행. HOME/START·구동 명령 없음 |

근거: build/verification/final03-step12-v03-compile.log, v03-upload.log, v03-boot-status.log, upload-port.json, mfc-relaunch-after-restore.json. 최종 hex 해시는 final-summary.json에 기록했다. 시작 직후 부팅 수신에 일부 깨진 선행 문자가 있었으나 완전한 v0.3 표식과 STATUS/LINK_STATUS 전체를 별도로 확인했다. 이를 원인 미확정 포트 문제의 해결 근거로 확대하지 않는다.

## K. 최종 MFC 실제 관측과 남은 서버 문제 — 2026-10-22 18:40 KST

복원 후 한 번은 MFC 포트만 연결되고 최신 상태가 없는 기존 연결 증상이 재현됐다. 사용자도 ‘옛날에 있던 연결 오류였다’고 말한 뒤 다시 연결하니 세션 등록이 활성화됐다고 확인했다. 에이전트는 제품 코드를 바꾸거나 포트를 추가로 재연결하지 않았다. 원인 확정/영구 코드 수정 완료로 표시하지 않는다.

그다음 사용자로부터 세션/준비정보·TOP/LEFT/RIGHT 수신 정상 보고를 받았다. 실행 중 MFC 컨트롤을 읽기 전용 WM_GETTEXT로 18:34:01~18:34:11 KST, 2초 간격6회 직접 관측해 다음을 확인했다. 실제 COM/SESSION 조작은 사용자가 승인 범위에서 수행했다.

- COM4/115200, 최신 Arduino 상태 수신.
- 외부 SESSION=PC6DD1164E100045, 확인1, HOME1/2=0/0, 준비정보1 유지.
- MCU IDLE/BENCH. TOP/LEFT/RIGHT 영상 모두 수신 중 유지.
- 운전 시작 버튼 비활성. HOME/LIVE 미실행 조건을 우회하지 않음.

근거: build/verification/final03-step12-mfc-ready-observations.json. 이는 현재 MFC 상태 보고의 실제 검증이며 물리 배출/새 AI 검사/서보 위치 계측 성공이 아니다. 임의 가짜 READY/프레임 시각을 주입하지 않았다.

기존 MFC의 작업·레시피 조회 창만 열어 현재 작업 바인딩도 직접 확인했다. 서버 작업ID3/MIXED_AUTO 토큰은 남아 있지만 **최신 확인 필요 / 작업 범위 대응 없음**으로 표시됐다. 로컬 선택 목록 자체는 혼합 자동 인식/MIXED_AUTO qualified-v2로 정상이다. 작업 시작/종료/레시피 저장 버튼은 누르지 않았다.

독립 GET으로도 18:36 DB health와 current가 각각8초 시간 초과였다. 18:37:23에는 API-PC5000 TCP 연결2초 실패 및 health GET3초 시간 초과를 재확인했다. 따라서 현재 운영 API의 응답을 확보할 수 없어 작업 바인딩을 유효하다고 표시할 수 없다. 정확한 원격 서버/네트워크 원인은 미확정이다. health 성공 이력이 현재 연결 성공을 보장하지 않는다. MFC의 4초 작업 만료/오류 시 job 무효화는 유지했고 기한을 늘리거나 가짜 작업으로 우회하지 않았다.

근거: build/verification/final03-step12-mfc-work3-display.json, api-final-check.json, final-network.json. 실제 창 조회는 기존 UI 버튼의 읽기 전용 열기/닫기만 수행했다. 하드웨어/운영 쓰기 명령은 없다.

### 현재 완료·미완료 구분

| 항목 | 판정 |
| --- | --- |
| 운영 작업2 종료/혼합 작업3 생성 | 승인된 실제 완료. 마지막 성공 시 RUNNING; 현재 서버 불통이라 최신 상태 확인 불가 |
| v0.3 복원/부팅·STATUS/LINK_STATUS | 실제 USB 검증 완료. 구동 없음 |
| 최종 MFC 외부 SESSION·준비정보·3카메라 | 실제 사용자 보고+직접 읽기6회 확인 완료 |
| MFC 최신 작업3/레시피 유효 바인딩 | 과거 작업ID/token 수신은 확인, 현재 API 시간 초과로 미완료 |
| 잘못된 SESSION 실물 주입/의도적 단절 검증 | 이번에 재실행하지 않음. 기존 모의 거부/무효화 검증과 구분 |
| 실제 HOME/LIVE/START/제품 검사·배출/운영 검사 저장 | 미실행, 별도 사용자 승인 전 금지 |
| 제품 소스/설정 수정·Git 게시 | 하지 않음. 원본39개·혼합 제품/시험23파일 해시 불변 |

기본 장비·레시피 설정을 다시 요구하지 않는다. 남은 필수 선행 조건은 운영 API 연결 복구/작업3 최신 조회다. API가 돌아오면 같은 기존 작업3를 조회하며 중복 작업을 만들지 않는다. 그다음 별도 승인된 정상 카메라1개 실제 전체 공정부터 진행한다. 현재 MFC/COM 연결은 그대로 유지했고 임의 재부팅·새 구동·추가 코드 개선을 하지 않았다.
