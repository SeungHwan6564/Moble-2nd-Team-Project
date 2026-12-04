# FINAL-03 정상 제품 혼합 실물 통합 결과

갱신: 2026-10-22 21:40 KST. 이 문서는 기존 Arduino·카메라 개별 시험을 반복한 기록이 아니라, 최종 MFC와 실제 비전·Mega를 연결한 제품 공정의 결과다. 앞선 준비 이력은 [STEP 1~2 보고](FINAL03_STEP12_LIVE_20261022.md)에 보존한다.

## 현재 결론

같은 운영 작업·레시피·MCU 세션에서 **카메라 → MCP → 카메라 → MCP** 4회차의 실제 자동 검사·정상 상자 배출·서보 복귀를 확인했다. 작업자가 매 회차 START와 제품 한 개 투입을 수행했고, AI 판정을 대신하는 TEST 명령은 사용하지 않았다. 회차 사이에는 사용자 비움 확인 후 기존 MFC의 회차 정리(CLEAR)를 수행했다. 무제한 연속 투입을 구현하거나 시험한 것이 아니다.

품종·단계 판정과 회차 연결은 실제 생성된 evidence.json 및 MFC 화면을 읽어 확인했다. 상자 도착·서보 복귀는 사용자 직접 관측이다. 배출 센서가 없으므로 프로그램의 물리 배출 확인 기능 또는 확인 양품 수량 집계가 검증된 것으로 확대하지 않는다. **운영 검사 DB 저장은 아직 하지 않았다.**

## 사용한 구성

| 항목 | 실제 기준 |
| --- | --- |
| 작업 영역 | codex/final-integration / 기준 4758be3c22d664cb00632578b6616f0066e1a565, 기존 로컬 미커밋 통합 유지 |
| MFC | mfc/x64/Release/ManufacturingHMI.exe, 17:35:08 빌드, SHA256 92ceddf9ac256b65ec076365d443f75be00cb77487eed01c81af3262abf22d37 |
| 로컬 설정 | integration/pc/config/mfc.final03-camera.local.ini, Mode=live, TOP0/LEFT1/RIGHT2, ApiEnabled=0, ApiMode=validate |
| Mega | 기존 v0.3 LABEL_SIDE_REQUIRED, COM4/115200. 이 제품 시험 중 펌웨어 변경·업로드 없음 |
| 작업 | 서버 반환 ID3 / FINAL03_MIXED_20261022 / MIXED_AUTO@qualified-v2 / RUNNING |
| 세션 | PC6DD1164E100045, 로컬 연결 세대8, 실제 회차1~4·요청1~6 |
| 실제 적용 레시피 | 카메라 CAM_TOP@qualified-v2 / MCP MCP_TOP_SIDE@qualified-v2, TOP 인식 후 자동 대응 |
| 모델·기준 | YOLO26n-28aeacd-20261021 / whole-product-4classes-conf060-qualified-v2, 기존 OpenCV 알고리즘 유지 |
| 장비 준비 | 사용자 비움·기구 간섭 확인 및 외부 모터/서보 전원 연결 후 기존 HOME1→HOME2→LIVE 버튼 실행. HOME1/2=1/1·준비정보1·LIVE·START 활성 확인 |

HOME1/2 및 LIVE의 MCU 준비 보고를 직접 확인했으며 첫 HOME의 실제 축 위치를 별도 계측한 것은 아니다. 이후 실제 제품 배출·복귀 관측을 구분해 기록한다. START 후 TOP 감지 제한5초에 맞춰 제품 준비와 투입 시점을 작업자가 결정했다. 별도 Serial 도구로 MFC의 COM 소유권을 침범하지 않았다.

## 4회차 결과

시각은 로컬 검사 근거 파일 수정 시각이며 물리 상자 도착 시각을 계측한 값은 아니다.

| 회차 | 제품 / 검사 ID | 요청 / 검사 근거 시각 | 실제 검사 결과 | 물리 관측 / 종료 보고 |
| --- | --- | --- | --- | --- |
| 1 | CAMERA_MODULE / 3f46598f365446219e0928c48b811fba | TOP 요청1 / 21:21:08 | TOP PASS. 측면 미실행, PASS로 대신 기록하지 않음 | 사용자 정상 상자 배출·S1 복귀 확인. MFC WAIT_CLEAR |
| 2 | MCP3008 / 54dda1ddc1184888a89e9be536e8fea8 | TOP 요청2 / 21:30:48, SIDE 요청3 / 21:30:56 | TOP·LEFT·RIGHT 모두 PASS | 사용자 MCP 정상 상자 배출·S2 복귀 확인. MFC WAIT_CLEAR |
| 3 | CAMERA_MODULE / 94cbaf01eaac43b1b548daa2ca07dbe8 | TOP 요청4 / 21:36:13 | TOP PASS. 측면 미실행 | 사용자 정상 상자 배출·S1 복귀 확인. MFC WAIT_CLEAR |
| 4 | MCP3008 / b604f0b362064b669d75a2be08bd6483 | TOP 요청5 / 21:38:19, SIDE 요청6 / 21:38:27 | TOP·LEFT·RIGHT 모두 PASS | 사용자 MCP 정상 상자 배출·S2 복귀 확인. 21:38:33 MFC WAIT_CLEAR |

MCP의 TOP 근거에는 필수 SIDE 정보 미수신 및 API 제출 보류 사유가 남아 있고, 같은 검사 ID의 SIDE 근거에는 두 측면 PASS와 TOP 결과가 함께 남았다. 서로 다른 제품 회차를 합친 결과가 아니다. 카메라 두 회차는 CAM_TOP, MCP 두 회차는 MCP_TOP_SIDE로 자동 대응됐으며 작업 토큰 MIXED_AUTO와 작업ID3·세션은 유지됐다.

TOP670ms/SIDE900ms/MOVE2 2500ms·PWM128·서보 각도와 속도는 기존 설정을 유지했다. 이번 시험은 설정 시간의 계측 오차나 기계 반복 정밀도 시험이 아니며, 실제 축 속도/상자 도착 시각은 계측하지 않았다.

## 근거와 검증 범위

실제 이미지·JSON은 Git 제외 로컬 경로 `build/final03-live-camera/outbox/inspection-evidence/<inspection_id>/<request>/`에 있다. 카메라는 TOP.png, MCP 완료 요청은 TOP.png·LEFT.png·RIGHT.png를 보존했다. 모든 근거의 database_saved=0, automatic_resend=0이다. 로컬 이미지 보존을 API·MySQL 저장 성공으로 표현하지 않는다.

- 전체 근거 목록: build/verification/final03-four-products-evidence.json.
- 실제 MFC 화면: final03-step3-camera-pass-visible-inspection-ui.json, final03-step4-mcp-pass-visible-inspection-ui.json.
- MCU 종료 상태: final03-step3-camera-pass-current.json, final03-step4-mcp-pass-current.json, final03-step5-camera-repeat-mfc.json, final03-step5-mcp-repeat-current.json.
- 기존 버튼 조작: HOME1/HOME2/LIVE 및 CLEAR의 실행 로그. 로그는 기존 MFC 버튼·정확한 확인창만 사용했고 사용자 물리 확인에 근거해 처리했다.
- 생산 소스/시험23파일 해시 재대조: final03-four-products-source-check.json, 변경0. 새 빌드·모의 시험은 이번 실물 단계에서 수행하지 않았다. 과거 빌드/모의 통과 기록은 유지한다.

완료 보고와 모든 원시 Serial 응답을 별도로 녹취한 것은 아니다. INSPECT 처리의 실제 실행 근거는 새 검사 파일·MFC 회차 결과·MCU 완료 상태·사용자 물리 관측이다. 개별 TOP_RESULT/SIDE_RESULT의 원문 ACK를 직접 확보했다고 기록하지 않는다.

## 표시 관련 관측과 남은 문제

1. 첫 CLEAR 후 보조 도구가 12초 안에 점검 화면에서 IDLE을 확인하지 못했다. 이후 실제 화면에서 IDLE·준비1·START 활성 확인 후 다음 시험을 진행했다. 숨겨진 페이지의 컨트롤은 이전 값을 유지할 수 있어, 이후 결과는 해당 화면을 실제로 표시한 뒤 읽었다. 최초 지연 원인을 MCU 지연 또는 통신 장애로 단정하지 않는다. 두 번째·세 번째 CLEAR는 각각 약0.5초 뒤 IDLE 보고를 확인했다.
2. 검사 화면은 제품·판정을 표시하지만 결과 송신 상태는 '대기열 등록 / MCU 접수 별도', 물리 배출은 '확인 불가 · 센서 없음'으로 표시한다. 실제 배출 성공과 별개의 표시 한계다. 이번에 UI/프로토콜을 임의 수정하지 않았다.
3. 상단의 서버 최신 검사 정보는 과거 DB 자료일 수 있다. 현재 로컬 실검사 ID와 서버 조회 회차를 혼동하지 않는다.
4. 4회차 정상 성공은 불량3유형·HOLD·STOP/통신 단절·장시간 반복 성공을 의미하지 않는다. 라벨 불량의 SIDE 필수·라벨 경로 유지 정책은 변경하지 않았다. 라벨 DEFECT+SIDE HOLD의 최종 저장 집계는 기존 보류를 유지한다.

## 운영 저장 단계 사전 확인과 다음 작업

21:39:51 읽기 전용으로 API health200, DB health200/CONNECTED/SELECT1, 현재 작업3 RUNNING을 다시 확인했다. DB health의 schema_verified/ready_for_inspections=false는 별도 저장 검증 미확인 표시이며, 저장 성공 근거가 아니다. Pi Flask의 /inspections 및 기존 /inspections/1은 모두200이었다. 기존 회차1 조회를 이번 실물4회차의 저장/이미지 검증으로 확대하지 않는다.

다음 STEP 6의 구체 대상은 **같은 작업3에 새 정상 카메라·MCP 회차를 저장하고, API가 반환한 DB 회차ID로 MFC와 Flask·이미지를 대조하는 것**이다. 기존 계약의 POST `/api/v1/inspection-submissions`를 사용한다. 로컬 설정의 ApiEnabled=1 / ApiMode=store와 실제 작업의 API 원점을 사용하는 기존 전송부로 연결한다. 서버·DB 스키마·알고리즘 변경은 필요하다고 확인되지 않았다.

현재 설정은 계속 ApiEnabled=0이며 아직 저장 설정 변경·MFC 종료/재실행·운영 검사 POST를 하지 않았다. 이번4회차를 임의로 재전송하지 않는다. 운영 신규 검사 저장은 사용자 승인 후 새 회차로 진행한다. MFC 재실행이 필요하면 현재 WAIT_CLEAR에서 제품·기구 상태와 COM 종료 영향을 먼저 확인하고, 재연결 후 명시 준비를 거친다. 재실행만으로 HOME/START를 자동 실행하지 않는다.

그다음 불량/HOLD 분류·STOP/오류·복구 실물 검증을 단계별로 이어간다. 이미 완료한 Arduino 및 카메라 개별 시험을 원점부터 반복하지 않는다.

## 이번 변경과 현재 정지점

제품 코드·모델·펌웨어·설정값은 변경하지 않았다. 이 보고서, PROJECT_STATUS.md, docs/HANDOFF.md, docs/INTEGRATION_CHANGELOG.md 및 Git 제외 시험 관측 로그/조작 보조 도구에 실제 결과를 기록한다. 기존 담당자 원본/브랜치·다른 작업 영역·로컬 미커밋 통합은 보존한다. Git stage/commit/push/PR/main 병합은 하지 않았다.

현재 MFC는 LIVE·작업3·세션 유지, 메인/보조 정지 출력·WAIT_CLEAR·START 비활성이다. 마지막 회차의 비움 확인/CLEAR 또는 새 START는 추가로 수행하지 않았다. 외부 구동 전원은 사용자 연결 상태를 유지하며 임의로 조작하지 않았다.

## STEP6 진행 보완 — 2026-10-22 21:53 KST

위21:40의 정지점 이후 사용자가 새 정상 카메라/MCP 각1회차 결과·이미지 운영 저장 및 MFC/Flask 조회를 승인했다. 사용자가 설비 비움/외부 구동 전원 분리를 확인한 뒤 기존 MFC로 마지막 CLEAR→IDLE→BENCH 전환을 수행했다. 설정 변경·MFC 종료/재실행 복합 요청은 실행 전 자동 승인 검토가 차단했고, 도구는 구체적인 사유를 제공하지 않았다. 실제 프로세스/설정 존재 여부를 확인해 요청이 미실행임을 확인했으며 같은 차단 동작을 다른 방법으로 자동 실행하지 않았다. 설정 파일만 별도 준비했고, 사용자가 기존 MFC를 닫고 제시된 PowerShell 두 줄로 새 MFC를 실행했다.

새 로컬 설정은 integration/pc/config/mfc.final03-store.local.ini이며 ApiEnabled1/ApiMode store, 기존 `/api/v1/inspection-submissions`, 별도 build/final03-live-store/outbox를 지정한다. Git 제외 확인 완료. 이전4회차나 기존 설정 파일은 변경하지 않았다. 저장 API의 실제 대상 주소는 기존 비전 연결부가 현재 서버 작업의 API 원점에서 구성한다.

기존 MFC 컨트롤로 API 연결 테스트·COM4/115200 직접 선택·연결·SESSION 등록을 수행했다. 새 PID22124, 세션 PCC5F9A080C1EE4A 확인1·준비정보1·HOME0/0·IDLE/BENCH·메인/보조 정지 출력·3카메라 수신·작업3 RUNNING/MIXED_AUTO를 확인했다. 연결 도구의 함수 이름이 PowerShell 기본 별칭과 겹친 오류는 실제 COM 요청 전에 수정했고 앱 소스는 변경하지 않았다. 원시 Serial을 별도 점유하거나 펌웨어를 업로드하지 않았다.

현재 사용자에게 외부 모터/서보 전원 재연결·HOME 간섭·정상 카메라 준비만 확인 요청했다. 이 설정의 새 HOME/LIVE/START·제품 검사·운영 검사 저장은 아직 미실행이다. 실제 저장 후에는 evidence.json의 사전 저장 플래그만 읽어 판단하지 않고, outbox의 서버 영수증 및 반환 DB 회차ID·API/MFC/Flask·이미지를 대조해야 한다. 기존4회차를 자동 재전송하지 않는다.

### 21:58 진행 상태

사용자가 외부 전원 연결·기구 간섭 확인·정상 카메라 준비 완료를 보고했다. 기존 MFC에서 HOME1(21:55:05~07)→HOME2(21:55:07~08)→LIVE(21:55:08)를 요청했고 각각 MCU 준비 상태가 완료된 것을 확인했다. 21:55:09와21:58:07의 실제 화면은 세션 PCC5F9A080C1EE4A 확인1·준비1·HOME1/2=1/1·IDLE/LIVE·메인/보조 정지 출력·3카메라 수신·운전 시작 활성이다. 근거는 build/verification/final03-step6-store-HOME1/HOME2/LIVE-execution.json 및 store-ready-to-start.json/store-current-observation.json이다. 초기 HOME 로그는 별도 initial 파일로 보존했다.

정상 카메라의 START/투입은 사용자가 동기화해서 진행하도록 요청했다. 현재 실제 투입/배출 결과는 대기이며 저장용 outbox도 아직 생성되지 않았다. 추가 START·제품 투입·검사 저장 성공으로 기록하지 않는다. 제품 코드·펌웨어·모델/검사 정책·Git 변경 없음.

## STEP6 새 카메라 실물 결과와 저장 차단 — 2026-10-22 22:10 KST

사용자는 새 정상 카메라 모듈의 정상 상자 배출·S1 복귀를 확인했다. 실제 새 근거는22:03:36 생성, inspection_id=f9d4f6c7fe9f46a186c726e4879f05b4, 작업3/MIXED_AUTO→CAM_TOP, 세션 PCC5F9A080C1EE4A·연결세대2·MCU 회차1·TOP 요청1, 제품 CAMERA_MODULE/TOP PASS다. 측면은 비대상이다. 22:04:08 실제 MFC에서 WAIT_CLEAR·준비1·메인/보조 정지 출력·START 비활성을 확인했다. 이는 앞선 저장 비활성4회차와 별개의 새 실물 회차다.

### 실제 자동 업로드 결과

MFC를 통해 실제 저장 POST가 실행됐으나 `API HTTP 503 IMAGE_STORAGE_NOT_CONFIGURED; original work order/request retained`로 실패했다. MFC 저장 추적은 '서버 작업3 → DB 회차 미저장'이다. outbox에 server_receipt.json이 없고 pending의 원본이 보존돼 있다. 새 DB 회차ID는 받지 못했다. 독립 읽기 GET에서 DB health200/CONNECTED이고, DB 최신은 이전 MCP 시험자료 passage:1·이미지URL null이었다. **현재 MCU 회차1은 실제 카메라이고, DB의 기존 회차1과 같은 제품이 아니다.**

| 구분 | 값 |
| --- | --- |
| 전송 request_id | ded6f200b9654ef9ba580431d06ff4d5 |
| 검사 inspection_id | f9d4f6c7fe9f46a186c726e4879f05b4 |
| 원본 본문 | 460765바이트, SHA256 16b47da2ba1ebaceebeff712eabbd1833b0249cd9105b7b9a57855046d457413 |
| 보존 경로 | build/final03-live-store/outbox/pending/ded6f200b9654ef9ba580431d06ff4d5/ |
| 보존 파일 | request.bin, metadata.json, manifest.yml, top_image.png, work_binding.json |
| 실제 화면 근거 | build/verification/final03-step6-camera-store-monitor.json, camera-store-current.json |
| 운영 GET 근거 | build/verification/final03-step6-camera-store-api-check.json |

실제 로컬 참조 소스를 확인했다. InspectionImageStorageService.CheckConfiguration은 설정 InspectionImages:RootPath가 비었을 때 이503을 반환하며, InspectionSubmissionSaveService.SaveAsync는 DB 접속/INSERT 전에 이를 호출한다. 실제 오류 표시와 일치하지만 원격 프로세스의 모든 설정을 직접 조회한 것은 아니다. 제품/비전 오류나 DB 로그인 실패로 단정하지 않는다.

### 최소 대응과 현재 대기

새 제품을 다시 검사하지 않는다. API PC의 전용 이미지 보관 폴더를 `InspectionImages__RootPath` 환경변수로 지정하고 기존 API를 재실행하는 방법을 안내했다. 사용자는 서버 PC에서 설정 진행이 가능하다고 응답했고, 아래 명령 실행 후 완료 응답을 기다린다. 기존 API만 Ctrl+C로 종료하며 DB SSH 터널 창은 유지한다. API의 기존 server/api 폴더 PowerShell에서 실행한다.

```powershell
$inspectionImageRoot = Join-Path $env:LOCALAPPDATA "MobleInspection\images"
New-Item -ItemType Directory -Path $inspectionImageRoot -Force | Out-Null
$env:InspectionImages__RootPath = $inspectionImageRoot
.\실행_Flask연결시험.cmd
```

현재 환경변수는 이 실행 창에서만 유효하다. 영구 설정은 실제 저장·조회 확인 후 기존 로컬 설정 관리 방식과 맞춘다. 코드·DB 스키마·비밀번호/터널은 바꾸지 않는다. 저장 설정 플래그는 이미 해당 이미지 검사까지 도달했으므로 임의로 다른 설정을 함께 바꾸지 않았다.

복구 후 재전송 대상은 위 원본 카메라 요청 한 건이다. Git 제외 build/verification/post_frozen_camera_once.py는 본문/ID/해시·원래 작업3 RUNNING을 검증하고 원본 multipart를 POST최대1회로 보낸다. 확인된 saved 응답과 같은 UUID·반환 DB 회차ID를 받은 경우에만 영수증 및 로컬 completed 상태를 반영한다. 이동 경로는 outbox 내부임을 확인하며 기존 완료 폴더를 덮어쓰지 않는다. 문법/원본 해시 확인만 했으며 현재 재전송은 미실행이다. 시간 초과·응답 불일치면 자동 반복하지 않는다.

이 일회성 데이터 복구는 MCU 운전·재촬영·새 ID 발급과 별개다. MFC 최초 전송의 실패 기록을 임의로 성공으로 주입하지 않는다. 실제 복구 성공 시 별도 영수증/API 조회 근거와 구분해 남긴다. 새 MCP 회차는 카메라 저장 상태 확인 뒤 진행한다. 현재 장비 WAIT_CLEAR를 유지하며 추가 CLEAR/START·Git 게시·제품 코드/펌웨어 수정은 하지 않았다.

### 22:14 서버 실행 명령 오류 확인

사용자가 명령 오류 화면을 제공했다. 실행 위치는 API 프로젝트가 아닌 사용자 홈이며, 상대경로의 실행.cmd를 찾지 못한 CommandNotFoundException이다. 재입력에는 PowerShell 변수 앞 역슬래시도 붙었다. 실제 서버 실행 경로를 확인하지 않고 상대경로 명령을 안내한 점을 정정했다. 현재 평소 API 실행 방식(.cmd/.bat, Visual Studio, dotnet 터미널)과 실제 파일 경로를 요청한 상태다. 경로를 추정해 다른 실행 파일을 반복 호출하지 않는다.

같은 화면에서는 SSH 터널 명령이 종료돼 PowerShell 프롬프트로 돌아와 있다. 다른 터널 창의 존재 여부까지 확인한 것은 아니다. 독립 읽기 GET에서22:13:20 API health200,22:13:22 DB health503 DATABASE_UNAVAILABLE을 확인했다. 사용자에게 별도 PowerShell 창에서 기존 SSH 포워딩을 다시 연결하고 유지하며 API는 다른 창에서 실행하도록 안내했다. 이미지 보관 설정 적용·재실행 성공은 아직 확인되지 않았다. 카메라 원본 요청은 미전송 상태로 보존하며 자동 반복하지 않았다.

## STEP6 카메라 저장 복구·조회 완료 — 2026-10-22 22:28 KST

사용자는 서버를 Visual Studio에서 실행한다고 설명한 뒤 재확인을 요청했다. 22:18:23~24의 실제 GET은 API health200, DB health200/CONNECTED, 현재 작업3 RUNNING/MIXED_AUTO였다. 이전 이미지 경로503이 해결됐는지는 읽기 health만으로 판단하지 않았다. 이미 승인된 카메라 원본 요청의 본문/ID/해시·원래 작업3을 검증한 뒤 딱1회 재전송했다. 원격 서버의 최종 설정 값/변경한 파일/Visual Studio 프로필 원문은 제공받지 못했으므로 특정 수정 방법을 실행했다고 기록하지 않는다.

### 실제 저장·조회 결과

| 항목 | 실물/운영 검증 결과 |
| --- | --- |
| 재전송 | 22:19:11~12, POST1회, HTTP201 SAVED/saved=true |
| 식별자 | 원래 inspection_id=f9d4f6c7fe9f46a186c726e4879f05b4 / request_id=ded6f200b9654ef9ba580431d06ff4d5 그대로 |
| 반환 DB 회차 | passage_id=2 / final_judgment=PASS |
| DB 조회 API | GET /passages/2: 작업3, RASPBERRY_PI_CAMERA_MODULE, OK, source=VISION_PC, 원래 product_inspection_id 일치, TOP 결과1행(result_id4) |
| MFC 규약 API | GET /mfc/inspections/2: DATABASE, passage:2, CAMERA_MODULE, PASS, TOP PASS·LEFT/RIGHT NOT_REQUIRED |
| Pi Flask | /api/dashboard/passages/2 및 /inspections/2 모두200, 같은 작업·회차·제품/판정·원래 검사ID 확인 |
| API 이미지 | /api/v1/mfc/images/4,200/image/png, 원본459658바이트와 동일 |
| Flask 이미지 | /api/images/4,200/image/png, 같은 원본 바이트와 동일 |
| 이미지 SHA256 | 원본/API/Flask 모두 7a8dcf7c7ce9793c6506f9569a6e325eb308cbfd26a676f1e2cd1e653845011d |
| 실제 MFC 화면 | 상단/검사 화면 passage:2·카메라 모듈·DATABASE/정상, TOP 검사 정지 이미지 수신/디코딩 완료. 좌우 비대상 |

MFC 화면 전환 직후에는 이미지 다운로드 대기였고, 재표시 후1.8초 관측에서 수신/디코딩 완료를 확인했다. 이 일시적 표기를 이미지 실패나 앱 수정 필요로 확정하지 않았다. 사용자의 브라우저 육안 검사를 받았다는 의미는 아니며, Flask 실제 HTTP 응답/PNG와 실행 중 MFC의 실제 컨트롤 표시를 직접 대조했다.

근거는 build/verification/final03-step6-camera-frozen-retry.json, camera-db2-api.json, camera-db2-flask.json, camera-db2-images.json, camera-db2-mfc-view.json, camera-db2-mfc-image-recheck.json이다. 원본 전송물과 같은 UUID의 서버 영수증은 outbox/completed/ded6f200b9654ef9ba580431d06ff4d5에 보존했다. 본문을 바꾸거나 새 ID로 재촬영하지 않았다. 원본 증거 JSON은 전송 전 플래그이므로 database_saved=0을 사후 저장 실패로 재해석하지 않는다.

이번 성공은 **최초 MFC 자동 전송 실패 → 승인된 동일 원본의 일회성 데이터 재전송 → 실제 저장/조회 복구**다. 원래 MFC 실패 기록을 성공으로 주입하거나 자동 재전송 기능이 구현됐다고 표현하지 않는다. 작업/검사/DB 회차/물리 배출의 사실을 구분한다.

### STOPPED 관측과 승인된 기존 복구

사용자의 설비 비움·정상 MCP 준비 응답 후 CLEAR를 준비했으나, 실제 MCU가 LIVE·STOPPED라 기존 보조 도구가 송신 전에 차단했다. 22:22:15 화면에서 세션 확인1·준비1·HOME1/2=1/1·메인/보조 정지 출력·BENCH만 활성 상태를 확인했다. MFC의 CVisionIntegration::Pump에는 검사 작업 기준이 만료/변경되면 STOP을 보내는 보호 경로가 있고 직전 API/DB 단절과 시간상 맞지만, 실제 HALT 원문이 없어 이번 정지 원인은 미확정이다. 임의로 소스를 수정하지 않았다.

STOP 잠금은 명시 승인 후 복구한다는 기존 사용자 조건에 따라, 별도 승인을 받은 뒤 기존 MFC의 BENCH→VERIFYEMPTY→RESUME→CLEAR→LIVE를 수행했다. 22:26:13~17 각 단계에서 실제 보고/다음 버튼 허용을 확인했고, 최종 IDLE/LIVE·세션 PCC5F9A080C1EE4A·HOME1/2=1/1·준비1·START 활성이다. 추가 HOME·자동 START·과거 동작 재출발 없음. 비움 확인은 사용자 관측이며 센서 배출 증거가 아니다. 구동 중 STOP 성능이나 모든 오류 복구를 검증한 것으로 확대하지 않는다.

현재 사용자가 새 정상 MCP 한 개를 START/투입해 TOP·좌우 검사·S2 배출/복귀를 확인하도록 요청한 상태다. 앱·MCU·알고리즘·모델·API 계약·스키마·Git 변경 없이 실물 기록과 Git 제외 보조 도구만 보완했다.

## STEP6 MCP 자동 저장·조회와 물리 배출 결과 — 2026-10-22 22:35 KST

사용자는 이번 MCP가 아슬아슬하게 정상 상자에 배출되지 않았으며 ms 값을 나중에 조금 조정하도록 지시했다. 따라서 이번 반복의 **물리 배출은 실패/보정 미완료**이고, S2 복귀 상세는 별도 미확인이다. 이전 정상 MCP 두 회차의 수거 성공 이력은 보존하되 이번 결과로 반복 배출 안정성이 확보됐다고 표현하지 않는다. 어떤 시간 값을 얼마나 바꿀지도 확정하지 않았고 설정/펌웨어는 그대로다.

### 검사·저장·조회는 별도로 성공

| 항목 | 실제 결과 |
| --- | --- |
| 실제 검사 식별 | 0468abda2ced4ffca67b08a7789a05a5 |
| 작업/세션/MCU 회차 | 작업3/MIXED_AUTO, PCC5F9A080C1EE4A, 회차2 |
| 검사 요청 | TOP 요청2(22:28:23), SIDE 요청3(22:28:31) |
| 실제 품질 검사 | MCP3008 / TOP PASS, LEFT PASS, RIGHT PASS |
| 자동 전송 | MFC가 기존 설정으로 전송. 카메라 복구용 보조 도구로 MCP를 재전송하지 않음 |
| 전송/영수증 | request_id=0977bb51769d485c86fc7c4adf53adac,22:28:35 SAVED/saved=true·DB 회차3·PASS |
| DB 조회 API | passage3/작업3/VISION_PC, 원래 product_inspection_id 일치, TOP/LEFT/RIGHT 모두 OK |
| 결과 행 | LEFT result5, RIGHT result6, TOP result7. 임의 번호가 아니라 API 반환값 사용 |
| 기준 버전 | TOP whole-product-4classes-conf060-qualified-v2, 좌우2026-10-19-end-anchor-v3 |
| Pi Flask | /api/dashboard/passages/3, /inspections/3 모두200. 같은 회차/검사ID/품종/판정 |
| 실제 MFC | passage:3, MCP3008, DATABASE/정상. TOP/LEFT/RIGHT 이미지 수신/디코딩 완료 |

MFC 화면 전환 직후 다운로드 대기였으나3초 후 재관측에서 세 이미지 모두 디코딩 완료였다. 반복 테스트/앱 수정 없이 완료 표시를 확인했다. DB의 final_judgment=OK 및 MFC/Flask의 PASS는 품질 판정이며 물리 배출 확인값이 아니다. Flask도 discharge_confirmation_available=false를 반환한다. 이번 수거 실패가 DB 장비 이벤트로 자동 저장됐다고 주장하지 않으며, 사용자 실제 관측을 이 문서와 로컬 검증 기록에 별도로 남긴다.

### 3채널 이미지 대조

| 채널 | 원본 바이트 | SHA256(원본/API/Flask 모두 일치) |
| --- | --- | --- |
| TOP | 420962 | a3b39f341ae0cc33f548f7ddd5a9dcf271d47c58bbde4d445fdef8906af9abcd |
| LEFT | 517030 | 9b97d74e3567cccc6f331c7048983211289a08db69e8d628e7d1ba6ca1e9aea8 |
| RIGHT | 335563 | f3881619d7e8be5d9f0b95eb21afa1c5f882fd154517b2e783ac0a9a01778163 |

API /mfc/images/7·5·6과 Flask /api/images/7·5·6 총6응답이200/image/png였으며 바이트까지 일치했다. 원본/서버 영수증은 build/final03-live-store/outbox/completed/0977bb51769d485c86fc7c4adf53adac에 있다. 상세 근거는 build/verification/final03-step6-mcp-db3-api.json, mcp-db3-flask.json, mcp-db3-images.json, mcp-db3-mfc-view.json, mcp-db3-mfc-images-recheck.json이다.

### 이번 단계의 완료 범위와 정지점

승인된 새 카메라·MCP 두 검사 건이 작업3의 DB 회차2·3으로 저장됐고, MFC·Flask 및 검사 이미지까지 대조했다. 카메라는 첫 자동 전송503 후 승인된 원본 재전송으로 복구됐고, MCP는 실제 MFC 자동 전송으로 성공했다. 이전 저장 비활성4회차는 재전송하지 않았다. outbox pending은0건이다. 실제 새 제품 수거를2개 모두 성공했다고 표현하지 않는다.

마지막 MFC 관측(22:31)은 LIVE·STOPPED 보고·메인/보조 정지 출력·START 비활성이며, 실제 정지 원문/발생 조작은 이번에 확보하지 않았다. 배출 실패 제품의 현재 위치도 별도 미확인이라 추가 CLEAR/복구/구동을 하지 않았다. 다음 실제 장비 조작 전 제품/기구 비움과 해당 승인 범위를 확인한다. 사용자 보류에 따라 배출 타이밍 재시험은 지금 요구하지 않는다.

남은 전체 검증은 불량/HOLD 분류, 구동 중 STOP/실행 오류·통신 단절·복구, 시연/담당 검토 등이다. 이번 저장 성공으로 전부 완료했다고 기록하지 않는다. 원격 이미지 경로/프로필의 영구 설정 값도 아직 미확인이다. 제품/시험23파일 해시 불변, 새 빌드·펌웨어 업로드·모델/알고리즘·API 계약/DB 스키마·Git 변경 없음. 실제 변경은 진행 문서와 Git 제외 관측/복구 보조에 한정한다.

## STEP7 렌즈·핀 불량 실물 결과와 직접 조작 인계 — 2026-10-22 23:10 KST

### 렌즈 누락 카메라

사용자 비움·표본 준비 및 기존 복구 승인 범위에서 준비 후, 사용자가 START/실물 투입하고 RIGHT 렌즈 불량 상자 배출을 확인했다. 첫 준비 후 다시 준비를 요청했을 때 BENCH/FAULT였으나 실제 HALT 원문은 없어 원인을 확정하지 않는다. 추가 비움 확인 후 기존 복구로 IDLE/LIVE를 만들었고 새 HOME 없이 실제 시험했다.

- 실제 검사ID: 2710edd0a28f4d70b8588884a93791d6. 당시 MCU 세션 PCC5F9A080C1EE4A/회차3/TOP 요청4.
- 결과: CAMERA_MODULE/TOP DEFECT, LEFT/RIGHT NOT_REQUIRED. 업로드 CAM_LENS_MISSING은 DB LENS_MISSING으로 대응한다.
- 전송ID c214841e90bc42d29faccd1fbf8a9282의 SAVED 영수증: DB 회차4/DEFECT. GET 회차4의 작업3/VISION_PC/원래 검사ID·TOP 결과8·렌즈 누락 확인.
- 근거: build/verification/final03-step7-lens-result-current.json, final03-step7-lens-db4-initial.json 및 completed/c214841e90bc42d29faccd1fbf8a9282의 원본/영수증. 사용자 관측은 실제 RIGHT 상자 도착이며 배출 센서 자동 증명은 아니다.
- 이번 회차의 MFC 이미지 디코딩/API·Flask 원본 바이트 대조는 미실행이다.

### 사용자 직접 조작과 핀 누락 경로

사용자가 MFC 사용법을 익히며 나머지 불량/HOLD 표본을 한 개씩 직접 시험하고 AI는 결과를 확인하는 방식으로 변경했다. 이후 버튼/복구/구동은 사용자 담당이다. 23:07에는 실행 중 MFC의 표시만 읽어 LIVE/IDLE·세션 PC0A11D01F04A248 확인1·HOME1/2=1/1·준비1·3카메라 수신·메인/보조 정지 출력을 확인했다. 세션이 이전과 다른 사실만 기록하며 변경 조작/재연결 원인을 추정하지 않는다.

| 항목 | DB 회차5 | DB 회차6 |
| --- | --- | --- |
| 실제 검사ID | 62c72d249798406da8595b95ad56b13e | 9ff384351a634fdfbee9c359e34cd78d |
| 전송ID | 9397bac946c34ae187678add1656a522 | d841ed1559ec443ab8227c4b930a1af1 |
| 영수증 | SAVED/DEFECT | SAVED/DEFECT |
| 카메라 결과 | TOP PASS/LEFT DEFECT/RIGHT PASS | TOP PASS/LEFT DEFECT/RIGHT PASS |
| 저장 불량 | MCP_PIN_MISSING/핀3·6 판정 | MCP_PIN_MISSING/핀3·6 판정 |

두 영수증/원본 metadata는 build/final03-live-store/outbox/completed의 해당 전송ID 폴더에 있다. 실제 핀 번호 육안 대조·각 채널 서버 이미지 대조는 아직 하지 않았다. 사용자는 처음 서보3이 동작하지 않는다고 보고한 뒤 잘못 봤고 제대로 갔다고 정정했다. 따라서 최신 핀 불량 표본의 실제 끝단 배출은 사용자 확인 성공으로 기록하되, 두 저장 건 모두의 물리 성공을 각각 확인했다고 쓰지 않는다.

실제 참조 v0.3 Settings.h의 PIN_DESTINATION=2(END)와 보조 auxLoadTestedConfiguration/auxPrepare를 읽었다. END는 CENTER_SLOT=5도/불량 역회전으로, 좌우로 밀어내는 왕복이 아니다. 이전 명령 위치가 이미 중앙이면 새 회차에서 큰 회전이 보이지 않을 수 있다. 실제 당시 서보 각도는 계측하지 않았고 고장/코드 결함으로 확정하지 않는다. 관측 근거는 build/verification/final03-pin-servo3-observation.json이다.

이번 조사에서는 버튼/COM/장비 명령·제품 코드/설정·펌웨어·Git 게시를 변경하지 않았다. 남은 것은 사용자 선택의 라벨/복수 불량/HOLD 시험, 신규 이미지 상세 대조 등이다. 정상 MCP 배출 ms 보정 보류, 라벨 DEFECT+SIDE HOLD의 미확정 저장 차단은 유지한다.

### STEP7 보완 — 라벨 불량 회차의 실제 서보3 미동작 / 2026-10-22 23:14 KST

사용자는 다음 시험에서 이번에는 실제로 서보3이 움직이지 않아 실패했다고 보고했다. 앞선 핀 누락 성공을 취소하거나 이번 실패를 성공으로 덮어쓰지 않는다.

최신 완료 전송ID c37ff35fa2c84e01a1e43a844777a17c/검사ID a83a831681c44e52850e1f199c7dcfbd는 작업3/MCP3008, TOP DEFECT(MCP_LABEL_MISSING), LEFT PASS, RIGHT PASS다. 영수증은 SAVED/DEFECT/DB 회차7이며, 라벨 불량 후 SIDE 검사·결과 저장은 수행됐지만 물리 분류는 사용자 보고 실패다. 신규 이미지의 API/Flask 대조는 하지 않았다.

소스상 LABEL_DESTINATION=0/LEFT, LEFT_SLOT=60도이므로 서보3이 이미 같은 위치였던 경우 외에는 분류 위치 이동이 필요하다. 직전 실제 물리 각도는 확인하지 않았다. auxPrepare가 requestGuide를 요청하고 serviceGuide의 명령값 도달/400ms 정착 뒤 PREPARED를 반환하며, 메인 전달은 해당 준비 후 허용한다. 실제 축 위치 센서가 없어 소프트웨어 PREPARED는 물리 도달 증거가 아니다. 코드상 명령 흐름만으로 전원/신호/기구/서보 고장 또는 코드 결함을 확정하지 않는다.

build/verification/final03-guide3-failure-observation.json의 23:14 MFC 읽기는 TRANSFER_AUX/메인 PWM128·보조 상태 확인 불가/세션 준비 확인1이다. 읽은 설정 화면이 숨겨져 있으면 표시 갱신이 지연될 수 있어 현재 실제 구동으로 단정하지 않는다. 사용자가 동작 중/걸림이면 운전 정지를 누르고, 서보3이 중앙 그대로 무음인지 부분 이동/진동인지 알려주도록 요청했다. AI는 버튼/복구/구동·COM 재개방·코드/업로드를 수행하지 않았다.

사용자는 가이드가 중앙 통과 위치 그대로이며 소리·진동도 없다고 확인했다. 실제 통합 dispatch는 입력을 대문자로 바꿔 MainCore에 전달하고 보조 g1 수동 명령을 노출하지 않는다. MFC Serial 허용 명령도 서보3 단독 제어를 지원하지 않아 보조 원본 도움말만 보고 g1 60을 안내하지 않았다. 진단 명령 추가/펌웨어 변경은 하지 않았으며, 사용자에게 정지·모터 전원 분리 후 서보3 전원 접점의 DC 전압을 측정하도록 요청했다. 값/고장 원인 확정은 대기다.
