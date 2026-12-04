# 최신 MFC·PC 검사 연결 충돌 수정 — 2026-10-22

사용자 승인: “그럼 그렇게 해서 수정한 다음에 걍 양승희 브랜치에 푸시까지 해버려”. 대상은 feature/mfc이며 main 병합·다른 feature 게시·실제 장비/서버 실행은 범위 밖이다. 417589f를 기준으로 양승희 화면/관리 기능과 기존 PC 검사·Serial 연결부를 결합했다.

## 수정 결과

- 실제 검사 PASS와 화면의 검사 ID·사진·판정·실행 상태가 일치한다. 이전의 ‘검사 함수 미연결/검사 대기’ 덮어쓰기를 막았다.
- PC 연결이 활성화되면 PC 검사 작업자만 실행한다. 기본 callback 작업자는 같은 요청을 실행하거나 현재 상태를 덮어쓰지 않는다. 기본 MFC callback 기능은 유지한다.
- currentInspection을 현재 회차 표시의 기준으로 사용한다. 기존 liveVision은 같은 스냅샷을 가리키는 호환 필드다. DB 과거 조회 apiInspection은 별개다.
- UNKNOWN/HOLD는 품질 불확실로 유지한다. UNKNOWN/PASS 등 모순된 반환, 실행 오류, 기한 초과는 계속 ERROR/FAULT로 제한한다. UNKNOWN 측면을 NOT_REQUIRED로 만들지 않는다.
- MCP TOP 이후에는 최종 판정을 비워 두고 SIDE를 기다린다. SIDE 후 같은 검사 ID의3장 이미지·판정/핀 결과가 표시된다. HOLD/DEFECT 혼합 처분은 임의 결정하지 않는다.
- 기존 STOP 우선 송신·취소·늦은 결과 차단을 유지했다. 재연결로 STOP 잠금을 풀지 않는다. 통합 기한은 기존25초이고 callback 기본5초와 중복 적용하지 않는다. 초과 시 INSPECT_ERROR를 한 번 요청하고 자동 재검사하지 않는다.

## 양승희 기존 파일별 변경

| 파일 (mfc/ManufacturingHMI 기준) | 변경 이유/범위 |
| --- | --- |
| Communication/CSerialManager.cpp/.h | 기존 통합의 요청 문맥 ArmInspection과 형식 제한 SendInspectionResult를 추가. 일반 SendLine의 STATUS/HELP/STOP 제한과 우선 STOP은 유지 |
| Core/CDataManager.h | currentInspection·작업 관리 유지, 검사 소유권과 호환 결과/저장 표시 필드 결합 |
| Core/CDataManager.cpp | INSPECT 로그가 실제 연결 모드와 모순되지 않도록 문구1곳 보완 |
| Core/CInspectionWorker.cpp | TOP UNKNOWN/HOLD만 품질 불확실로 허용. 잘못된 UNKNOWN/PASS 및 오류 차단은 유지 |
| Dialogs/CConfigDlg.cpp/.h | 최신 설정/관리 창 유지, 조건부 PC 어댑터 생성·Pump·취소 연결. 수신 전용/PC 검사 연결 안내를 구분 |
| Dialogs/CMonitoringDlg.cpp | 최신 currentInspection 표시 유지. 통합 모드에서만 별도 저장 상태 표시 |
| ManufacturingHMIDlg.cpp/.h | PumpInspection으로 실행 주체를 선택. PC 활성 중 callback 중복 등록/실행·스냅샷 덮어쓰기를 차단 |
| ManufacturingHMI.vcxproj | EnablePcIntegration=true일 때만 PC 연결 소스/props 포함. 기본 빌드는 기존 구조 유지 |

## 추가 파일과 재사용 코드

- Core/CVisionIntegration.cpp/.h: 기존 AsyncWorker·요청 gate·typed Serial·선택 HTTP 연결부. 최신 currentInspection으로 pending/완료/오류/취소를 전달하고25초 기한·회차 변경을 처리한다. 테스트용 시계 주입은 기본 실행 시 GetTickCount64를 그대로 쓴다.
- integration/pc: 라이브러리·설정 예시·빌드/검증 도구·CMake·MFC props·출처 목록. 서버 구현이나 MCU 펌웨어를 포함하지 않는다.
- vision/top_yolo/opencv_memory_api: 기존 메모리 검사 런타임19파일. SOURCES.json의 출처·해시와 대조한다. 그중 YOLO는 앞서 사용자가 승인한 확정 신뢰도 후보 선별 qualified-v2이며 이번에 새 검사 알고리즘을 만들지 않았다.
- integration/pc/assets/top_yolo_46fd595.onnx: 이미 검증한 추론 파일을 고정했다. SHA-256 df02da395c9999cc0e1a981318ed96474059c93885712da283b8c6b9336f62a0. 기존 vision/top_yolo/best.pt·best.onnx는 변경하지 않는다. .gitignore에는 이 파일 하나만 예외와 local.ini 제외를 추가했다.
- tests/integration/mfc_ui_integration_check.cpp·run_pc_mfc_checks.ps1 및 MfcUiIntegrationChecks.vcxproj: 실제 컨트롤 값을 읽는 숨김 네이티브 MFC 회귀. 기존 프로젝트/리소스를 재사용하며 정상 솔루션에 새 화면/메뉴를 추가하지 않는다.
- integration/pc/tests/mfc_pipeline_checks.cpp: 최신 Start(base) 서명 사용. 선택 HTTP 검증은 응답 회차를 다시 대조하지만 이번에는 운영 서버를 호출하지 않는다.

## 검증 기준과 한계

최종 빌드/검증 결과는 아래 표에 기록한다. 소스 작성과 장비 실측을 구분한다.

| 검증 | 결과 |
| --- | --- |
| 통합 MFC x64 Debug/Release | 모두 빌드 통과, 경고0·오류0 |
| 일반 MFC Release (통합 비활성) | 빌드 통과, 경고0·오류0 |
| PC 비전/계약 회귀 | Debug/Release 각각43개 통과 |
| 메모리 MFC·통신·검사 연결 | 111개 통과(기반94개 포함) |
| 숨김 MFC 화면·소유권·오류·STOP | 호환성37개 통과, 실패0 |

94개는111개와 숨김 시험에 포함된 기반 검증이므로 합산하지 않는다. 담당자가 별도로 보고한105/32/758개를 이번 독립 검증 수로 쓰지 않는다. 저장사진에는 실제 ONNX를 실행했고 SIDE는 의도적으로 근거가 부족한 합성 사진이다. 이를 실제 핀 누락 정확도·전체 AUTO 성공으로 기록하지 않는다. 기한 시험은 주입 시계를 사용했다.

실제 COM·카메라·모터/서보·펌웨어 업로드·운영 API/DB·Pi 배포는 미실행이다. 실제 외부 SESSION/HOME/START/PING 운전 준비·분류·물리 정지·배출 확인·작업/레시피/알림 API 연결은 후속이다. 기본 Enabled=0/ApiEnabled=0이고 사용자 조작 없이 장비를 구동하지 않는다. 실제 송신 대기열 등록을 MCU 접수·물리 처리·DB 저장으로 표시하지 않는다.

재검증 명령은 integration/pc/README.md를 따른다. 검증 로그·INI·원본 사진·산출물은 build/verification 등 Git 제외 위치에만 남긴다. 원래 팀/INT-01/02/이전 PC 통합 폴더와 미커밋 코드는 보존하고, 기존 feature/mfc를 사용하는 별도 작업 폴더에서 수정했다. 새 작업 브랜치 생성·강제 푸시·PR·main 병합은 하지 않는다.
