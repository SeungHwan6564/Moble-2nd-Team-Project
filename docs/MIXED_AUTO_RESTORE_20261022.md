# 혼합 제품 자동 인식·검사·분류 복구 보고

기준: 최종 로컬 `codex/final-integration`, HEAD `4758be3c22d664cb00632578b6616f0066e1a565`. FINAL-01~03 미커밋 작업을 보존한 후 이번 변경만 추가했다. 사용자 요청은 MFC·PC 연결부 수정/장비 없는 검증이며, 실제 COM·카메라 개방/제품 투입·HOME/START·운영 DB 변경·Git 게시는 금지다.

## 1. 원인 — 실제 호출 흐름

| 위치 | 이전 연결과 문제 | 이번 처리 |
| --- | --- | --- |
| CJobRecipeDlg::OnInitDialog/ProductCode/OnServerStart | MCP 또는 카메라 한 품종을 골라 해당 토큰으로 작업 시작 | 기존 화면에 ‘혼합 자동 인식’ 작업 범위를 기본 제공. 공통 검사 기준 묶음을 작업에 연결하며 실제 제품을 미리 정하지 않음 |
| CDataManager::ApplyWorkOrderEvent / WorkBlockedReason | 서버 recipe_version을 단일 품종 레시피에 대응해 job.productType에 기록 | 작업 메타데이터로 유지. MIXED는 작업 범위이며 AI 제품 enum에 추가하지 않음 |
| StartBlockedReason | 작업 품종을 기준으로 카메라 준비 조건 결정 | 실제 혼합 작업·두 품종 검사 기준·3대 카메라 및 기존 MCU/STOP/API 조건 확인. 기존 단일 품종 작업2는 혼합 START 차단 |
| CaptureInspectionWork → CVisionIntegration::BoundRequest | 선택 품종을 expected_product로 TOP 요청에 고정 | 서버 작업 범위를 work_product로 전달. 제품별 후보 레시피 목록을 TOP 입구에서 복사해 SIDE까지 불변 유지 |
| IntegrationPipeline::Engine::inspect TOP | 인식 품종이 expected_product와 다르면 예외/INSPECT_ERROR | 해당 예외 제거. 기존 YOLO의 실제 품종을 사용하고 그 품종의 검사 레시피를 선택/버전 검증 |
| Engine 예외 → CVisionIntegration::Publish/SendInspectionResult → Mega | 정상 다른 품종도 검사 실행 오류가 되어 진행 중단 | 품종 인식과 저장 귀속을 분리. 다른 품종 인식 자체는 오류 아님. 잘못된 작업 ID로 저장은 차단 |
| 작업 ID/레시피 TOP 고정 | 동일 work_order_id/token/revision을 SIDE/업로드에 유지하는 기능 자체는 필요함 | 유지. 서버 작업 토큰과 적용 제품 레시피 토큰을 분리하며 회차 도중 다른 작업으로 재귀속하지 않음 |

잘못 추가했던 제약은 ‘선택 작업 품종과 다른 정상 제품이면 검사 오류’다. MCU 세션/회차·요청, 최신 작업/카메라, HOME, 센서 CLEAR, STOP, timeout, 모델/기준 버전 검증은 필요한 제한으로 유지했다. FINAL-02.5 전체 롤백이나 START 조건 삭제는 하지 않았다.

## 2. 서버 계약·DB 확인 결과

확인 파일: WorkOrdersController, WorkOrderRequest DTO, WorkOrderService, WorkOrderRepository, InspectionSubmissionRequest, InspectionSubmissionService/SaveService, InspectionSubmissionRepository, MfcInspectionService 및 server/database/schema.sql.

| 질문 | 실제 계약 |
| --- | --- |
| 작업에 단일 품종 필드가 있는가? | 없음. 작업은 id/name/recipe_version/status/시각/중복 방지 UUID를 가짐 |
| recipe_version은 무엇인가? | DTO에서 최대64자 문자열. 서버 품종·레시피 catalog/enum은 없고 문자열을 저장함 |
| 작업 하나에 두 품종 회차를 저장할 수 있는가? | 가능. passages가 work_order_id FK와 별도의 component_type을 가짐. 한 작업=한 품종 DB 제약 없음 |
| 품종별 RUNNING 작업을 동시에 쓸 수 있는가? | 현재 API는 불가. StartAsync는 기존 RUNNING 존재 시409, current는 여러 RUNNING이면409. 임의 여러 작업 선택 금지 |
| 검사 저장은 품종과 작업 토큰을 대조하는가? | 서버는 작업 ID의 존재/RUNNING을 확인하며 실제 회차 품종은 검사 bundle에서 저장. 작업 recipe_version과 품종의 의미를 교차 검사하는 기능은 없음 |
| 혼합 작업을 위해 API/DB 변경이 필요한가? | 현재 구조에서는 불필요. 하나의 RUNNING 작업의 recipe_version에 명시적인 공통 기준 묶음을 기록하고 각 회차에 실제 품종 저장 가능 |

따라서 ‘서버가 단일 품종만 허용한다’는 이전 추정은 소스와 일치하지 않는다. 서버가 품종을 강제하지 않는다고 기존 카메라 작업2를 MCP에 재사용해도 된다는 뜻도 아니다. 사용자 금지와 명시 로컬 작업 의미를 클라이언트에서 엄격히 유지했다.

### 선택한 기존 계약 내 해법

로컬 목록에 `MIXED_AUTO@qualified-v2`를 추가했다. 이 토큰은 다음 두 기존 레시피를 참조하는 **작업용 기준 묶음**이다.

| 실제 TOP 인식 | 적용 제품 레시피 | 검사/처리 |
| --- | --- | --- |
| CAMERA_MODULE | CAM_TOP@qualified-v2 | 기존 TOP 렌즈 판정. MCU가 S1 또는 렌즈 불량 경로 결정 |
| MCP3008 | MCP_TOP_SIDE@qualified-v2 | 기존 TOP 라벨 + MCU 요청 시 LEFT/RIGHT 핀 검사. MCU가 S2/불량/HOLD 경로 결정 |
| UNKNOWN | 제품 레시피 임의 선택 없음 | 기존 UNKNOWN/HOLD 또는 실행 오류 계약 유지. 가짜 품종/작업 저장 안 함 |

TOP 내부의 제품별 판정은 기존 고정 YOLO 모델이 이미 수행한다. 이번 연결은 판정 알고리즘을 바꾸는 것이 아니라 결과 품종에 맞는 기존 레시피 ID/모델·기준 버전을 확정하는 일이다. 적용 제품 레시피는 별도 로컬 근거/업로드 교차 기록에 고정하고 기존 API의 카메라별 criteria_version/모델 정보는 유지했다. 서버에 없는 레시피 필드를 새 API 필드로 보내지 않는다.

대안: 여러 RUNNING 작업 허용은 Repository/current 계약 변경이 필요하므로 미채택. 제품마다 자동 작업 생성/종료·전환은 사용자 금지이므로 미구현. 작업 없는 실제 운전을 위해 저장 정책을 임의로 완화하는 방식도 미채택.

## 3. 복구한 운전 구조와 제한

1. 실제 혼합 RUNNING 작업과 명시 기준 묶음 확인. 작업 ID는 API가 반환한 값만 사용.
2. 기존 Mega SESSION/HOME/모드/PONG·출력/예약·센서 CLEAR·3대 카메라·API·STOP 조건 확인 후 START 요청.
3. MCU TOP 검사 요청의 연결 세대/SESSION/passage/request를 보존하고 서버 작업/두 제품 레시피 목록을 회차에 고정.
4. 기존 TOP YOLO가 실제 품종·품질 판단. 해당 품종 레시피를 선택하고 버전 확인 후 기존 TOP_RESULT 송신.
5. MCU가 공정 분기. 카메라 정상은 S1, MCP는 SIDE 요청 후 기존 OpenCV 결과를 SIDE_RESULT로 보내고 MCU가 S2 또는 불량 경로 결정.
6. 다음 회차의 실제 품종이 바뀌어도 동일 작업·세션 유지. 이전 회차의 품종/레시피/이미지를 재사용하지 않음.

현재 v0.3의 단일 제품 규칙을 유지한다. 정상 회차는 WAIT_CLEAR에서 사용자의 비움 확인/CLEAR 후 새로운 START가 필요하다. 시험에서도 이 순서를 지켰다. **작업/제품 레시피 재선택은 없지만, 임의 자동 CLEAR·자동 START를 추가한 것은 아니다.** 별도의 PC 공정 FSM은 만들지 않았다.

## 4. 잘못된 저장 방지와 근거 보존

- work_product는 저장 범위다. CAM 작업에 MCP를 인식해도 실제 MCP 결과를 INSPECT_ERROR로 바꾸지 않는다.
- 실제 품종이 작업 범위에 맞지 않으면 storage_work_id=0, upload 없음으로 처리해 HTTP 저장/재전송 큐에 넣지 않는다. 원래 후보 작업 ID와 실제 인정 저장 ID를 구분한다.
- CurrentInspection의 candidateWorkOrderId/workRecipeToken과 serverWorkOrderId/localRecipeToken을 구분한다. 미귀속 결과의 serverWorkOrderId는0이다.
- 동일 비전 worker에서 `Outbox/inspection-evidence/<검사UUID>/<요청번호>/`에 JSON과 검사 이미지를 남긴다. 실제 품종·원본 판정·작업 후보/인정 ID·적용 기준·MCU 식별자·오류/미저장 사유를 보존한다.
- 이 근거 폴더는 API outbox와 별개이며 자동 재전송/새 작업 재귀속 기능이 없다. DB 저장 성공으로 표시하지 않는다. 파일 저장 오류도 화면에 표시하며 저장 보장을 주장하지 않는다.
- 실제 저장 가능한 결과는 기존 원본 업로드·중복 방지·이미지·영수증 흐름을 유지한다. 동일 작업/UUID/MCU 회차/DB 회차를 교차 기록한다.
- 작업 상태 변경·종료·4초 만료/API 실패는 기존 STOP/결과 무효화 경로 유지. STOP 우선, 늦은 결과/다른 회차/다른 세대 거부도 유지했다.

## 5. 변경한 제품 파일·함수

| 파일 | 변경 |
| --- | --- |
| mfc/ManufacturingHMI/Core/CDataManager.h/.cpp | AutomaticProductRecipes/AutomaticRecipesBlockedReason 추가, LoadLocalWorkRecipes의 묶음 참조 로드, StartBlockedReason의 혼합 작업·3카메라 조건. 기존 상태 조립/STOP 코드 유지 |
| mfc/ManufacturingHMI/Core/COperatorManagement.h/.cpp | 관리용 MIXED 작업 범위/두 제품 레시피 참조 지원. 실제 AI 제품 enum 변경 아님 |
| mfc/ManufacturingHMI/Dialogs/CJobRecipeDlg.h/.cpp | 기존 화면의 기본 작업 범위 ‘혼합 자동 인식’, 묶음 선택/검사 설명. 이전 단일 품종 작업 조회/관리 기능 보존 |
| mfc/ManufacturingHMI/ManufacturingHMI.rc | 기존 ‘제품 종류’ 레이블을 ‘작업 범위’로 변경. 새 화면 없음 |
| mfc/ManufacturingHMI/Models/CurrentInspection.h | 작업 토큰/적용 레시피·후보/귀속 작업 ID 구분 |
| mfc/ManufacturingHMI/Core/CVisionIntegration.h/.cpp | BoundRequest/Cancel/Pump/SetCurrent/Publish에서 불변 제품별 레시피 전달·적용/미저장 상태·근거 경로 연결 |
| integration/pc/include/IntegrationPipeline.h | ProductRecipe, 요청의 work_product/product_recipes, 적용 토큰/근거 필드. 기존 wire/API 형식 유지 |
| integration/pc/src/IntegrationPipeline.cpp | Engine::inspect의 품종 고정 오류 제거, 인식 후 레시피 선택, 잘못된 작업 저장 차단, 근거 보존, 요청 lease/업로드 감사에 기준 고정 |
| integration/pc/config/work_recipes.ini | MIXED_AUTO 묶음과 기존 두 토큰의 명시 대응 추가. qualified-v2 그대로 |

테스트 변경: work_fixture, final02_control_check, final025_work_check, final03_camera_check, mfc_ui_integration_check, run_storage_stack.py. 단일 품종과 혼합 운전의 바뀐 준비 조건을 반영했으며 기존 안전 조건을 제거하지 않았다. 신규 mixed_auto_check/runner, mixed_mcu_check/runner는 저장 사진·MemoryChannel·실제 v0.3의 기존 host stub을 사용한다. 전체 파일·전후 해시는 MIXED_AUTO_SOURCES_20261022.json 참조.

## 6. 검증 결과

최종 집계는 이 문서 하단의 완료 기록과 로컬 `build/verification/mixed-summary.json`을 우선한다. 모의/저장 사진/실제 로컬 DB 검증과 새 실물 검증을 합산하지 않는다.

- MFC Debug/Release x64 및 변경 없는 API Release 빌드 확인.
- 혼합 MFC 시험: 하나의 adapter/작업/SESSION에서 CAMERA→MCP→CAMERA→MCP. 실제 저장 사진 ONNX/OpenCV 함수 실행, 매 회차 CLEAR/새 START, 작업·제품 레시피 재선택 없음.
- 같은 PC 결과 wire를 실제 v0.3 소스의 host stub에 입력해 S1/SIDE·S2 및 회차 완료/복귀 확인. 모터/서보는 stub이며 물리 배출 성공으로 기록하지 않음.
- 추가 v0.3 host: 렌즈/라벨/핀/라벨+핀, 라벨+SIDE HOLD, UNKNOWN/HOLD, SIDE HOLD, 실행 실패, STOP. 라벨 경로·두 불량 bit/좌우 원본 유지. 미확정 최종 집계 정책은 변경 안 함.
- 기존 운전113, 작업46, STATUS401, 카메라44, PC Debug/Release43, MFC111(기반94포함), 숨김 UI41, Mock HTTP11 재검증.
- 로컬 MySQL/API/Flask: 운영 서버와 다른 임시 datadir/loopback 포트만 사용. 혼합 작업1개에 실제 서로 다른 품종 회차 저장/조회/이미지·UUID 대조, 기존 중복 저장/작업 상태·특정 DB 회차 조회 회귀 실행.

시험 중 수정한 환경/시험 문제: MFC가 실행 중이어서 최초 Release 링크가 실패했고 사용자 종료 후 성공. Flask는 기존 읽기 전용 python-deps 경로를 사용해 패키지 설치 없이 해결. MFC 조회의 inspection_id는 기존 계약상 `passage:<DB id>`이므로 검사 UUID와 직접 비교하지 않고 DB request_id/원본 UUID와 별도 대조하도록 신규 시험을 바로잡았다. 제품/API 알고리즘을 바꿔 시험을 통과시킨 것이 아니다.

## 7. 실물 재개 전 조건과 미검증

- 실제 COM/카메라 개방·HOME/START·제품 투입·모터/서보·펌웨어 업로드·운영 API 저장/작업 변경·Pi 배포는 이번에 하지 않았다. 기존 개별 성공 이력은 보존하며 다시 시험하라고 요청하지 않는다.
- 운영 작업2(CAM_TOP@qualified-v2)는 변경하지 않았다. MCP를 이 작업에 저장하는 동작은 차단된다.
- 실제 혼합 운전에는 **사용자 별도 승인 후 기존 작업2 종료 및 새 MIXED_AUTO@qualified-v2 작업 등록**이 필요하다. 실제 반환된 새 ID를 사용하며 수치 예상/자동 생성하지 않는다. 이번 단계에서는 운영 POST를 보내지 않았다.
- 새 MFC로 실제 혼합 제품 공정을 검증한 결과는 아직 없다. 재개 승인 후 기존 장비 준비를 연결해 한 제품씩 확인한다. 카메라 USB 재연결 자동 복구 보류 등 기존 제한도 유지한다.
- 라벨 DEFECT+SIDE HOLD의 최종 집계/저장 정책은 여전히 미확정이다. MCU의 라벨 배출과 좌우 원본 결과를 보존하고 PC에서 임의 최종 판정을 만들지 않는다. 기존 UI의 최종 판정 보류와 저장 경로를 같은 조건으로 연결해 API 최종 결과 저장을 차단했다. 로컬 원본 증거는 남기며 별도 승인 없이 자동 재전송하지 않는다.
- 서버는 품종/작업 토큰 교차 검증을 제공하지 않는다. 이번 MFC는 이를 방지하지만 다른 클라이언트까지 서버에서 강제하려면 별도 계약/정책 검토가 필요하다. 이번 변경 범위에는 포함하지 않는다.

최종 검증 후 별도 승인 전 stage/commit/push/PR/main 병합 금지. 담당 원본5영역·Arduino v0.3·모델/알고리즘/DB 스키마/API 계약을 보존한다.

## 8. 최종 완료 기록 — 2026-10-22 17:47 KST

| 검증 종류 | 실제 실행 결과 | 근거 |
| --- | --- | --- |
| 최종 MFC | Debug/Release x64 성공 | build/verification/mixed-Debug-build.log, mixed-Release-build.log |
| 기존 API | Release 성공, 경고0/오류0 | build/verification/mixed-api-build.log |
| 혼합 MFC/비전/저장 귀속 | 87개 성공. 같은 작업·세션 4회차, 실제 저장 사진 ONNX/원래 OpenCV·MemoryChannel | build/verification/mixed-auto-checks.log |
| 실제 v0.3 소스 host | 13시나리오 성공. PC 실제 결과 wire→센서/출력 stub의 S1/S2·불량/HOLD·STOP | build/verification/mixed-mcu.log |
| 기존 제어/작업/준비 | 운전113·작업46·STATUS401·카메라44 | build/verification/mixed-control.log, mixed-work.log, mixed-status.log, mixed-camera.log |
| 기존 PC/MFC/화면 | PC Debug/Release 각43, MFC111(기반94 포함), 숨김UI41 실패0 | build/verification/pc-Release.log, pc-Debug.log, mfc-checks.log, ui-compatibility-results.txt |
| HTTP 실패/빈값/중복 등 | Mock HTTP11개 성공 | build/verification/mixed-mock-http.log |
| 실제 전용 로컬 서비스 | 혼합92·작업87·저장49·숨김작업UI10 성공. 한 혼합 작업에 카메라/MCP 4회차 저장/특정회차 조회/SQL UUID/Flask 이미지 대조 | build/verification/mixed-local-stack.log |

최종 로컬 서비스 결과: `build/stack-fixtures/15653ea031fd4cfc9d439433984cd0fe/result.json`. 시험 API는 loopback60724였으며 종료했다. 혼합 작업1의 DB 회차4/5/6/7은 이번 임시 DB의 값이다. 이 파일의 기존 작업 시험 ID2 등도 운영 작업2와 별개다. 포트 닫힘/소유 시험 프로세스 종료를 확인했다. 모의·실제 로컬 DB 항목은 서로 중첩되므로 합산하지 않는다.

최종 소스/범위 보존 확인은 `build/verification/mixed-summary.json`과 `MIXED_AUTO_SOURCES_20261022.json`에 기록한다. 이전 단계 보고/manifest는 당시 스냅샷으로 보존한다.

### 담당자 검토 초안 — 아직 발송하지 않음

- 양승희: 기존 작업 화면 기본 범위/레시피 선택, 혼합 START 차단 사유, 작업 토큰과 실제 적용 레시피/미저장 표시 확인 필요. 새 화면·독립 공정 FSM은 추가하지 않았음.
- 우지훈: 같은 작업의 서로 다른 passage 품종 저장과 기존 특정회차 조회/중복 업로드·회차 식별 계약 확인 필요. API/스키마/알고리즘은 수정하지 않았음.
- 김승환: 혼합 작업의 품종별 조회/이미지 대응과 미확정 DEFECT+HOLD의 최종 저장 보류 인지 필요. 기존 Flask·집계 코드는 수정하지 않았음.

### 실제 재개 시 남은 것

1. 사용자 승인으로 운영 카메라 작업2 종료 및 새 혼합 작업 등록/시작. 기존 작업 데이터·검사 이력은 보존하고 새 실제 ID를 사용함.
2. 새 MFC에서 현재 장비 준비를 연결해 카메라→MCP→카메라→MCP 실제 AI 전체 공정 관측. 기존 개별 시험을 다시 처음부터 요구하지 않음. 회차별 CLEAR/새 START는 MCU 규칙대로 유지함.
3. 라벨 DEFECT+SIDE HOLD 최종 집계/저장 정책은 사용자 결정 필요. 판정 전까지 원본 근거 보존·최종 API 저장 보류임.

이번 작업에서 실제 COM/카메라를 열거나 모터·서보·HOME/START를 실행하지 않았다. 운영 작업/검사 POST·펌웨어 업로드·Git 게시도 하지 않았다. 소프트웨어 보완은 여기서 마치고 실제 시험 지시를 기다린다.
