# FINAL-01 최종 PC 소스 결합·장비 없는 검증 보고

작성일: 2026-10-22 KST. 현재 단계: **FINAL-01 완료 / FINAL-02 승인 대기**.

## 1. 이번에 실제 완료한 것

최신 MFC `feature/mfc@4758be3c22d664cb00632578b6616f0066e1a565`에서 별도 worktree를 만들고, 기존 전체 PC 통합본의 API·Flask·DB 관련 소스 및 저장 시험을 결합했다. 최신 MFC의 화면·작업·레시피·알람·검사 소유권·STOP 구조를 유지했다. 특정 DB 회차 조회만 최소 보완했다.

- 최종 로컬 작업 영역: `final-integration-20261022`.
- 통합 브랜치: `codex/final-integration`, HEAD는 위 기준 커밋 그대로다.
- 원본 영역: `integration-vision-api`, `mfc-integration-fix`, `integration-main-mega`, `conveyor-label-side-fix-20261022`, 개인 Project2 및 팀 원래 폴더를 변경하지 않았다.
- Git 전략: FINAL-01~05 통합 변경을 이 로컬 영역에 미커밋 상태로 유지한다. 최종 검증 후 전체 diff·산출물·민감 설정을 검토하고 사용자 별도 승인으로만 GitHub에 반영한다. 중간 커밋·푸시·PR·병합을 하지 않는다. 미커밋 통합은 사용자가 선택한 방식이다.

## 2. 소스 구성과 출처

| 영역 | 최종 기준·처리 |
| --- | --- |
| MFC 전체 | 최신 `4758be3` 유지. 기존 전체 PC의 오래된 mfc 트리는 가져오지 않음 |
| PC 비전 | 최신 MFC에 이미 포함된 IntegrationPipeline·CVisionIntegration·검사 런타임 유지 |
| TOP | 고정 `integration/pc/assets/top_yolo_46fd595.onnx`, SHA-256 `df02da395c9999cc0e1a981318ed96474059c93885712da283b8c6b9336f62a0`, qualified-v2 유지 |
| SIDE·카메라 | 기존 OpenCV·수집·장치 관리 구조 그대로 유지 |
| API | `integration-vision-api`의 현재 로컬 파일. 담당 기준 `feature/opencv@fefa284c7b5f2ea8bd394c860a30786d16a3c367` |
| Flask·DB | 같은 원본의 현재 로컬 파일. 담당 기준 `feature/flask@3f4ea44c18887dfe0b1c8acdf42aa5846003b175` |
| 저장 시험 | 기존 `integration/pc/tests/run_storage_stack.py` 반영 후 Windows 전용 시험 DB 종료 확인만 보완 |
| Arduino | 외부의 기존 v0.3 LABEL_SIDE_REQUIRED 소스·업로드본 유지. 이 작업에서 교체·컴파일·업로드 안 함 |

전체 가져온 파일 **159개**와 원본 SHA-256, 원본 HEAD·브랜치, 미커밋 출처 여부는 [FINAL01_SOURCES.json](FINAL01_SOURCES.json)에 기록했다. 그중 **84개**는 기존 PC 영역의 미커밋 변경·미추적 파일에서 온 것이다. 이 숫자는 신규 개발량이나 코드 오류 수가 아니다. 사람이 확인할 목록은 [FINAL01_FILE_LIST.md](FINAL01_FILE_LIST.md)다.

`base_files`는 최신 MFC 작업 영역의 기준 파일 목록이며, `imports`는 기존 PC 영역에서 선별한 실제 로컬 파일의 출처다. `destination_sha256_at_assembly`는 결합 시점의 대상 상태이고 Git 기준 원문은 `base_git_blob_sha256`로 별도 기록한다. 텍스트 줄바꿈만 다른 경우는 기능 변경과 구분한다.

Controller 두 개뿐 아니라 DTO·Service·Repository·DB transaction·이미지 저장·DI 등록·설정 예시·계약·관련 시험을 함께 반영했다. WorkOrdersController/InspectionSubmissionsController가 실제 서버 빌드와 회귀 시험에 포함된다. DB 스키마의 의미·기존 API 계약·판정 정책은 수정하지 않았다. 개인 설정·운영 DB·기존 빌드 캐시는 복사하지 않았다.

### Arduino 기준을 잘못 사용하지 않기

이 worktree의 기존 `arduino/`는 `4758be3`에 포함된 역사적 소스다. **여기서 펌웨어를 빌드하거나 Mega에 올리지 않는다.** 현재 장비는 별도로 보존된 v0.3을 사용한다. 현재 펌웨어 참조 해시는 출처 JSON의 `firmware_reference`와 로컬 보존 증거에 남긴다. FINAL-01은 PC 소스 결합 단계다.

## 3. 실제로 수정한 기존 코드·함수

| 파일·담당 | 수정 함수·내용 | 기존 동작 영향 |
| --- | --- | --- |
| `mfc/ManufacturingHMI/Communication/CInspectionReader.h` · 양승희 | 기존 Start(base) 유지, Start(base, int64 passageId) 오버로드와 내부 StartRequest 선언, 요청 설정에 회차 번호 추가 | 기존 화면 호출 변경 없음. 임의 경로/DEMO 선택 기능을 되살리지 않음 |
| 같은 경로 `.cpp` · 양승희 | Start 오버로드·StartRequest·ReadCycle | 최신 조회 유지. 양수 ID로 특정 회차 조회. 응답 ID 불일치면 스냅샷 발행·이미지 다운로드 전에 Failure. 명시 회차 404는 실패이며 최신 NO_INSPECTIONS만 기존 빈 결과로 처리 |
| `integration/pc/tests/mfc_pipeline_checks.cpp` · 통합 시험 | PipelineChecks의 API 저장 시험 구간 | 기존 latest 검증 유지. 저장 영수증의 회차·3장 이미지 확인과 latest가 아닌 이전 회차 조회를 추가. 기존 조건 삭제·우회 없음 |
| `integration/pc/tests/run_storage_stack.py` · 통합 시험 | main의 finally 종료 구간 | Windows mysqld 하위 프로세스가 남는 현상을 확인해 포트/datadir 재대조→전용 mysqladmin shutdown→소유 프로세스/포트 종료 기록을 추가. 저장·API·DB 계약 및 검증 조건은 유지 |

추가 검증 파일:

- `tests/integration/inspection_reader_check.cpp`: 실제 loopback HTTP를 사용하는 조회 경계 시험.
- `tests/integration/run_inspection_reader_checks.cmd`: 기존 VS/MFC 도구로 해당 시험 빌드.
- `tests/integration/run_inspection_reader_checks.py`: 자체 로컬 HTTP 시험 서버와 요청 기록. 장비·운영 API·DB 연결 없음.
- `tests/integration/final01_sources.py`: 원본 및 반영 소스 해시·Git 상태 대조. 기준 재작성/재결합을 차단하며 이후에는 verify만 사용.

`IntegrationPipeline`, `CVisionIntegration`, `CSerialManager`, YOLO/OpenCV·카메라 소스, MCU/보조 소스, MFC 화면·작업·레시피·알람 코드는 수정하지 않았다. 최신 MFC의 `currentInspection`, 중복 실행 방지, STOP·취소·늦은 결과 차단을 유지한다.

## 4. 이번 최종 영역에서 실제 다시 실행한 검증

아래 결과는 과거 시험 결과를 옮겨 적은 것이 아니라 이 worktree에서 빌드·실행한 결과다. 기본 94개는 통합 111/121개에 포함되므로 수를 합산하지 않는다. 43개와 저장 옵션 48개 역시 같은 시험의 다른 실행이다.

| 검증 | 이번 결과 | 범위·한계·증거 |
| --- | --- | --- |
| 통합 MFC x64 Release/Debug | 모두 빌드 성공 | `build/verification/Release-build.log`, `Debug-build.log` |
| 통합 비활성 일반 MFC Release | 빌드 성공 | 별도 build/standalone 출력. 통합 실행 파일을 덮어쓰지 않음 |
| PC 비전·요청/결과 계약 | Debug/Release 각각43개 통과 | 저장 TOP 사진·실제 ONNX·합성 SIDE. 실제 카메라/COM 아님 |
| Serial·STOP·MFC 검사 연결 | 111개 통과 | MemoryChannel. 기존94개 포함 |
| 최신 화면·작업·레시피·알람·검사 소유권 | 숨김 MFC37개 통과, 실패0 | 실제 컨트롤 회귀. 장비 현장 조작 아님 |
| 새 회차 조회 경계 | 81개 확인 통과 | latest/특정 회차, 불일치·잘못된 ID·404/503/빈 결과·DEMO·형식 오류·이미지 없음·교체/취소 후 늦은 결과. 잘못된 회차 이미지 요청0 |
| ASP.NET API Release | 경고0·오류0 | 최신 저장/작업 서비스 포함 |
| API HTTP 기존 회귀 | 26+6+51+13개 통과 | 합계96개. 자체 로컬 API, 실제 DB 쓰기 없음 |
| 업로드·작업 HTTP | 32개 통과 | 자체 로컬 API |
| API 저장 Service | 18개 통과 | DB 대체 세션·자체 임시 파일 |
| API MFC 변환·이미지 경로 | 19개 통과 | 기존 단위 검증 |
| 실제 로컬 MySQL/API 기존 회귀 | 53개 통과 | 새 MySQL8.2 전용 데이터 디렉터리·별도 API, 운영 DB 아님 |
| PC 업로드·저장·중복 전송 | 저장 옵션 PC48개 통과 | 기존 pipeline_checks에 실제 로컬 HTTP 저장 옵션 |
| MFC 검사→저장→조회 | 121개 통과 | 기존94개 포함. 저장 영수증 회차·이미지 및 더 이전 회차 조회 |
| 저장→Flask·이미지 | 23개 통과 | 아래 전용 stack fixture. 제품 회차3개·실제 검사 행7개. 물리 제품 처리 성공 아님 |
| Flask API 조회 웹 회귀 | 65개 통과 | 기존 tests_api. preview CSV 시험은 운영 CSV 구현 성공이 아님 |
| 원본 보존 | 통과 | 원본5개 Git 작업 영역의 HEAD·브랜치·index·diff·파일 해시, 별도 Arduino v0.3 확인 |

저장 통합 증거: `build/stack-fixtures/8ce1c71a0b474c81b2f5b81120a5a80b/result.json`. native-output.txt, mfc-output.txt, API/MySQL 로그와 함께 보관한다. 자체 MySQL 포트와 데이터 디렉터리를 대조한 뒤에만 해당 전용 DB에 schema.sql을 적용했다. 운영 주소는 사용하지 않았다. 시험이 만든 프로세스는 시험 종료 시 정리했다.

### 환경·실행 문제를 구분한 기록

- API는 저장소 루트에서 기존 설치 SDK **10.0.301**, 대상 net8.0으로 빌드했다. 원본 global.json의 9.0.316은 변경하지 않았다. 해당 API 하위 디렉터리에서 직접 dotnet을 실행하면 설치 SDK와 선택 문제가 생길 수 있으므로 루트 실행을 사용한다.
- Flask/pytest는 기존 `pc_integration_20261021/python-deps`를 읽기 전용 PYTHONPATH로 재사용했다. PYTHONDONTWRITEBYTECODE=1을 사용했고 새 패키지·프레임워크를 설치하지 않았다.
- 저장 Service 검증 최초 실행1회는 필수 workspace 인자를 누락해 실패했다. 제품 코드 오류가 아니며, 해당 로그를 `api-storage-unit-missing-argument.log`로 남겼다. 정확한 인자를 전달한 재실행18개가 통과했다.
- 첫 stack 시험은 저장/조회23개가 통과했지만 Windows mysqld 하위 프로세스가 남았다. 해당 시험의 datadir·포트를 확인해 전용 DB만 정상 종료했고, 최종 영역의 시험 종료 처리를 최소 보완했다. 재실행 결과와 DB 포트/소유 프로세스 종료 확인을 함께 기록한다. 원본 시험 도구와 운영 DB는 변경하지 않았다.
- 기존 PC README의 잘못된 제어문자/실행 경로를 새 영역에서 바로잡고 최종본 재검증 경로를 추가했다. 원본 문서는 변경하지 않았다.

## 5. 이번에 검증하지 않은 것

- 실제 COM 연결, 센서·모터·서보, 촬영 장치 개방, 펌웨어 업로드 없음.
- 운영 API 신규 저장·작업 생성/종료·운영 DB 변경·Pi 배포 없음.
- 실제 제품1개의 센서→AI→분류→운영 저장 전체 성공을 주장하지 않음.
- Arduino와 카메라 개별 시험은 담당자 인계·기존 실물 기록을 이어받으며 처음부터 재시험하지 않음.
- v0.3 라벨 불량 후 SIDE 검사·복수 원인 보존·라벨 경로 배출의 실제 AI 결합은 FINAL-03/05에서 확인.

## 6. 남은 문제와 FINAL-02 접점

**FINAL-01의 결합·빌드·장비 없는 검증을 막는 미해결 오류는 없다.** 아래는 승인 범위를 나눈 다음 단계 작업이다.

| 접점 | FINAL-02에서 연결할 내용 |
| --- | --- |
| CSerialManager::SendLine / Run | MCU 기존 명령 형식의 SESSION·MODE·HOME·START·PING·명시 복구를 단일 writer에 제한적으로 추가. 일반 명령 대기 중 STOP 우선 유지 |
| CSerialManager::SendPriorityStop / Disconnect / ArmInspection | STOP 이후 검사 결과 송신 잠금·세대·MCU 준비를 명시 복구와 연결. 현재 Disconnect의 송신 잠금 초기화를 실제 재출발 허용으로 해석하지 않음 |
| ParseMegaBenchLine / CDataManager::ApplyMegaMessage | SESSION 접수, 준비 조건, LINK_STATUS/보조 상태, HOME_READY·비움·MODE 등 실제 보고 반영 |
| CDataManager::StartBlockedReason | 현재 실제 AUTO 차단을 무조건 제거하지 않고 최신 MCU 준비·세션·작업·카메라 조건으로 연결 |
| CCommandManager::CheckRequest / Submit / ObserveSerialEvent | 요청 송신·MCU 응답·동작/실패를 구분하고 기존 가상 AUTO_START를 실제 준비/START 요청 접점에 연결 |
| CConfigDlg::PumpSerial / CManufacturingHMIDlg::OnStart·OnStop | 기존 버튼과 상태 펌프 사용. 재연결 자동 HOME/START/RESUME 금지 |

SESSION은 MCU의 최대16자·대문자/숫자/밑줄/하이픈 규칙을 따른다. 기존 INSPECT/TOP_RESULT/SIDE_RESULT/INSPECT_ERROR 계약은 재사용한다. MFC가 제품 이동 FSM을 새로 만들지 않는다. 실제 장비 연결 전 모의 Serial부터 검증하고 별도 사용자 승인을 받는다.

후속 단계에서 해결할 항목:

- FINAL-03: 기존 카메라 역할/설정을 확인한 후 새 촬영·실제 AI 결과와 Mega 회차를 연결. 개별 카메라 시험 전체를 되풀이하지 않음.
- FINAL-04: 실제 작업 번호·운영 주소·SSH 터널 확인, 승인된 새 결과 저장과 MFC/Flask 동일 회차 조회. 현재 작업/레시피 관리와 실제 작업 API 연결은 완료가 아님.
- FINAL-05: 라벨 DEFECT+SIDE HOLD에서 MCU 경로·MFC 표시·API 집계 차이 합의. 원본 채널 결과를 임의 변환하지 않음. 실행 오류/UNKNOWN 저장, MCU 이벤트·실제 배출·DB 기록 연결의 남은 범위를 구분.

## 7. 담당자 검토 초안

[FINAL01_REVIEW_DRAFT.md](FINAL01_REVIEW_DRAFT.md)에 양승희·우지훈·김승환별 수정/보존 범위와 요청을 기록했다. 현재는 초안이며 담당자에게 메시지·최종 보고를 전달하지 않았다. Git 커밋·푸시·PR·main 병합도 하지 않았다.

전체 현재 변경 경로·상태·최종 해시는 [FINAL01_CHANGE_INDEX.json](FINAL01_CHANGE_INDEX.json)에 기록했다. 빌드·운영/시험 데이터·로컬 비밀번호 설정은 이 목록에 포함하지 않았다. 원본 보존 대조: Git 영역5개·파일2,219개·별도 v0.3 파일39개·최신 기준 보호 파일365개 통과.
