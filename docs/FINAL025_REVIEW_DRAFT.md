# FINAL-02.5 담당자 검토용 초안 — 아직 미전달

기준: 최신 MFC `4758be3` + FINAL-01/02 로컬 통합. 원본 담당 브랜치/폴더는 변경하지 않음. [전체 보고](FINAL025_REPORT_20261022.md) 참조.

## 양승희 — 기존 MFC 파일 변경

| 기존 파일/함수 | 수정 전 | 수정 후·이유 | 기존 기능 영향/검토 요청 |
| --- | --- | --- | --- |
| Communication/CApiClient.h/.cpp, Post/Request | GET 전용, POST 거부 | 기존 WorkOrders 시작/종료 경로만 bounded POST, UTF-8 JSON, 취소와201 응답 지원 | GET/이미지/기존 URL·취소·리다이렉트 제한 유지. 인증 정책 변경 없음. 호출 범위 검토 필요 |
| Core/CDataManager.h/.cpp, StartBlockedReason 및 작업 메서드 | 실제 작업 미연결, 가상/로컬 job과 실제 작업 ID 접점 없음 | 서버 작업 스냅샷/유효성·세대/로컬 레시피 대응·검사 캡처·최근 저장 영수증 | 기존 시연·카메라·MCU 조건 유지. API 오류/만료 후 유효성 해제 확인 필요 |
| Core/CCommandManager.cpp, Tick | MCU/핑·STOP 관리 | START 대기 중 작업 유효성 소실에도 우선 STOP | 공정 FSM 추가 없음, 기존 STOP 우선 유지 |
| Core/COperatorManagement.h, OperatorRecipe | id/version/product/label | 명시 목록의 modelVersion/criteriaVersion도 보관 | 기존 초안·선택/알람 메서드 유지. 서버 레시피로 오해하지 않는지 확인 필요 |
| Dialogs/CJobRecipeDlg.h/.cpp | 초안 보관·선택만, 작업 시작/종료/적용 비활성 | 기존 시작/종료 버튼을 실제 API에 연결. 적용 위치는 current 작업 조회. 서버 ID/상태와 로컬 품종 대응 표시 | 창·콤보·초안 보존. 이름/임시 번호와 서버 ID를 구분하는 문구 검토 필요 |
| Dialogs/CConfigDlg.h/.cpp | Serial/비전·API 조회 연결 | 같은 창에서 WorkOrders HTTP worker 연결/결과 펌프, 명시 callback, 작업 변경 시 STOP 제한 | 실제 COM 자동 연결 없음. 기존 Serial 소유·준비/복구·상태 UI 유지 |
| Models/CurrentInspection.h, Dialogs/CMonitoringDlg.cpp | MCU 문맥·검사 UUID/저장 메시지 | 고정된 서버 작업 ID/token, 기존 요청/저장 영역에서 작업→DB 회차 표시 | 현재 결과와 과거 저장 영수증이 섞이지 않는지 확인 필요 |
| ManufacturingHMI.rc | 초안 입력 라벨 작업 ID | 실제 입력 용도인 작업 이름으로 표시 | 리소스 창/컨트롤 ID 유지 |
| ManufacturingHMI.vcxproj / MfcUiIntegrationChecks.vcxproj | 기존 소스 구성 | 새 작업 클라이언트 번역 단위 포함 | Debug/Release·통합 비활성 빌드 유지 |

새 파일: Models/ServerWorkOrder.h, Communication/CWorkOrderClient.h/.cpp. 단일 bounded HTTP worker·세대/불변 이벤트를 사용함. 기존 API 조회/Serial 소유자를 교체하지 않음. 기존 검사 JSON 파서와 같은 로컬 비캐시 WinRT factory 수명을 사용함.

추가 검토: 활성 작업일 때 초안 잠금, 조회 실패/4초 만료 문구, 작업 종료와 MCU 정지의 구분, 실제 API 응답 후에만 작업 활성화되는지 확인 필요. 최종 검증 표는 전체 보고 참조. 실물 조작은 이번에 미실행.

## 우지훈 — API/PC 수집 담당 검토

- Controller/DTO/Service/Repository/스키마·인증/계정 정책 변경 없음.
- POST start는 생성+RUNNING, finish는 COMPLETED, current404는 정상적인 빈 결과로만 처리함. 실제 취소/목표 수량 API를 만들지 않음.
- 사용자 승인으로 기존 recipe_version에 로컬 ID@version을 기록함. 서버 품종·레시피 데이터 모델 신설 아님. 검토 필요.
- 검사/작업 UUID·MCU 회차·서버 작업 ID·DB passage_id는 각각 유지함. API metadata/원본 전송 계약을 임의 확장하지 않음.
- TOP/SIDE 알고리즘·카메라 수집 코드 미수정. 작업 품종/런타임 버전이 맞지 않는 경우 연결부에서 오류/정지로 처리함.

## 김승환 — Flask/DB 담당 검토

- Flask 및 DB 스키마/완료 수량 집계 변경 없음.
- 실제 새 전용 로컬 DB에서 새 작업 ID에 검사/3이미지를 연결하고 MFC·Flask 같은 회차 조회를 확인하는 시험을 추가함. 운영 Pi/DB 쓰기 없음.
- 목표/완료 수량과 서버 recipe catalog는 기존 계약에 없어 미완성으로 명시함. 후속 정책 변경은 별도 논의 필요.

## 통합 연결부와 시험 변경

- Core/CVisionIntegration.h/.cpp: 과거 INI WorkOrderId 대신 실제 API 작업 캡처, TOP/SIDE 동일 고정값, 늦은 결과 취소·기존 업로드의 출처 보존, 저장 영수증 처리. 기존 검사 소유권/알고리즘/STOP 유지.
- integration/pc/include/IntegrationPipeline.h 및 src/IntegrationPipeline.cpp: 요청의 고정 작업 정보, 같은 MCU 요청 재사용 방지, 품종/버전 대조, upload/outbox의 불변 대응 기록. YOLO/OpenCV 판정 계산 변경 없음.
- integration/pc/config/work_recipes.ini 신규, mfc.example.ini의 명시 목록 안내 및 예전 WorkOrderId 사용 중단.
- 기존 MFC/비전/Serial 시험 fixture에 명시 작업 상태 또는 실제 HTTP current를 공급함. 기존 검증 조건을 제거하지 않음.
- 새 FINAL-02.5 단위/실제 API/오류 HTTP/숨김 작업 UI·교차 추적 시험과 보존 대조 추가. 모의 상태/HTTP와 실제 전용 DB 결과 구분 필요.

Git stage/commit/push/PR/병합은 수행하지 않음. FINAL-03 실제 장비 연결은 별도 사용자 지시 대기.

## 실제 변경 함수 상세

- CDataManager: StartBlockedReason 보완. LoadLocalWorkRecipes, ConnectWorkOrders, ApplyWorkOrderEvent, ExpireWorkOrder, WorkBlockedReason, WorkMutationBlockedReason, CaptureInspectionWork 추가. worker 수신 시각 기준으로 오래된 대기열 응답도 무효 처리함.
- CWorkOrderClient: Connect/Disconnect/Submit/Run/TryPop, ParseWorkOrderJson/WorkOrderStartJson 신규. 기존 WorkOrders 계약만 사용함.
- CApiClient: Post/Request, AsyncState의 outgoing payload 수명. JSON POST 본문도 취소/비동기 HANDLE_CLOSING까지 보존함. GET 이미지 처리 제한은 유지함.
- CConfigDlg: 생성/소멸 callback 연결·해제, OnApiTest, PumpSerial, PumpWorkOrders. 기존 Serial/화면 구조 유지함.
- CJobRecipeDlg: Refresh, OnServerStart/OnServerFinish/OnServerRefresh 및 메시지 매핑. 현재 API 상태와 최근 요청/초안 기록을 구분해 표시함. 기존 초안/콤보 핸들러 보존함.
- CCommandManager: Tick의 START 대기 중 작업 무효 STOP 조건만 추가함.
- CVisionIntegration: 생성자, BoundRequest, Pump, PumpUploads, Cancel, SetCurrent. 현재 회차의 작업 스냅샷과 이미 생성된 저장 요청 출처를 분리함.
- IntegrationPipeline: model_identity, Request::operator==, RequestGate::begin, Engine::inspect, persist_upload. 식별자/버전/품종 연결과 로컬 대응 기록만 추가함.
- CMonitoringDlg: Refresh에서 고정 작업/DB 회차 표시. 모델/레시피 구조 필드와 프로젝트 빌드 목록, 리소스 입력 라벨은 위 표 참조.

최종 시험 수치·실제/모의 구분은 FINAL025_REPORT_20261022.md 결과 표가 기준임. 각 파일 전후 SHA-256은 FINAL025_SOURCES.json 참조.
