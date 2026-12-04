# FINAL-03 — 실제 전체 공정 시험 기록

마지막 갱신: 2026-10-22 15:09 KST. **STATUS 보완 후 새 MFC에서 준비정보/버튼 안정성 확인 요청에 사용자 ‘이상 무’ 응답. STEP 1 표시 보완의 실물 확인 완료.** HOME/LIVE/START·실제 제품 AI 자동 배출·운영 저장은 미실행이다.

현재 결과는 **15절(수정 후 사용자 실물 확인·다음 준비) → 14절(구현/모의 검증) → 13절(원인 조사) → 11절(카메라 실물 결과)** 순으로 읽는다. 아래 미실행/승인 대기는 각 시점 이력이다.

## 1. 이번 목표와 진행 위치

기존 개별 시험을 반복하지 않고 최종 MFC의 실제 MCU 요청 → 새 프레임 → AI → 같은 요청의 결과 반환 → Mega 접수 → 물리 배출을 검증한다. 첫 제품은 정상 카메라 모듈, 다음은 정상 MCP3008이다. TEST 결과로 실제 AI를 대신하지 않는다. STEP 0 보고 후 사용자 확인을 기다린다.

기존 실물 근거는 `INT03_CAMERA_TEST_RESULTS_20261021.md`, 사용자 확인 Arduino 통합 시험 및 v0.3 업로드/설정 조회다. 기존 결과를 FINAL-03 신규 성공으로 세지 않는다.

## 2. 최종 실행 영역·파일

| 항목 | 확인 결과 |
| --- | --- |
| 영역 | final-integration-20261022 최종 worktree만 사용 |
| 브랜치 / HEAD | codex/final-integration / 4758be3c22d664cb00632578b6616f0066e1a565 |
| 실행할 통합 Release | `mfc/x64/Release/ManufacturingHMI.exe`, 838144 bytes, 2026-10-22 12:31:57 KST |
| 실행 파일 SHA-256 | `3cf39a3a8d8fbde958802d16ce39b7e764ec488f45d10c17643e03f638fa2314` |
| 호환성 확인용 별도 빌드 | `build/standalone/Release/ManufacturingHMI.exe`는 이번 실물 비전 통합 실행 파일로 선택하지 않음 |
| FINAL-02.5 출처 대조 | `FINAL025_SOURCES.json`의 변경35+추가12 항목 해시 불일치0, STEP 0 문서 작성 전에 확인 |
| Git 상태 | STEP 0 기록 전 변경201항목(추적143/미추적58), stage0. 의도된 로컬 통합 WIP이며 미해결 문제로 취급하지 않음 |
| 빌드 근거 | `build/verification/final025-summary.json`, `build/verification/final025/Release-build.log`. 이번 단계 재빌드·재시험 없음 |
| 현재 실행 | 조회 시 ManufacturingHMI/Arduino IDE/dotnet/Python 프로세스 없음. 다른 기기나 다른 프로그램의 COM 점유까지 증명하지는 않음 |

## 3. 실제 촬영 설정 준비

현재 `integration/pc/config/mfc.example.ini`는 보존용 예시이며 `Enabled=0`, `Mode=files`, `CamerasConfirmed=0`, 장치번호는 모두 -1이다. `ApiEnabled=0`, `ApiMode=validate`다. 실행 프로세스에 전달된 `MOBLE_PIPELINE_CONFIG`도 이번 조회 환경에는 없다.

`Core/CVisionIntegration.cpp` 생성자는 **MOBLE_PIPELINE_CONFIG로 지정한 INI**를 읽는다. 실행 파일 옆에 INI를 놓기만 하면 자동 연결되는 구조가 아니다. 실제 시험용 INI는 아직 만들거나 적용하지 않았다.

실물 실행에 필요한 별도 설정 후보는 Enabled=1 / Mode=live / Root=실제 저장소 기준 / ModelConfig·RecipeCatalog 지정 / TOP0·LEFT1·RIGHT2다. 기존 역할의 현재 유지 여부를 최종 MFC 수신 화면에서 확인한 뒤 매핑 확인 상태로 사용해야 한다. 장치 번호 확인을 위해 기존 개별 품질 시험을 처음부터 반복하지 않는다.

- 현재 Windows 장치 목록: 8Mega autofous webcamera / QHD Webcam / Global Shutter Camera 모두 OK. **장치 열기·프레임 수신은 미실행**, 현재 OpenCV 번호 유지 여부는 확인 불가.
- 고정 모델: `integration/pc/assets/top_yolo_46fd595.onnx`, SHA-256 `df02da395c9999cc0e1a981318ed96474059c93885712da283b8c6b9336f62a0`.
- 설정: `integration/pc/config/yolo.yml`, model_version=YOLO26n-28aeacd-20261021, criteria_version=whole-product-4classes-conf060-qualified-v2. 입력640, 후보 confidence0.35 / 판정0.60, nms0.45를 유지한다.
- 기존 CameraSettings의 DSHOW·640×480을 유지하는 코드다. 이번에 해상도·임계값·알고리즘을 변경하지 않았다.
- 검사 어댑터는 `pcInspectionOwner` 단일 소유를 확인하고 기존 `CInspectionWorker`와 중복 검사를 막는다. MCU INSPECT 문맥별 TOP/SIDE 처리와 STOP 이후 결과 폐기를 유지한다.

### 실제 START를 막는 카메라 준비 상태 연결 누락 — 소스 확인

1. `Core/CDataManager.cpp::StartBlockedReason`은 TOP `CameraFresh`를 요구하며 MCP는 LEFT/RIGHT도 요구한다.
2. `CameraFresh`는 실제 encodedImage·sequence·receivedTick이 있는 비시연 `CameraFrameSnapshot`이 필요하다. 포트나 장치 존재만으로 통과하지 않는다.
3. `Communication/CCameraFrameInbox.h`와 `CManufacturingHMIDlg::LiveFrameInbox`는 전달 통로이고, UI 타이머는 이를 소비한다.
4. 현재 제품 소스에는 이 통로에 실카메라 프레임을 공급하는 호출이 없다. `CCameraPreviewDlg`도 기존 프레임을 표시하는 소비자이며 새 카메라를 열지 않는다.
5. `IntegrationPipeline.cpp::Engine::Impl`은 live 모드에서 기존 CameraFrames를 소유하지만, 그 프레임을 MFC 준비 상태로 전달하는 접점은 없다. `CVisionIntegration::Publish`가 전달하는 검사 결과 이미지와 별개의 문제다.
6. 기존 `final02_control_check.cpp`는 실제 수집기 대신 `PublishCameraFrame`에 명시 Mock 프레임을 넣어 준비 조건을 검증했다. 그 모의 성공이 실카메라 전달 연결 완료를 의미하지 않는다.

따라서 **현재 제품 실행 경로에는 START 전 CameraFresh 조건을 충족할 공급자가 없다**. 이는 이번 소스 분석에서 발견한 연결 누락이며, 실제 구동 실패를 관측한 기록은 아니다. 준비 조건을 강제로 참으로 바꾸거나 검사 결과 이미지를 실시간 프레임으로 위장해서는 안 된다.

최소 수정 후보: 기존 CameraFrames 단일 소유를 유지하면서 실제 최신 프레임/수신 시각/순번/연결 오류를 IntegrationPipeline·AsyncWorker → CVisionIntegration → 기존 MFC 프레임 전달 통로로 전달한다. 별도 VideoCapture를 추가하지 않고 검사 촬영 우선·중복 소유 차단을 유지한다. 예상 접점은 IntegrationPipeline.h/.cpp, CVisionIntegration.h/.cpp와 관련 시험이다. 실제 변경 파일·함수는 수정 승인 단계에서 고정한다. 모델·판정·MCU FSM·API/DB 계약은 변경 대상이 아니다. **이번에는 수정하지 않았다.**

## 4. 실제 서버·작업·레시피

읽기 전용 GET만 수행했다. 운영 작업 생성/종료·검사 validate/store POST는 보내지 않았다.

| 확인 주소 | 이번 결과 |
| --- | --- |
| 문서의 PC API `http://192.168.0.101:5000/api/v1/health` | 4초 응답 대기 시간 초과 |
| 같은 API `/api/v1/database/health` | 4초 응답 대기 시간 초과 |
| 같은 API `/api/v1/work-orders/current` | 4초 응답 대기 시간 초과 |
| 예시 로컬 API `http://127.0.0.1:5021/api/v1/work-orders/current` | 연결 거부 |

원인은 아직 확인 불가다. 서버 종료·주소 변경·방화벽/네트워크 중 하나로 단정하지 않는다. 사용자에게 현재 서버 실행/주소를 문의한 상태다. 이전 로컬 시험용 API58022는 종료된 전용 시험 환경이며 운영 주소나 현재 유효 작업 공급원으로 쓰지 않는다.

실제 서버 작업 ID/RUNNING/recipe_version은 현재 **확인 불가**다. MFC를 실행하지 않았으므로 현재 MFC 작업 선택 상태도 확인 불가다. 임의 ID·고정 예시 작업으로 시작 조건을 우회하지 않는다.

승인된 목록 `integration/pc/config/work_recipes.ini`:

| 시험 제품 | 서버 recipe_version과 정확히 대조할 토큰 |
| --- | --- |
| 정상 카메라 모듈 | CAM_TOP@qualified-v2 |
| 정상 MCP3008 | MCP_TOP_SIDE@qualified-v2 |

실제 WorkOrders가 위 토큰을 반환해야 한다. 작업 변경은 현재 단일 RUNNING 정책을 따르며 운영 start는 작업 행 생성+RUNNING, finish는 기존 작업을 COMPLETED로 바꾼다. 필요한 경우 영향을 설명하고 별도 승인을 받아야 한다.

운영 검사 저장은 FINAL-04 대상이다. 실물 시험용 설정에서도 ApiMode=store로 바꾸지 않는다. ApiEnabled=0이면 자동 HTTP 전송·outbox 영속화는 하지 않으므로 메모리의 검사 이미지가 자동 영구 보존된다고 주장하지 않는다. API validate 또는 기존 outbox를 통한 로컬 증거 보존 방식은 실제 실행 설정 승인 때 명확히 선택한다. validate의 saved=false는 저장 성공이 아니다.

## 5. Mega 상태와 준비 조건

- Windows 읽기 전용 열거에서 Arduino Mega2560 **COM4** 인식. COM 열기는 하지 않았다.
- 사용자: **이 PC에서 사용 가능, 아직 COM 연결하지 말고 준비만 확인**이라고 답함. 앞선 '다른 팀원이 사용 중' 문구는 과거 상태다.
- 사용자: 전원 차단용 버튼 스위치는 이후 추가할 계획이라고 답함. 현재 외부 전원 연결/제품 잔류/즉시 분리 가능한 커넥터 상태는 이번 답변으로 확인되지 않았다.
- 현재 MCU STOP/FAULT/IDLE·세션·실제 업로드 버전은 미접속이므로 재확인하지 않았다. 기존 v0.3 업로드/설정 확인 근거는 유지한다.
- 실제 펌웨어 대조는 별도 보존된 `conveyor-label-side-fix-20261022`의 MainAuxController/Settings/main_sorting_test를 읽었다. 이 최종 worktree 안의 과거 Arduino 소스를 새로 업로드하지 않는다.
- v0.3의 LABEL_SIDE_REQUIRED·라벨 경로 고정·측면 원인 추가 기록 정책과 TOP_RESULT/SIDE_RESULT 계약을 유지한다.

MFC→MCU 준비는 다음 실제 조건을 요구한다.

1. 완전하고 최신인 STATUS/LINK_AUX 수신, 출력/예약 정지·보조 준비·IDLE/복구 확인.
2. 정지 BENCH에서 외부 SESSION 등록. 1~16자 A-Z/0-9/_/-, BENCH_LOCAL 금지. OS 전송 → 같은 SESSION echo → STATUS 일치를 구분한다.
3. 사용자 명시 HOME1/HOME2 후 MCU HOME_READY. 실제 기구 위치 확인은 별도다.
4. TOP670 / SIDE900 / MOVE22500ms 등 기존 설정 보고, 두 센서 CLEAR, 보조 준비/비움 보고.
5. MODE LIVE 보고와 약1초 PING/최신 PONG. MFC PONG2.5초·준비3초, MCU active LIVE heartbeat5초 제한을 유지한다.
6. 실제 유효 RUNNING 작업/승인 레시피/기존 API 연결/카메라 수신/검사 단일 소유 조건.
7. STOP/FAULT·재연결은 이전 검사 문맥을 무효화한다. 정상 메인 회차 CLEAR, 보조 완료 VERIFYEMPTY→CLEAR, 취소 복구 필요 시 BENCH→VERIFYEMPTY→RESUME→CLEAR. 모두 실제 상태에 맞는 명시 조작이며 자동 재시작 없음.

프로토콜은 소스상 호환되지만 **최종 MFC↔실제 v0.3 접수는 STEP 1 미실행**이다.

## 6. STEP 0 판정과 다음 확인

**지금은 실제 START 시험을 시작할 수 없다.**

- 코드 연결 문제: 실카메라 → MFC 카메라 준비 상태 전달 누락. 최소 수정안의 사용자 승인 필요.
- 설정 준비: 별도 live INI 및 실행 환경변수 적용 전. 기존 예시는 그대로 보존함.
- 서버 준비: 현재 API 응답/실제 RUNNING 작업·토큰 미확인. 현재 주소/실행 상태 확인 필요.
- 장비 준비: Mega 사용 가능은 확인. 현재 외부 전원·제품 잔류·즉시 전원 분리 수단 및 MCU 상태는 확인 전.

STEP 1 비구동 통신은 카메라 START 차단과 구분할 수 있으나, 사용자 승인 및 구동부 비구동 조건 확인 전 진행하지 않는다. STEP 2/3은 위 차단 원인을 해결한 뒤 각각 승인받아 실제 AI 결과로만 시험한다.

## 7. 시험 구분표

| 시험 ID | 내용 | 상태 |
| --- | --- | --- |
| F03-00-A | 최종 실행 파일·빌드 기록·출처 해시·로컬 WIP | 확인 완료 — 읽기 전용 |
| F03-00-B | COM4·카메라3대 Windows 장치 열거 | 확인 완료 — 장치 개방 아님 |
| F03-00-C | Mega 사용 가능 여부 | 사용자 확인 |
| F03-00-D | 현재 작업 API 조회 | 실패 — 문서 주소 시간 초과, 로컬 예시 연결 거부 |
| F03-00-E | 준비 상태용 카메라 공급 연결 | 미완성 — 소스에서 누락 확인 |
| F03-01 | 최종 MFC↔Mega COM·SESSION 실제 접수 | 미실행 |
| F03-02 | 카메라 실제 AI·결과 송신·Mega 접수·S1 배출 | 전 항목 미실행 |
| F03-03 | MCP 실제 TOP/SIDE·결과 송신·Mega 접수·S2 배출 | 전 항목 미실행 |
| F03-STORE | 운영 DB 신규 저장/Flask 새 회차 조회 | 미실행 — FINAL-04 별도 승인 |

이번 변경은 이 보고서와 INTEGRATION_CHANGELOG/PROJECT_STATUS의 STEP 0 기록뿐이다. 소스·설정·빌드·펌웨어·장비·운영 데이터·Git stage/commit/push/PR/병합은 변경/실행하지 않았다.

## 8. 승인된 최소 보완 완료 — 14:05 KST

### 서버 재확인 — 운영 읽기 전용

같은 실제 API 주소를 GET으로 다시 확인했다. health200/RUNNING, database/health200/CONNECTED이며 DB 검증은 SELECT 1까지다. 두 응답의 ready_for_inspections=false와 DB schema_verified=false를 유지해 기록한다. 저장 가능·스키마·권한까지 확인한 결과가 아니다.

`GET /api/v1/work-orders/current`는 **404 NO_RUNNING_WORK_ORDER**다. 서버는 응답하지만 실행 중인 작업이 없다. 운영 작업 생성/종료·검사 validate/store POST는 보내지 않았다. 첫 시험용 CAM_TOP@qualified-v2 작업의 실제 생성+RUNNING 전환은 별도 사용자 승인이 필요하다. 임의 ID로 우회하지 않는다.

### 실제 변경한 제품 소스 6개

| 파일 | 함수·변경 내용 | 기존 기능 영향 |
| --- | --- | --- |
| vision/top_yolo/opencv_memory_api/automatic/camera_frames.h | CameraSample, latest(role) 읽기 접점 추가 | 기존 fresh(role) 계약 유지 |
| 같은 폴더 camera_frames.cpp | 기존 camera.read 성공 시 Windows GetTickCount64 수신 시각 기록, latest(role)는 잠금 아래 기존 프레임/순번/시각/오류를 복사 | 장치를 새로 열지 않음. 기존 장치 설정·fresh의 새 프레임 대기·실제 검사 영상은 유지 |
| integration/pc/include/IntegrationPipeline.h | CameraPreview, Engine::preview, AsyncWorker::drain_frames 추가 | MCU 요청/판정/저장 DTO는 유지 |
| integration/pc/src/IntegrationPipeline.cpp | 같은 Engine/CameraFrames에서 idle 상태 약150ms 간격으로 최신 원본 프레임을 미리보기 JPEG로 전달. 역할별 최신1건만 보관 | 요청이 있으면 검사 우선, 검사 도중 미리보기 처리 동시 실행 없음. 검사 입력·PNG·모델·판정·SIDE는 유지. 파일 입력 모드는 미리보기를 만들지 않음 |
| mfc/ManufacturingHMI/Core/CVisionIntegration.h | UI 스레드 PublishCameraFrames 전달 접점 추가 | 별도 화면·독립 공정 FSM·COM 소유자 없음 |
| 같은 폴더 CVisionIntegration.cpp | Pump에서 MCU 상태 검사보다 먼저 카메라 자료를 전달. 기존 CDataManager::PublishCameraFrame/DisconnectCamera 사용 | COM 미연결 상태에서도 실제 카메라 준비 상태를 받을 수 있음. START 제한·STOP/늦은 결과·작업/저장 처리는 유지 |

`PublishCameraFrames`는 기존 MFC 카메라 전달 접점과 같은 UI 스레드 상태 저장소를 사용한다. 기존 프레임 inbox/UI 소비자는 보존했다. 검사 이미지인 currentInspection과 카메라 원본 미리보기를 혼동하지 않는다.

프레임 시각은 camera.read 시점에 고정되고, JPEG 인코딩·worker 대기·UI 소비 시점으로 갱신하지 않는다. 동일/역순 순번은 기존 상태 저장소에서 거부하고, 오래된 프레임은 기존2초 신선도 조건을 통과하지 않는다. 수신 오류/빈 영상/잘못된 시각은 준비 상태를 해제한다. 새 프레임 수신만으로 STOP 잠금을 해제하거나 START/HOME/검사 결과를 보내지 않는다.

새 시험 파일은 `tests/integration/final03_camera_check.cpp`, `tests/integration/run_final03_camera_checks.cmd`다. 기록 사진+명시 Mock 촬영 메타데이터/MemoryChannel만 사용한다. 실제 카메라·COM·운영 API에 연결하는 시험이 아니다.

### 이번 보완 후 실행한 검증

| 항목 | 결과 | 범위 |
| --- | --- | --- |
| 통합 MFC Debug/Release x64 | 성공 | 수정 소스 재빌드, 경고/오류 없음 |
| 새 카메라 준비 상태 전달 | 44 assertion 통과 | 실제 전달 함수·오래된 큐 시각·순번·오류·TOP/좌/우 독립 준비·STOP 잠금·파일 입력의 실제 연결 위장 차단. 모의 준비 과정 포함 |
| 기존 운전·SESSION·HOME·PING·STOP·복구 | 113 통과 | MemoryChannel |
| 기존 작업·레시피 | 46 통과 | 명시 Mock API 상태, 실제 서버 작업 생성 아님 |
| PC 비전 | Debug/Release 각각43 통과 | 저장된 사진의 실제 ONNX·합성 SIDE |
| 기존 MFC/Serial/비전 | 111 통과, 기반94 포함 | MemoryChannel/저장 이미지 |
| 기존 숨김 UI | 41개, 실패0 | 화면 회귀, 실제 카메라/COM 미개방 |

시험 수는 준비 과정과 기존 기반 검증이 포함되므로 합산해 독립 시나리오 수로 표현하지 않는다. 새 latest 접근과 실제 라이브 worker → 최종 MFC 화면의 전체 연결은 **코드 구현·컴파일·장비 없는 전달 검증**까지다. 실제 새 프레임 수신/장치 번호/USB 안정성은 다음 사용자 승인 실물 단계에서 확인해야 한다.

로그는 build/verification/final03-Release-build.log, final03-Debug-build.log, final03-camera-checks.log, final03-control.log, final03-work.log, final03-mfc-suite.log다. 이번 PC/UI 회귀의 하위 로그는 같은 폴더의 pc-Release.log/pc-Debug.log/mfc-checks.log/ui-compatibility-results.txt이며 FINAL-02.5에 보존한 하위 아카이브는 덮어쓰지 않았다.

전후 파일 해시는 [FINAL03_SOURCES.json](FINAL03_SOURCES.json), 로컬 검증 영수증은 build/verification/final03-summary.json에 기록한다. 기존 담당 폴더와 Arduino v0.3은 수정하지 않는다.

### 이제 남은 준비와 승인 경계

1. 제품 소스의 카메라 준비 상태 연결 누락은 보완됨. 실카메라 성공으로는 아직 기록하지 않음.
2. live INI·실행 환경변수는 아직 적용하지 않음. 현재 샘플은 Enabled0/파일 입력/ApiEnabled0 그대로 보존. live 실행은 기존 촬영기가 카메라3대를 열므로 사용자 승인 후 진행해야 함.
3. 서버의 실제 RUNNING 작업 없음. 작업 생성+활성화 데이터 영향을 설명하고 별도 승인 후 CAM_TOP@qualified-v2부터 준비해야 함.
4. Mega 사용 가능 확인은 유지. 현재 전원·잔류 제품·즉시 전원 분리 수단과 MCU 실제 상태는 여전히 확인 전.
5. 다음은 사용자 확인 후 실제 MFC/카메라 준비와 비구동 COM/SESSION 접수 시험. HOME/START/물리 배출은 각각 승인 후 진행하며 TEST 판정으로 대신하지 않음.

이번에는 서버/API/DB 계약·모델/알고리즘·Arduino·핀/타이밍·구동 정책을 변경하지 않았고, 실제 장치/운영 쓰기·Git stage/commit/push/PR/병합은 실행하지 않았다. 실제 구동 단계로 자동 진행하지 않는다.

## 9. STEP 0-1 실제 카메라 시험 실행 준비 — 14:19 KST

사용자가 최종 MFC의 실제 카메라 수신·CameraFresh/시작 제한 검증을 승인했다. Mega COM4·SESSION/HOME/START·제품 투입·운영 작업/검사 쓰기는 승인 범위 밖이다. 기존 개별 카메라 품질 시험을 반복하지 않는다.

- 실제 실행 대상으로 확인한 통합 Release: mfc/x64/Release/ManufacturingHMI.exe, 846848 bytes, 빌드 시각13:58:53 KST. 앞선 8절의 CameraFresh 보완 코드로 빌드한 파일이다.
- Windows에 기존 카메라3대 모두 OK. 관련 시험/촬영/MFC 프로세스는 조회 시 보이지 않았음. 모든 프로그램의 장치 점유가 없다는 증명은 아니며, 실제 프레임 수신에서 최종 확인해야 함.
- 새 로컬 설정: `integration/pc/config/mfc.final03-camera.local.ini`. Git check-ignore 확인, 기존 mfc.example.ini는 보존. Enabled1/Mode live/기존 Root·모델·로컬 레시피/후보 TOP0 LEFT1 RIGHT2/ApiEnabled0/ApiMode validate.
- CamerasConfirmed1은 기존 코드가 live 개방을 허용하도록 이전 사용자 확인 매핑을 사용한 값이다. **현재 물리 역할의 신규 검증 성공을 뜻하지 않는다.** 실제 영상에서 사용자 확인 전 역할 결과는 미확정이다. 모델·threshold·원본 카메라 설정은 변경하지 않음.
- MOBLE_PIPELINE_CONFIG를 위 절대 로컬 경로로 지정한 프로세스에서 실행해야 함. 로컬 설정 파일이 존재한다는 사실만으로 실행 파일에 자동 적용되지 않는다.
- 실제 촬영 단일 소유 경로: 같은 Engine의 CameraFrames → latest의 원본 순번/수신 시각 → AsyncWorker 역할별 최신 캐시 → CVisionIntegration::Pump/PublishCameraFrames → CDataManager::PublishCameraFrame → CameraFresh/기존 화면. START 제한은 유지한다.
- 자동 실행 시도: 설정 준비+MFC Start-Process가 포함된 명령 전체가 실행 전 자동 승인 검토에서 거부됨. 도구 사유는 **blocked by policy**뿐이며 구체 사유는 제공되지 않음. 후속 읽기에서 파일/launch 영수증·MFC 프로세스가 생성되지 않았음을 확인. 다른 실행 수단으로 우회하지 않음.
- 이후 장비를 열지 않는 파일 도구로 로컬 설정만 준비했고 Git 제외·해시 확인. 현재 MFC 실행·카메라 수신은 미실행이며 사용자 직접 실행 안내 단계다.

사용자 조작: PowerShell에서 MOBLE_PIPELINE_CONFIG 지정 후 위 Release를 직접 실행하고, 운전 화면의 ‘실시간 카메라 확인’에서 TOP을 선택한다. COM 연결/운전/작업 시작 버튼은 사용하지 않는다. 사용자가 창과 실제 영상 결과를 알려주면 역할 확인을 하나씩 이어간다.

CameraFresh 갱신/숫자 시각·만료/카메라 탈락·START 차단/점유 충돌은 **실물 확인 전**이다. 모의44개를 이 시험의 실제 성공으로 바꾸지 않는다. 이번 제품 소스 추가 수정·재빌드는 없으며, 기존 source manifest는 앞선 최소 보완 시점 기록으로 보존한다.

## 10. STEP 0-1 실제 카메라 수신·역할 및 시작 제한 — 14:25 KST

자동 도구 실행 차단 후 사용자가 안내한 PowerShell 환경변수/Release 실행 방법으로 MFC를 직접 실행했다고 보고했다. 읽기 전용 프로세스 조회에서도 PID10312, 최종 worktree의 mfc/x64/Release/ManufacturingHMI.exe, 창 제목 ‘AI 품질검사 설비 HMI’, Responding=true를 확인했다. 이후 장치 개방은 이 MFC의 기존 통합 촬영 경로로 진행됐으며 별도 촬영 프로그램을 실행하지 않았다.

| 시험 | 실제 관측 결과 | 판정·한계 |
| --- | --- | --- |
| 실제 MFC 실행/TOP 표시 | 사용자 ‘MFC 창 열림 — TOP 영상이 보임’ | 사용자 수동 실행 확인. 도구 자동 실행 성공으로 기록하지 않음 |
| TOP0 역할·새 프레임 | 사용자 ‘상부 화면 맞음 — 움직임 반영·프레임 번호 증가’ | 실제 상부 역할·동적 수신 확인 |
| LEFT1 역할·새 프레임 | 사용자 ‘왼쪽 측면 맞음 — 움직임 반영·프레임 번호 증가’ | 실제 왼쪽 역할·동적 수신 확인 |
| RIGHT2 역할·새 프레임 | 사용자 ‘오른쪽 측면 맞음 — 움직임 반영·프레임 번호 증가’ | 실제 오른쪽 역할·동적 수신 확인 |
| 미리보기 닫은 뒤 동시 수신 | 사용자 ‘3대 모두 수신 중 — 운전 시작 비활성’ | 창 닫아도 기존 수집 유지. 카메라 전체 동시 준비 상태 표시 확인 |
| 본 화면 증거 | 사용자 제공 codex-clipboard-78e862b4-d73b-486d-aff1-81071ecac8df.png | TOP 수신 중 / LEFT·RIGHT 수신 중, Arduino 미연결/수신 만료, API 조회 미연결, 설비 상태 확인 불가, 운전 시작/정지 비활성 |

실제 CameraFresh 반영 근거: CManufacturingHMIDlg::CameraLabel은 CDataManager::CameraFresh로 ‘수신 중’을 표시한다. 각 프레임은 CameraFrames::latest의 실제 read 수신 시각/순번을 전달받고, 사용자 확인 움직임과 프레임 증가가 있었다. 따라서 단순 장치 개방이 아니라 **최종 MFC 상태 저장소의 실프레임 신선도 반영과 화면 표시**까지 확인했다. 수신 tick 수치·프레임 순번의 구체 숫자는 이번 사용자 답변/첨부 화면에 없으므로 임의로 기록하지 않는다.

14:24 읽기 전용 WorkOrders 재조회는404 NO_RUNNING_WORK_ORDER다. 화면 API 조회 미연결과 별개로 실제 서버의 작업 없음도 확인했다. 현재 StartBlockedReason의 우선 차단은 Arduino 미연결이며, 작업/카메라/STOP 조건을 각각 독립시킨 실물 시험으로 확대 해석하지 않는다. 가짜 MCU READY/작업 ID는 사용하지 않았다.

‘검사 요청 취소 · 정지/연결/회차 확인 필요’ 표시는 MCU 미연결 시 CVisionIntegration::Pump가 검사 문맥을 Cancel한 기존 동작과 일치한다. 카메라 역할/프레임 수신 실패나 실제 물리 정지 성공을 의미하지 않는다.

남은 시험: LEFT 단일 USB 분리 후 해당 수신/준비 상태 해제와 TOP·RIGHT 유지 여부를 사용자에게 요청한 상태다. 아직 분리 결과를 받지 않았으며, 중단/만료·정확한2초 시각·재연결 복구는 미확인이다. 실제 STOP/FAULT 복구는 Mega 미연결이므로 미실행이고 기존 모의113의 근거만 유지한다. 이 단계에서 소스/모델/서버/펌웨어·Git 변경은 하지 않았다.

## 11. STEP 0-1 결과와 재연결 보완 보류 — 14:28 KST

사용자 추가 관측: ‘3개 다 따로 뽑아서 확인했는데 다 뽑으면 미연결로 바뀜. 다시 꽂았을 때 바로 수신 중으로 변경되진 않음. 다시 껐다 키면 되므로 넘어가도 될 듯.’ 이에 따라 실제 USB 분리 감지와 재연결 제한을 구분하고 자동 재연결 코드는 수정하지 않는다.

### A. 실제 카메라 연결 결과

| 항목 | 결과 | 증거·한계 |
| --- | --- | --- |
| TOP0 / LEFT1 / RIGHT2 물리 역할 | 실물 확인 | 각각 영상 위치·손 움직임 반영·프레임 번호 증가를 사용자 확인 |
| 최종 MFC 3대 수신 | 실물 확인 | 본 화면3대 수신 중 및 사용자 이미지. OpenCV 장치 개방만으로 판정한 것이 아님 |
| 각 USB 분리 시 미연결 | 실물 확인 | 사용자가3대 각각 분리하여 상태 전환 확인. 분리 순서·시각 수치·다른2대 지속 상태는 별도 기록 없음 |
| 카메라 점유 충돌 | 관측된 충돌 없음 | 최종 MFC에서3대가 수신됨. 모든 외부 프로그램/장시간 독점까지 보장하지 않음 |
| USB 재연결 자동 수신 복구 | 미구현/제한 확인 | 재연결해도 즉시 수신 중으로 돌아오지 않았다는 사용자 보고. 성공으로 기록하지 않음 |

### B. CameraFresh·시작 제한

- 실제 프레임의 순번 증가·내용 변화와 본 화면 수신 중을 확인했다. 해당 화면은 CDataManager::CameraFresh로 갱신되므로 실제 수신 → MFC 준비 상태까지 연결을 확인했다.
- USB 분리 후 미연결로 바뀌어, 중단된 카메라의 오래된 프레임으로 수신 중 상태가 유지되지 않는 것을 사용자 관측으로 확인했다.
- **정확히2초를 경과하는 지연 만료 시험과 원시 수신 tick/실제 프레임 순번 수치 계측은 미실행**이다. USB 분리 시 오류 처리로 즉시 연결이 해제되는 경우와 시간 경과 만료를 혼동하지 않는다. 이 수치/순번/지연/STOP 관련 세부 조건은 앞선 모의44/113의 범위로 구분한다.
- 실물에서 Arduino/API 미연결·운전 시작 비활성을 확인했다. 서버 current14:24 GET404도 확인. MCU 미연결이 우선 차단하므로 작업 없음/카메라 만료/STOP·FAULT 각각을 독립시킨 실물 START 시험으로 표현하지 않는다. 가짜 MCU/작업은 사용하지 않았다.

### C. 실행 설정과 소유권

- 실행 파일: mfc/x64/Release/ManufacturingHMI.exe, 13:58:53 KST/846848 bytes. PID10312의 실제 경로/응답을 읽기 전용 확인했다.
- 로컬 설정: integration/pc/config/mfc.final03-camera.local.ini. MOBLE_PIPELINE_CONFIG로 사용자가 직접 지정. Enabled1/Mode live/CamerasConfirmed1/TOP0 LEFT1 RIGHT2, 모델·레시피 경로는 기존 고정값. 역할은 이번 실물 관측으로 대조됐다.
- ApiEnabled0/ApiMode validate를 유지해 검사 자동 전송·운영 DB 쓰기를 비활성화했다. 작업 생성/종료·검사 validate/store POST를 보내지 않았다. 작업이 없거나 MCU가 미연결이어도 미리보기만 수행한다.
- 기존 Engine/CameraFrames 단일 촬영 소유·UI 스레드 반영·CSerialManager 단일 COM 소유를 유지한다. 이번 단계는 COM을 열지 않았다.

### D. 변경·검증 구분

이번 실물 단계의 변경은 로컬 INI 생성과 문서 기록뿐이며 제품 소스 수정·재빌드·추가 회귀 실행은 없다. 앞선 최소 보완 소스6개·Debug/Release·전달44/운전113/작업46/PC43/구성/MFC111/UI41 성공은 **8절의 장비 없는 검증 이력**이고, 이번 실물 성공으로 합산하지 않는다.

자동 도구 실행 차단은 사용자 직접 실행으로 진행했으며 우회 도구 실행 성공으로 기록하지 않는다. 기존 예시·담당 원본·Arduino v0.3·모델/알고리즘·API/DB 계약을 보존했다. Git stage/commit/push/PR/병합 없음.

### E. 다음 STEP 1 준비와 남은 제한

1. USB 재연결 자동 복구는 사용자 지시로 보완 보류. CameraFrames::Stream은 read 실패 시 오류를 보존하고 수집 스레드를 끝내며, 현재 코드에는 재개방 루프가 없다. MFC 종료 후 같은 환경변수/로컬 INI로 재실행하는 방식으로 운영한다. **이번 재연결 후 재시작 복구 성공까지는 별도 관측 보고가 없으므로 확인 완료로 쓰지 않는다.**
2. 현재 MFC 프로세스는 응답 중이지만 분리/재연결 후 최종 수신 상태는 사용자 보고 범위만 기록한다. 다음 실제 운전 전에는 케이블 연결·MFC 재실행 후3대 역할과 수신을 확인한다. 새로운 개별 품질 시험을 다시 하는 뜻이 아니다.
3. Mega는 다른 담당자가 사용할 수 있으므로 **다음 COM 시험 직전에 사용 가능 여부를 다시 확인**한다. 포트도 직전 재열거한다. COM4/115200은 현재까지 기준이다.
4. 비구동 시험은 모터·서보 외부 전원 차단·제품/기구 상태·현재 분리 수단을 사용자 확인한 뒤 별도 승인으로 진행한다. Arduino IDE/다른 COM 사용 프로그램과 포트 단독 소유를 확인한다.
5. STEP 1에서 확인할 것은 MFC COM/STATUS/LINK_STATUS 수신·실제 외부 SESSION 송신/echo/STATUS 일치·준비 표시/시작 차단이다. HOME/START·모터/서보·펌웨어 업로드는 별도 승인 전 금지다.
6. 현재 RUNNING 작업 없음은14:24 기준이다. STEP 1의 비구동 수신/세션 확인에 가짜 작업을 만들지 않는다. 실제 제품 START에 앞서 작업 생성+RUNNING 전환이 필요하면 영향 설명 후 별도 승인받는다.

카메라 통합의 기본 확인은 여기서 마치고 다음 지시를 기다린다. 자동 재연결·정확한2초 실물 계측·실제 STOP/FAULT는 미완료/미실행 범위를 유지한다.

## 12. STEP 1 최소 실제 통신 확인 준비 — 14:34 KST

사용자 ‘바로 진행하자. 일단 그 부분은 예전에 다 확인했었는데 다시 확인할 필요 있나?’에 따라 기존 COM 연결·센서·STOP 실물 시험은 반복하지 않고 이전 근거를 사용한다. 최종 MFC에 새로 연결한 외부 SESSION 등록/MCU 접수·STATUS 일치는 아직 모의113까지만 확인했으므로, 이 접점과 현재 상태 수신만 최소 확인한다. HOME/START·실물 구동·운영 작업 생성/저장 승인을 이 요청에 자동 포함하지 않는다.

읽기 전용 조회 결과: COM4=Arduino Mega2560, 최종 worktree ManufacturingHMI PID10312 실행 중. Arduino/serial-monitor 이름의 별도 프로세스는 조회되지 않았으나 모든 점유 부재를 증명하지는 않는다. WorkOrders current는14:34에도 GET404 NO_RUNNING_WORK_ORDER다.

사용자에게 현재 Mega 사용 가능·모터/서보 외부 전원 분리·다른 COM 프로그램 종료 여부를 확인 요청했다. 현재 상태 답변 전에는 실제 COM을 열거나 SESSION·구동 명령을 전송하지 않았다. 기존 카메라 단절/재시작 제한은11절을 유지한다. 소스/빌드·펌웨어·운영 쓰기·Git 변경 없음.

추가 사용자 확인: ‘준비됨 — Mega 사용 가능·구동 전원 분리·시리얼 모니터 닫힘’. 이에 따라 최종 MFC의 점검·설정에서 COM4/115200 연결 후, 최신 상태 수신을 확인하고 세션 등록 버튼만1회 요청하도록 안내했다. 목표 관측은 SESSION 확인=1 또는 실제 차단 사유다. HOME1/2·LIVE·운전 시작은 금지한다. 실제 COM/세션 접수 결과는 아직 사용자 관측 대기이며 성공으로 기록하지 않는다. 센서/STOP 개별 시험을 다시 요청하지 않았다.

## 13. STEP 1 실제 세션 접수·준비정보 깜빡임 조사 — 14:44 KST

### 실제 관측

사용자가 최종 MFC에서 연결·세션 등록 후 `SESSION… 확인=1 | HOME1/2=0/0 | 준비정보=1`을 보고했다. 약4초에 한 번 준비정보가0이 됐다가 돌아오며 세션 등록/HOME/LIVE 버튼도 함께 깜빡인다고 보고했다.

- 실제 완료: MFC의 외부 SESSION 접수 확인 표시1. 실제 SESSION 문자열/원문 RX 로그/정확한 송수신 시각은 제공되지 않아 임의로 기록하지 않는다.
- HOME1/2=0/0은 이번 HOME 미실행과 일치한다. 물리 홈 복귀를 확인한 것이 아니다.
- 문제: 준비정보의 간헐적0 및 버튼 활성화 변동. 원인 확인 전 HOME/LIVE/START를 추가 요청하지 않았다. 구동 전원 분리 상태는 직전 사용자 확인 근거를 유지한다.

### 소스 조사와 장비 없는 재현

1. CConfigDlg::PumpSerial은 약1000ms마다 STATUS를 요청한다. 전체 UI 타이머는100ms다.
2. CDataManager::ApplyMegaMessage는 STATUS 헤더를 받을 때마다 preparationComplete=false와 조립 비트/시작 시각을 초기화한다. 완전한 필드511과 보조 정보·마지막 CLEAR_MS가 모여야 다시 true가 된다.
3. LINK_STATUS 수신에서도 auxKnown=false가 즉시 적용된다. 여러 줄의 다음 보고를 수신하는 중간 상태가 명령 허용 판단에 노출된다.
4. CConfigDlg::Refresh는 이 준비 상태를 그대로 표시하고 CanSubmit 결과로 세션/HOME/LIVE 버튼을 활성화하므로 분할 수신 사이에 깜빡임이 발생할 수 있다.
5. 기존 준비/Serial 유효기간3초도 별개로 존재한다. 사용자가 관측한 ‘약4초’의 정확한 간격과 실제 장비의 모든 원인을 계측한 것은 아니며, 해당 주기를 소스의4초 타이머로 단정하지 않는다.

로컬 진단 파일 `build/final03-readiness-repro/repro.cpp`와 run.cmd를 만들고 기존 ControlFixture/MemoryChannel로 실행했다. 실제 COM/카메라/API를 새로 열거나 MCU 명령을 보내지 않는다. 제품 소스는 수정하지 않았다. 로그 result.log:

```text
BEFORE fresh complete STATUS: SESSION=1 PREPARATION=1 HOME1_BUTTON=1
MATCHING HEADER ONLY: SESSION=1 PREPARATION=0 HOME1_BUTTON=0
AFTER ALL STATUS LINES: SESSION=1 PREPARATION=1 HOME1_BUTTON=1
```

같은 세션과 정상 연결을 유지한 채 헤더만 도착하면 준비/버튼이0이 되는 코드 경로를 재현했다. 실제 장비가 재부팅하거나 통신이 끊겼다는 근거는 없으며, 실물 주기/추가 원인까지 배제한 것으로 표현하지 않는다. 기존 MemoryChannel 시험은 보고 전체를 한 UI 처리에 모아 전달하는 경로가 많아 이 분할 중간 표시를 놓쳤다.

### 최소 수정 제안 — 승인 대기

- 예상 제품 수정: Core/CDataManager.h의 준비 보고 조립 버퍼, Core/CDataManager.cpp의 ApplyMegaMessage/ResetMegaPreparation/만료 관련 연결. 관련 회귀 시험과 문서만 추가. UI·Serial 프로토콜·MCU·모델/판정·API/DB는 변경하지 않는다.
- 새 보고는 임시 버퍼에 조립하고 완전한 같은 문맥의 보고만 한 번에 반영한다. 같은 세션/상태의 직전 완성 보고가 아직 유효하면 수신 중이라는 이유만으로 지우지 않는다.
- 실제 값/세션/연결/상태 변경, 오류·STOP/재부팅, 미완성 보고, 기존3초 만료 시 제한을 유지한다. 무조건 READY 유지·유효기간 연장·버튼 표시만 숨기는 방식은 사용하지 않는다.
- 검증 계획: 최초 보고 분할 시 차단, 정상 동일 보고 분할 시 안정 유지, 필수 필드 누락 시 시간 만료, 새 세션/재부팅/STOP·실제 위험 값 변화 즉시 차단, 기존 운전113·작업/비전/UI 회귀, Debug/Release 빌드. 이후 사용자 실제 MFC 관측으로 깜빡임 해소를 별도 확인한다.
- FINAL-03의 오류 수정 전 승인 조건에 따라 사용자 승인을 요청했다. 승인 후 재빌드하려면 실행 중 MFC를 사용자가 종료해야 한다. **아직 제품 코드 수정·재빌드·실물 재시험을 하지 않았다.**


## 14. STEP 1 승인된 STATUS 조립 보완·장비 없는 검증 완료 — 2026-10-22 15:04 KST

### 승인과 범위

사용자 ‘승인 — MFC 종료 후 최소 보완·검증’, 이후 ‘MFC 종료 완료’에 따라 최종 worktree 내부에서만 수정했다. 실행 프로세스 종료를 확인하고 빌드했다. 제품 소스는 CDataManager.h/.cpp 두 파일이며 관련 시험3파일과 기록 문서만 변경했다. 기존13절의 승인 대기/미수정은 당시 상태다.

### 원인에 대응한 수정

- CDataManager.h에 private PreparationReport(임시 필드/필수 비트·문맥·시각)와 내부 무효화/조립 함수를 추가했다. 공개 MachineStatus 구조와 UI 호출 계약은 바꾸지 않았다.
- ApplyMegaMessage는 STATE/센서/SESSION echo/PONG/검사 문맥/STOP를 기존처럼 즉시 처리하고, 준비 보고는 ApplyPreparationReport에 전달한다. 실제 상태/회차/세션/모드·요청 변경은 직전 준비를 무효화한다.
- ApplyPreparationReport는 실제 v0.3 순서 LINK_STATUS→LINK_AUX→STATUS→본문→CLEAR_MS를 조립한다. 같은 문맥·같은 값이고 직전 보고가 아직3초 내라면 새 보고 수신 자체로 준비정보를 지우지 않는다.
- 새 보고 자체의 AUX와 필수511비트/끝줄이 모이고 현재 연결 세대·세션·STATE·모드·passage/request가 일치할 때 준비 필드만 한 번에 공개한다. 전체 MachineStatus를 대입하지 않아 STOP/검사 소유권을 덮어쓰지 않는다.
- 새 긍정 값도 부분 수신만으로 공개하지 않는다. 실제 출력/예약/이동/HOME·시간·센서 CLEAR/보조 상태 변화, 해석/MCU 오류·STOP/HALT·단절/재부팅은 즉시 준비 무효화한다. STATUS 조립은 LINK_STATUS부터2초 내, 완성 보고 유효기간3초를 유지한다. 부분 보고로 완성 시각을 새로 찍지 않는다.
- ResetMegaPreparation/ExpectMegaSession/MarkSerialStopRequested/ExpireSerialStatus에서 조립 중 보고도 폐기한다. 이전 세션/회차·오류 직전 suffix가 준비를 되살리지 못한다.
- 기존 시험 ControlFixture::Prepared는 직전 complete=true로 조기 반환하지 않도록 이번 Report의 CLEAR_MS 실제 수신 횟수도 기다린다. 제품 코드를 준비 참값으로 우회하지 않는다.

파일별 전후 동작/검토 요청은 [양승희 전달 초안](FINAL03_STATUS_REVIEW_DRAFT.md), 변경 전후 해시는 [이번 기록](FINAL03_STATUS_SOURCES.json)에 기록한다. 기존 FINAL03_SOURCES.json은 이전 카메라6소스 보완의 고정 이력으로 보존한다.

### 이번 실제 재검증

| 항목 | 결과 | 실제 범위/로그 |
| --- | --- | --- |
| 최종 통합 MFC Release x64 | 빌드 성공 | build/verification/final03-status-Release-build.log |
| 최종 통합 MFC Debug x64 | 빌드 성공 | build/verification/final03-status-Debug-build.log |
| 신규 STATUS 조립 | 401 assertion 통과 | final03-status-checks.log: 최초/동일 분할, 부분 긍정 비공개, 실제 변화·오류, 누락/만료, STOP/HALT/재부팅/세션/연결 세대 |
| 기존 운전/STOP/복구 | 113 assertion 통과 | final03-status-control.log: MemoryChannel/v0.3 wire fixture |
| 기존 작업 연결 | 46 assertion 통과 | final03-status-work.log: mock API 상태/버전·작업 제한 |
| 기존 카메라 전달 | 44 assertion 통과 | final03-status-camera.log: 저장 이미지/가상 메타데이터·MemoryChannel |
| PC 파이프라인 | Debug/Release 각각43 통과 | pc-Debug.log / pc-Release.log: 저장 이미지 ONNX·합성 SIDE, 실제 촬영 없음 |
| MFC 통신·비전 연결 | 111 통과(기반94 포함) | mfc-checks.log. 합산 금지 |
| 기존 숨김 화면 회귀 | 41·실패0 | ui-compatibility-results.txt / final03-status-regression.log |

동일 보고를 실제 MemoryChannel에서 한 줄씩 별도 Pump한 시험과 직접 메시지 경계/가상 시각 시험을 구분해 포함했다. 원래 재현 결과 `build/final03-readiness-repro/result.log`는 수정 전1→0→1 증거로 보존한다. 수정 후 로그는 `SPLIT_RX: identical header/body keep SESSION=1 PREPARATION=1 HOME1_BUTTON=1`이다.

### 실물 범위와 다음 확인

이번에는 실제 COM/카메라를 새로 열지 않았고 HOME/LIVE/START·모터/서보·펌웨어 업로드·운영 API/DB·Pi·Git 게시는 실행하지 않았다. 실제 외부 SESSION 확인1은13절의 수정 전 사용자 관측이다. 수정 후 깜빡임 해소/실제 수신 주기·원문 RX 계측은 미확인이다.

사용자가 같은 MOBLE_PIPELINE_CONFIG/로컬 카메라 INI로 새 Release를 직접 실행하고, COM4/115200 연결→세션 등록 뒤 준비정보1/버튼이10초 이상 안정적인지만 확인하면 된다. HOME1/2=0/0은 아직 HOME하지 않은 상태이므로 그대로여도 정상이다. 준비정보1은 물리 HOME/구동/시작 허용의 보증이 아니다. 기존 센서/STOP·Arduino/카메라 개별 시험을 반복하는 요청이 아니다. HOME/LIVE/START는 별도 지시 전 누르지 않는다.

해소되지 않으면 실제 RX/시각·표시를 먼저 확인하고 기존3초 차단을 늘리거나 자동 HOME/START로 우회하지 않는다. 수정은 이 보완으로 멈추고 사용자 실제 결과를 기다린다.

## 15. STEP 1 수정 후 실물 확인·다음 연결 준비 — 2026-10-22 15:09 KST

새 Release를 같은 INI로 실행해 COM4/세션 등록 후 준비정보·버튼 안정 여부를 확인하도록 안내했고 사용자 ‘이상 무 이 다음에 뭐 진행해야됨?’ 답변을 받았다. 수정 후 깜빡임이 없는 것을 사용자 실제 관측으로 기록한다. 정확한10초 계측·준비 필드 전체 값·원시 RX/시각은 제공되지 않았으므로 임의 확정하지 않는다. 이전 ‘수정 후 실물 미확인’은14절 당시 상태다.

다음 목표는 정상 카메라 모듈1개를 실제 YOLO 판정으로 S1 정상 상자까지 배출하는 최종 공정이다. 기존 Arduino 정상 배출/카메라 품질 개별 시험을 반복하지 않는다. 현재 HOME·LIVE·START/물리 구동까지 완료한 것으로 해석하지 않는다.

읽기 전용 GET을 다시 수행했다: API health200/RUNNING(ready_for_inspections=false·DB 상태 NOT_CHECKED), current404/NO_RUNNING_WORK_ORDER. 서버 응답 성공은 DB 저장 준비/전체 스키마 검증 성공이 아니다. 현재 실제 활성 작업은 없으며 가짜 ID로 우회하지 않는다. 첫 조회 도구의 오류 응답 본문 처리 방식을 바로잡아 current404 JSON을 확인했고, 운영 변경/POST는 전혀 수행하지 않았다.

우선 사용자에게 MFC 점검·설정의 API 주소 `http://192.168.0.101:5000` 연결 테스트→작업·레시피 창 조회를 안내한다. 이 단계는 조회이며, 작업 시작 버튼은 아직 누르지 않는다. 이후 CAM_TOP@qualified-v2 작업 생성+RUNNING은 서버에 실제 작업을 기록하므로 별도 승인을 받아 진행한다. 현재 로컬 INI의 ApiEnabled0/ApiMode validate(검사 자동 전송 없음)는 유지한다.

작업/레시피 확인 후 구동부 전원/잔류 제품·분리 수단을 직전 확인하고 명시 HOME1/2→LIVE/PONG→START→제품1개 투입→TOP 센서 정지/INSPECT→새 프레임 YOLO→TOP_RESULT→MCU 접수/S1 배출 순서로 진행한다. 아직 어느 구동 명령도 승인/전송하지 않았으며 테스트 판정으로 AI를 대신하지 않는다. 단계별 실제 관측을 받고 기록한다.

이번 변경은 문서 관측 기록뿐이다. 제품 소스·설정·빌드·펌웨어·실제 장치·운영 DB·Git 변경 없음.


## 16. 준비 절차 묶음 안내

## FINAL-03 다음 준비를 묶어서 진행 — 2026-10-22 15:13 KST

사용자 ‘다음 진행 여러 작업 한 번에 묶어서 진행하자’에 따라 API 연결→카메라 모듈 작업·레시피 설정→전원/비움 확인→HOME1/2→LIVE 준비를 묶어서 사용자 조작으로 안내한다. 작업 시작은 실제 서버 작업1건 생성/RUNNING이고 컨베이어 운전 시작과 다름을 설명한다. HOME은 실제 서보 동작임을 명시한다. 기존 같은 작업이면 재사용하며 다른 작업을 임의 종료/교체하지 않는다.

이 묶음의 결과를 확인한 뒤 실제 START/정상 카메라1개 AI·S1 배출로 이어간다. 각 버튼마다 새 질문을 하지 않고 오류가 나면 해당 단계에서 원문을 받는다. 아직 준비 동작/서버 작업 생성·HOME/LIVE 성공 보고는 받지 않았고, 도구에서 실제 명령·POST·장비 조작을 수행하지 않았다. 소스/설정·펌웨어·Git 변경 없음.


## 17. 정상 카메라1개 전체 공정 직전 준비 확인

## FINAL-03 카메라 작업·장비 준비 사용자 확인 — 2026-10-22 15:23 KST

- 사용자 ‘다 정상이고 운전시작 버튼 활성화 됐음’ 보고. 직전 묶음(API/카메라 레시피·작업 등록/전원·HOME1·2/LIVE 준비)의 정상 완료와 START 활성화를 사용자 실물 확인으로 기록. 준비 필드 전문/개별 동작 시각은 미제공.
- 읽기 전용 WorkOrders current 재조회200: ID2 / FINAL03_CAM_01 / CAM_TOP@qualified-v2 / RUNNING / ended_at=null. 첫3초 조회는 시간 초과였으나 이후 재조회 성공. 담당 MFC의 작업 조회/준비 활성 근거와 도구의 일시 지연을 구분함. 별도 POST 없음.
- 다음 F03-02: 사용자 직접 운전 시작→정상 카메라 모듈1개 즉시 투입→TOP 감지/670ms 보정 정지→새 프레임 실제 YOLO→TOP_RESULT→Mega 접수→S1 배출/복귀→WAIT_CLEAR 확인을 한 묶음으로 안내. START 후 TOP 감지 제한 기본5초를 설명. 성공 결과는 아직 받지 않음.
- 다음 제품/회차 정리는 첫 결과 확인 전 진행하지 않음. TEST 판정 입력/시리얼 모니터 동시 점유 없음. 도구에서 COM/구동·소스/설정·펌웨어·Git 변경 안 함. 검사 저장 ApiEnabled0 유지로 운영 검사 저장 미실행.
