> main 게시 구성은 [현재 반영 기준](MAIN_RELEASE_20261024.md)을 우선한다. 서버는 최신 ad11797을 포함하며 아래 구 후보 설명과 구분한다. Git 기본 저장 비활성/현재 PC 개인 저장 활성도 구분한다.

# MFC 최신 UI·기존 통합 제어 결합 결과

기록: 2026-10-24 21:13 KST. 사용자 승인 범위인 로컬 MFC 통합·장비 없는 검증을 완료했다. Git 커밋·푸시·PR·병합과 실제 장비/운영 서버 조작은 하지 않았다.

## 1. 실행할 후보와 보존 원본

- 새 후보: `tmp/final-mfc-merged-20261024` (Project2 기준). 실행 파일은 후보 안의 `mfc/x64/Release/ManufacturingHMI.exe`다.
- 기존 원본: `tmp/final-mfc-ui-integration-20261023`. 시작 시 보존한 827개 파일의 SHA256이 모두 유지됐다. 원본 폴더를 덮어쓰지 않았다.
- 공통 Git 기준: `dd454dc0676ff098db5fd238aabba20f71fb2631`. 최신 기능 출처: `feature/opencv@ad11797349af51f372f5e67d8c83930572d7ef68`.
- 새 후보는 별도 파일 폴더다. 새 작업 브랜치/커밋을 만들지 않았다. 기존 게시 checkout의 HEAD와 5개 미커밋 항목도 그대로다.
- 출처·파일 SHA256: [전체 코드/시험 목록](MFC_MERGE_SOURCES_20261024.json). 검증 원시는 `build/verification/mfc-merge-20261024/`에 있다.

## 2. 결합한 기능

| 영역 | 현재 동작 |
| --- | --- |
| 최신 화면 | 새 운전/점검/환경 화면, 공정 흐름, 작은 창 스크롤, 입력 필드, 수동 요약, 작업/레시피·알림 창을 반영함 |
| DB 최근 50건 | 서버 실제 VISION_PC 목록, 회차 직접 조회, 최신 DB 결과 복귀, 목록 오류·빈 결과·마지막 성공 구분 |
| 현재 검사 | DB 목록 연결과 현재 제품의 사진/판정/저장을 분리함. `현재 검사`로 돌아올 수 있고 DB 조회가 MCU 공정이나 검사 소유권을 바꾸지 않음 |
| 사진 | 새 WIC 검증·크기 제한·동일 회차/채널 사진 유지 적용. 다른 회차 사진 재사용 금지. URL 없는 현재 검사 이미지도 표시하며 STOP으로 무효화된 현재 사진은 재사용하지 않음 |
| 품질 알림 | 실제 서버 summary/alerts/acknowledgements 계약 사용. 서버 판정 우선, summary만으로 가짜 알림 생성 금지, 성공 ACK 후 읽음 처리, 실패/단절/늦은 ACK 구분 |
| 저장 재전송 | 같은 UUID·요청 원문·원작업·목적지·모드 유지, 재시작 후 복원/재시도·간격 제한·영수증 보존. 목적지 불일치/손상/과거 목적지 미상 요청은 확인 대상으로 둠 |
| 기존 준비/복구 | 일반 3버튼과 상세 MCU 8명령을 복원하고 기존 명령 관리자에 연결함. 명시 요청 → MCU 응답 확인, 실패 시 후속 중단, 자동 START 없음 |
| 환경/NC | 최신 환경 배치에 기존 ENV 송신/일치 ACK·타임아웃·STOP 취소·NC 잠금 조건을 유지함. PC 참고 저장과 MCU 적용은 별개 |

### 기존 기능을 보호하기 위해 직접 결합한 부분

| 파일·함수 | 조정 이유와 영향 |
| --- | --- |
| `ManufacturingHMIDlg.cpp`: 메시지 맵/OnOperatorAction·조회 이벤트 | 최신 화면에 일반 준비/다음 검사/복구 경로를 유지하고 DB browsing/quality reader를 함께 연결함. 중복 메시지 항목 없이 기존 명령 관리자를 사용함 |
| `Core/CDataManager.h` | 최근 목록·품질·재전송 상태만 추가. 기존 CDataManager.cpp의 NC/ENV/원자적 STATUS/START 차단은 보존 |
| `Dialogs/CConfigDlg.cpp/.h`: Build/Refresh/PumpSerial/CameraConnectionState | 최신 레이아웃에 3절차·상세 MCU·작업/알람 진입점을 추가. 기존 단일 Serial·ENV ACK 처리·CameraFresh를 유지 |
| `Dialogs/CAdvancedMcuDlg.cpp` | 새 상세 수동 UI와 기존 NC 입력·래치·거부 사유 표시를 결합함. NC 미수신을 정상으로 표시하지 않음 |
| `Dialogs/CMonitoringDlg.cpp/.h`: Refresh/OnShowCurrentInspection/OnBrowse* | `recentMode`가 현재 제품을 가리지 않도록 화면 선택을 별도로 관리. 현재/DB 저장 표시·사진을 분리하고 일반 3버튼 복원 |
| `Dialogs/HmiTheme.cpp`: CHmiApiImage::SetInspection | DB 사진 검증을 유지하면서 URL 없는 LOCAL_INSPECTION 실제 바이트를 허용. 무효화된 현재 사진은 표시하지 않음 |
| `EnvironmentMonitoring/CEnvironmentDlg.cpp/.h`: Build/Refresh/OnApplyMcu | 최신 그래프·정렬/스크롤을 유지하고 기존 CanApplyEnvironment → ENV_SET → Written → 일치 ACK 연결을 사용함 |
| `Core/CVisionIntegration.cpp/.h`: PumpUploads | 새 저장 복원만 결합. 기존 TOP/SIDE 검사, 검사 소유권, STOP 늦은 결과 폐기·혼합 운전은 유지 |
| `integration/pc/src/IntegrationPipeline.cpp`, `include/IntegrationPipeline.h` | 저장 함수를 UploadOutbox.cpp로 분리하고 복원 접점을 추가함. 현재 촬영·판정 부분은 유지 |
| `integration/pc/src/UploadOutbox.cpp`, `UploadRecovery.h`, `UploadRetryState.h` | 원문·UUID·작업·목적지 확인 및 영속 재시도 상태. MCU 구동을 재실행하는 기능이 아님 |
| `vision/runtime/automatic/http_result_client.cpp`, `outbox.cpp` | 일시 HTTP 오류 재시도 분류와 Windows 폴더 이동의 제한된 재시도. 요청 재작성/대상 덮어쓰기 금지 |

## 3. 그대로 유지한 기준

Arduino 전체 소스·핀·메인/보조 FSM·정지 시간·서보 각도/속도는 변경하지 않았다. 현재 S3 우157°·보조9500ms·TOP670/SIDE900/MOVE22500ms를 보존한다. CSerialManager/CCommandManager/COperatorSequence 및 CDataManager.cpp의 기존 ENV/NC/STOP/세션 처리도 원본과 동일하다.

YOLO 고정 모델·qualified-v2, 혼합 제품 자동 인식, 카메라 정상 S1/MCP 정상 S2, 라벨 불량 SIDE 필수와 모든 원인 보존, OpenCV·CameraFresh·현재 640×480 수집을 유지한다. 새 브랜치의 1600×1200 촬영 변경과 DEFECT 우선 정책을 이번 MFC 결합에서 자동 채택하지 않았다. 기존 DEFECT+SIDE HOLD 미확정 처리와 UNKNOWN 저장 한계는 여전히 남아 있다.

API/Flask/DB 소스·스키마와 운영 데이터는 변경하지 않았다. 새 최근50·품질 API는 우지훈의 최신 서버 계약이 있어야 동작한다. **이 후보의 `server/`는 기존 보존본이며 이번에 최신 서버 묶음을 가져온 것이 아니다.** 최신 서버/Flask는 해당 브랜치 버전으로 별도 사용해야 한다. 서버 미지원·404·503을 빈 정상 결과로 대체하지 않는다.

## 4. 실행한 검증

| 검증 | 결과 | 근거 |
| --- | --- | --- |
| MFC Debug x64 | PASS | `build/verification/mfc-merge-20261024/Debug-build-delivery.log` |
| MFC Release x64 | PASS | `build/verification/mfc-merge-20261024/Release-build-delivery.log` |
| 환경 제어 | PASS | `build/verification/mfc-merge-20261024/environment-checks.log` |
| NC 비상정지 | PASS | `build/verification/mfc-merge-20261024/estop-checks.log` |
| 수동 제어 | PASS | `build/verification/mfc-merge-20261024/manual_control-checks.log` |
| SESSION/HOME/START/PING/복구 | PASS | `build/verification/mfc-merge-20261024/final02-checks.log` |
| 작업 연결 | PASS | `build/verification/mfc-merge-20261024/final025-checks.log` |
| STATUS 조립 | PASS | `build/verification/mfc-merge-20261024/final03_status-checks.log` |
| 혼합 자동 검사 | PASS | `build/verification/mfc-merge-20261024/mixed_auto-checks.log` |
| EXE 옆 INI | PASS | `build/verification/mfc-merge-20261024/startup_configuration-checks.log` |
| 운전 준비/회차/복구/품질 모델 | PASS | `build/verification/mfc-merge-20261024/operator-checks.log` |
| 특정 회차 조회/오류/늦은 응답 | PASS | `build/verification/mfc-merge-20261024/reader-checks.log` |
| 품질 HTTP worker/서버 판정/ACK | PASS | `build/verification/mfc-merge-20261024/quality-reader-checks.log` |
| 품질 ACK 동일 본문 재시도 | PASS | `build/verification/mfc-merge-20261024/quality-reader-checks.log` |
| 저장 재전송 상태 | PASS | `build/verification/mfc-merge-20261024/upload-retry-checks.log` |
| 재시작/원문/원작업/목적지 보호 | PASS | `build/verification/mfc-merge-20261024/upload-retry-checks.log` |
| 실제 Windows 폴더 잠금 | PASS | `build/verification/mfc-merge-20261024/outbox-move-checks.log` |
| DB 최근50/현재 검사 분리/네이티브 UI | PASS | `build/verification/mfc-merge-20261024/recent50-checks.log` |
| 작업/저장 HTTP 오류 회귀 | PASS | `build/verification/mfc-merge-20261024/work-api-loopback.log` |
| PC 실제 ONNX/저장 사진·합성 SIDE Release 43 | PASS | `build/verification/pc-Release.log` |
| PC 실제 ONNX/저장 사진·합성 SIDE Debug 43 | PASS | `build/verification/pc-Debug.log` |
| MFC/Serial/PC 결과 송신 111 | PASS | `build/verification/mfc-checks.log` |
| 최신 UI/버튼/ENV 실제 이벤트/정지/검사 111 | PASS | `build/verification/ui-compatibility-results.txt` |

시험은 MemoryChannel, 저장 사진/실제 ONNX, 합성 SIDE, 숨김 네이티브 UI, 127.0.0.1 모의 HTTP, 임시 디스크 폴더만 사용했다. 품질 HTTP는 실제 worker/parser/ACK 경계를 사용했고 첫 ACK503 실패 뒤 같은 요청으로 성공할 때만 읽음 처리됨을 확인했다. 환경 UI는 실제 버튼 이벤트에서 ENV_SET·송신 전 ACK 무효·불일치 ACK 무효·일치 ACK 성공·NC OPEN 차단을 검증했다.

초기 시행에서 누락된 카메라 상태 조회 함수, 시험 링크의 파서 의존성, 구 UI의 삭제된 조회 컨트롤 ID 및 문구·빈 결과/오류 처리 방식에 의존한 시험을 발견해 보완했다. 사용자 배포 INI의 ApiEnabled=1을 과거 시험의 '항상0' 가정에 맞춰 바꾸지 않았고, 기본 배포 템플릿0/기존 배포 선택 보존으로 검증을 구분했다. 초기 컴파일 실패 로그(release-build.log)와 최종 빌드·시험 통과 로그를 구분했다.

네이티브 화면을 1280×800·1600×900에서 검사해 주요 버튼이 스크롤로 접근 가능하며 겹치지 않는지 확인했다. 화면 예시는 `docs/images/mfc-merge-20261024/`다. 모의 화면이며 실제 장비 성공 근거로 쓰지 않는다.

## 5. 기존 데이터·실행 설정 보존

기존 Debug/Release INI를 바이트 그대로 유지했다. TOP0/LEFT1/RIGHT2·기존 모델·기존 API 주소·기존 ApiEnabled=1/ApiMode=store가 적용된다. 배포 템플릿의 기본값0과 이 PC의 기존 사용자 선택1을 혼동하지 않는다. 실제 실행은 하지 않았다.

설정에 지정된 outbox 357파일/90,509,090바이트를 해시 대조해 새 후보에 복사했다. completed31·inspection-evidence35·pending0·review0·validated0이다. 이는 저장 폴더 상태 개수이며 물리 배출 성공률이 아니다. 원본 변경/재전송/DB 신규 저장은 없었다. 기존 장비 flash/EEPROM 백업 등 큰 build 이력은 원본에 유지하고 새 후보에 무분별하게 복제하지 않았다.

## 6. 남은 확인과 다음 사용

- **실물 미검증:** 이번 MFC 후보의 실제 Mega 연결·카메라 동시 수집·현재 제품/DB 전환·새 품질 API 실데이터/ACK·실제 저장 재전송. 완료한 Arduino·카메라 개별 시험을 초기화하지 않고 연결 변경 부분을 확인하면 됨.
- **기존 미해결:** 환경 부저 무음의 하드웨어 원인, S2 배출 여유·교체 S3 반복 분류, NC 실제 누름/해제/복구의 최종 반복 확인, 자동 USER_BANG 재현 근거, DEFECT+SIDE HOLD·UNKNOWN 저장 정책.
- 서버는 최신 recent50/quality 계약 제공 여부를 확인해야 함. 이번에는 운영 서버 접속·DB·Pi 배포를 실행하지 않음.
- 실행 파일은 **후보의 `mfc/x64/Release/ManufacturingHMI.exe`**. EXE만 옮기지 말고 프로젝트 구조·바로가기 사용. INI의 기존 저장 활성 상태도 유지했으므로 실제 실행 시 서버 저장 기능이 활성임.
- [간단 사용법](MFC_통합본_간단사용법_20261024.md) / [담당자 검토 초안](MFC_MERGE_REVIEW_DRAFT_20261024.md).

## 7. 실제 코드·시험·MFC 문서 변경 전체 목록

아래 목록은 기록 문서/이미지를 제외한 코드·시험·MFC 담당 문서 변경이다. 삭제 파일은 없다. 각 해시는 출처 JSON에 있다. 공통 현황/인계/결정/README/사용법/본 보고·변경기록은 별도로 갱신했다.

| 경로 | 변경 | 출처/처리 |
| --- | --- | --- |
| `integration/pc/CMakeLists.txt` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `integration/pc/include/IntegrationPipeline.h` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `integration/pc/include/UploadRecovery.h` | 추가 | 새 브랜치와 동일 |
| `integration/pc/include/UploadRetryState.h` | 추가 | 새 브랜치와 동일 |
| `integration/pc/README.md` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `integration/pc/src/IntegrationPipeline.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `integration/pc/src/UploadOutbox.cpp` | 추가 | 새 브랜치와 동일 |
| `integration/pc/tests/outbox_move_checks.cpp` | 추가 | 새 브랜치와 동일 |
| `integration/pc/tests/run_outbox_move_checks.py` | 추가 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `integration/pc/tests/run_upload_retry_checks.py` | 추가 | 새 브랜치와 동일 |
| `integration/pc/tests/upload_recovery_checks.cpp` | 추가 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `integration/pc/tests/upload_retry_state_checks.cpp` | 추가 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CApiClient.cpp` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CApiClient.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CCameraStatusProbe.h` | 추가 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CInspectionReader.cpp` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CInspectionReader.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CQualityParser.cpp` | 추가 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CQualityParser.h` | 추가 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CQualityReader.cpp` | 추가 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CQualityReader.h` | 추가 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CRecentInspectionReader.cpp` | 추가 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Communication/CRecentInspectionReader.h` | 추가 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Core/CDataManager.h` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/Core/CQualityMonitor.cpp` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Core/CQualityMonitor.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Core/CVisionIntegration.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/Core/CVisionIntegration.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/CAdvancedMcuDlg.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/Dialogs/CAdvancedMcuDlg.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/CCameraPreviewDlg.cpp` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/CCameraPreviewDlg.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/CConfigDlg.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/Dialogs/CConfigDlg.h` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/Dialogs/CManualDlg.cpp` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/CManualDlg.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/CMonitoringDlg.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/Dialogs/CMonitoringDlg.h` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/Dialogs/COperatorWidgets.cpp` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/CQualityAlertDlg.cpp` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/CQualityAlertDlg.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Dialogs/HmiTheme.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/Dialogs/HmiTheme.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/EnvironmentMonitoring/CEnvironmentDlg.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/EnvironmentMonitoring/CEnvironmentDlg.h` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/ManufacturingHMI.rc` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/ManufacturingHMI.vcxproj` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/ManufacturingHMI.vcxproj.filters` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/ManufacturingHMIDlg.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/ManufacturingHMI/ManufacturingHMIDlg.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/MfcUiIntegrationChecks.vcxproj` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Models/ApiInspection.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/Models/QualityStatus.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI/resource.h` | 수정 | 새 브랜치와 동일 |
| `mfc/ManufacturingHMI.sln` | 수정 | 새 브랜치와 동일 |
| `mfc/README.md` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/RECENT50_CLIENT_20261023.md` | 추가 | 새 브랜치와 동일 |
| `mfc/tests/recent50_checks.cpp` | 추가 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `mfc/tests/run_recent50_checks.py` | 추가 | 새 브랜치와 동일 |
| `mfc/UI_API_MERGE_20261023.md` | 추가 | 새 브랜치와 동일 |
| `mfc/UI_STORAGE_FOLLOWUP_20261023.md` | 추가 | 새 브랜치와 동일 |
| `tests/integration/inspection_reader_check.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `tests/integration/mfc_ui_integration_check.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `tests/integration/operator_sequence_check.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `tests/integration/quality_reader_merge_check.cpp` | 추가 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `tests/integration/run_quality_reader_merge_checks.py` | 추가 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `tests/integration/startup_configuration_check.cpp` | 수정 | 기존 기능 보존을 위한 결합 / 이번 시험·기록 |
| `vision/runtime/automatic/http_result_client.cpp` | 수정 | 새 브랜치와 동일 |
| `vision/runtime/automatic/outbox.cpp` | 수정 | 새 브랜치와 동일 |
