> 2026-10-24 최신 인수/서버 검증과 해상도 전송 반영은 [MFC 최신 안내](README.md)와 [공유 현황](../PROJECT_STATUS.md)을 우선합니다. 아래 미연결/미게시 문구는 작성 당시 이력입니다.

# UI 복원·미전송 검사 복원/재전송 — 2026-10-23

대상은 다운로드 통합본이다. 기준 UI 프로젝트(outputs/ManufacturingHMI_EnvironmentMonitoring_Checked)는 수정하지 않았다. Git 게시와 실제 장비/운영 서버 실행은 하지 않았다.

## 화면과 실제 기능
- 점검·설정의 패널 배치/간격/캡션을 지정 UI에 맞췄다. 추가했던 준비·복구·상세·작업 버튼 줄과 기본 화면의 숫자 입력을 없앴다.
- 실제 Serial/복구/작업 API/비전 Pump와 명령 송신은 이전 통합본으로 보존했다. 화면 복원 때문에 실제 기능을 미지원 상태로 되돌리지 않았다.
- 사용자 승인에 따라 컨베이어·서보 버튼은 기존 상세 입력 창을 연다. PWM·이동시간·서보각도·증감·최종 이동 버튼 및 기존 확인/안전조건/ACK 처리는 그 창에서 유지한다. 기본 버튼을 누르는 것만으로 숨겨진 기본값을 전송하지 않는다.
- AUTO/MANUAL 버튼도 실제 모드 확인용 상세 창을 연다. BENCH/LIVE를 AUTO/MANUAL로 임의 해석해 전송하지 않으며, 상세 창의 원래 모드 버튼/확인/MCU 보고를 유지한다. STOP은 기존 실제 전체 정지 처리기를 사용한다.
- 운전 상태 영역의 운전 준비/비움 확인·다음 검사 준비/오류 복구 버튼 3개를 제거했다. 내부 명령 처리/MCU 규약은 삭제하지 않았다.

## 기존 multipart 저장 경로 연결
- 기존 persist_upload를 UploadOutbox.cpp로 분리하고 CMake 라이브러리에 등록했다. CApiClient의 일반 JSON POST로 검사 PNG를 전송하지 않는다.
- 신규 보관 요청에 upload_retry.txt를 함께 기록한다. 최초 URL 전체/검증 모드/시도 횟수/다음 재시도 시각을 디스크 flush 및 원자적 교체로 보존한다. multipart 본문/boundary/ID/metadata/PNG/work_binding은 다시 만들지 않는다.
- worker가 Outbox::list("pending") → load → 원래 work_binding 대조 → HttpResultClient::send 순서로 복원한다. 한 번에 한 건을 전송하며 기존 최초 전송과 재전송 worker도 겹치지 않는다. UI/Serial 처리는 HTTP를 기다리지 않는다.
- 5초마다 재시도 가능한 항목을 확인한다. 실패 간격은 5/15/30/60/120/300초이며 다음 시각도 저장하므로 앱 재시작이 일정과 ID를 초기화하지 않는다. 사용자 '저장 재시도'는 일정만 앞당기며 새 검사/촬영/장비 명령을 만들지 않는다.
- timeout/네트워크/HTTP408·429·5xx는 pending, 400/401/403/404/409 등의 영구 실패·손상·작업 귀속 불일치는 review로 보존한다. 서버 성공 응답도 기존 ID·saved·passage 검증 후 영수증이 디스크에 저장된 경우만 completed로 표시한다.
- validated에도 영수증을 보존하며 DB 저장 완료로 표시하지 않는다. validate 항목은 실제 저장 주소로 바꾸지 않는다.
- 사용자 승인: 주소/모드 기록이 없는 기존 pending은 자동 전송하지 않고 review에 원문 보존한다. 현재 연결 주소와 다른 신규 pending도 주소를 바꾸지 않고 보류·확인 필요로 표시한다.
- 운전 탭 서버·수신 상태의 제목 줄에 미전송/확인 필요/완료 수와 저장 재시도를 표시한다. PC 업로드 연동 비활성 시 이 줄을 숨긴다. 이 수는 보관함 항목 수이며 생산 수량이 아니다.

## DEFECT/HOLD 규칙
필수 채널 완료 시 DEFECT+HOLD 혼재만을 이유로 업로드를 생략하던 분기를 제거했다. 원본 채널 판정/사유/불량/PNG는 보존하고 ERROR/PENDING/필수 검사 미완료는 기존 제출 검증이 차단한다. 로컬 제품 표시는 DEFECT→HOLD→PASS를 적용한다. MCU에 보내는 채널 결과와 분류 제어는 그대로다.

다운로드된 서버 소스에는 이전 HOLD 우선 정책/버전 표기가 남아 있다. 서버 담당자가 최신 bundle-defect-first-v1을 배포했는지 공동 확인해야 하며, 이번에 서버 소스나 DB를 변경하지 않았다. 이미 저장된 기존 영수증·회차를 새 정책으로 재작성하지 않는다.

## 검증과 한계
- 네이티브 MFC UI 625항목: 3개 해상도/기본 숫자 입력 제거/실제 상세 입력 보존/창 열기만으로 구동하지 않음/운전 버튼 제거/저장 재시도 UI의 MCU 비간섭/기존 이미지·품질·회차 분리 확인.
- 재시도 상태 33 + 복원 orchestration 43항목 통과. 실제 임시 디스크의 상태/재시작을 사용했고 Outbox와 HTTP 응답은 모의다. 원본 바이너리 일치, ALREADY_SAVED, 손상/귀속/주소 차단, validate 분리, 영수증 실패를 확인했다.
- 기존 메모리 채널 회귀: 수동136/FINAL02 113/운전 순서173/시작 설정48 통과.
- MOBLE_PC_INTEGRATION의 MFC C++ 컴파일 통과. 이 PC에 OpenCV SDK가 없어 OpenCV를 사용하는 UploadOutbox/실제 HttpResultClient를 포함한 전체 pc_integration 링크 및 실서버 왕복은 미검증이다. 모의 시험을 실제 multipart 전송 시험으로 표현하지 않는다.
- 기본 MFC는 Debug/Release x64 전체 다시 빌드로 확인한다. 이전 OBJ 혼합 방지를 위해 이번에도 기본 경로 Rebuild를 사용한다.

## 실행/공동 시험
실제 업로드 실행본은 기존 integration/pc/build.ps1로 라이브러리와 MFC를 함께 다시 빌드해야 한다. 새 UploadOutbox.cpp를 포함하므로 예전 pc_integration.lib만 재사용하면 안 된다. 기존 사용자 INI/ApiEnabled/ApiMode/Outbox 설정은 바꾸지 않았다.

공동 시험: 저장 API 일시503 → 원래 pending 유지 → 앱 재시작 → 같은 ID/body로 재전송 → SAVED 또는 ALREADY_SAVED 영수증/완료를 확인한다. 추가로 validate DB미저장, 409 review, URL변경 보류, DEFECT+HOLD의 실제 서버 정책을 확인한다. 장비 촬영/구동은 이 시험의 필수 조건이 아니다.

장비 없는 시험: python integration/pc/tests/run_upload_retry_checks.py. VS2022 C++ 도구가 필요하며 결과/fixture는 새 TEMP 폴더에 보존된다.
