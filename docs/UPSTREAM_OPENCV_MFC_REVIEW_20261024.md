# 우지훈 최신 브랜치·MFC 결합 검토 — 2026-10-24

## 결론과 이번 범위

최신 UI·최근 DB50건·품질 API·사진 표시·저장 복원 기능은 결합할 수 있다. 다만 새 폴더 전체로 현재 통합본을 대체하면 기존 운전자 절차와 환경/NC 연결을 잃을 수 있다. **현재 실사용 통합 제어를 기준으로 새 UI와 기능을 연결하는 방식**이 필요하다.

이번에는 GitHub 원격 파일·실제 패치와 현재 로컬 소스만 읽었다. pull/fetch/checkout/merge, 원격 소스의 로컬 제품 폴더 복사, 코드·INI 변경, 빌드·시험 실행, 카메라/COM/서버/DB/Pi 조작을 하지 않았다. 이 검토 문서와 현황 기록만 로컬에 남겼다. 핵심 제품 코드·사용자 INI·펌웨어23파일의 기록 전후 SHA256이 동일했고 기존 게시 checkout의 HEAD/dirty 상태도 동일했다. 종료 시 원격 main/feature/opencv/feature/mfc/feature/flask HEAD를 다시 조회해 위 검토 대상이 유지됨을 확인했다.

## 고정 비교 기준

| 대상 | 기준 |
| --- | --- |
| 팀 저장소 | smlee11-hash/Moble-2nd-Team-Project |
| 원격 main | dd454dc0676ff098db5fd238aabba20f71fb2631 |
| 우지훈 feature/opencv | ad11797349af51f372f5e67d8c83930572d7ef68 |
| 최신 커밋 시각 | 2026-10-24 20:27:57 KST |
| 현재 보존할 로컬 | 이 문서가 있는 저장소 루트의 최종 MFC·환경/NC 통합 후보 |
| 비교 방법 | 고정 SHA의 GitHub compare·commit files[].patch·파일 본문, main Git 객체와 로컬 소스의 줄바꿈 정규화 비교 |

원격 main 대비 실제 변경168파일: 문서/공통시험10, PC통합19, MFC49, API37, Flask30, Pi이전12, 비전11. 추가57·수정111·삭제0이다. 커밋 ahead 수와 실제 변경 기능 수를 혼동하지 않는다.

현재 로컬 MFC는 main의 비교 소스76개 중13개가 달라져 있다. 전부 환경·NC 및 관련 명령/표시 연결이며 신규·누락 소스는0개다. 새 원격 MFC 변경과 동시에 겹치는 파일은 다음5개다. 이는 변경 영역이 겹친다는 뜻이며 반드시 텍스트 충돌5건이 발생한다는 뜻은 아니다.

- Core/CDataManager.h
- Dialogs/CAdvancedMcuDlg.cpp
- Dialogs/CConfigDlg.cpp
- EnvironmentMonitoring/CEnvironmentDlg.cpp
- EnvironmentMonitoring/CEnvironmentDlg.h

원격이 수정하지 않은 CSerialManager·CMegaBenchProtocol·CCommandManager·COperatorSequence·CDataManager.cpp·MachineStatus.h도 현재 로컬의 환경/NC 확장을 보존해야 한다. 원격의 Arduino 파일은 과거 공통 기준이므로 현재 펌웨어·우157°·환경/NC 소스로 대체하면 안 된다.

## 새로 보존할 UI·기능

| 영역 | 실제 구현과 결합 단위 |
| --- | --- |
| 운전 UI | 4:3 검사사진·공정 단계·색상/간격, 단일/3분할 실시간 미리보기. 입력 ID와 실제 상세 이동·각도 확인 유지 |
| 시작 차단 안내 | 현재 차단 이유를 과거 준비 완료 안내보다 우선하고 구체 사유 표시. 기존 개선 요청과 일치 |
| 최근 DB50건 | CRecentInspectionReader + Main 조회 조정 + CMonitoringDlg + CDataManager 필드. 5초·비중첩·과거 선택/직접 회차/최신 복귀 |
| 사진 조회 | CInspectionReader의 같은 서버·같은 회차 검증된 사진 유지, 새 사진 전체 디코딩 후 교체, 늦은 응답/다른 회차 분리 |
| 품질 API | CQualityParser/Reader + QualityStatus/Monitor + QualityAlertDlg + Main + CApiClient + 프로젝트 등록을 같은 버전으로 결합. 서버 집계·확인 응답이 권위 |
| 저장 복원 | UploadOutbox/UploadRecovery/UploadRetryState + CVisionIntegration + CMake를 함께 결합. UUID·multipart·사진·작업 귀속 보존 |
| 촬영·전송 | 실촬영1600×1200 MJPEG30 요청 → 기존640×480 검사 → 고해상도 원본에 표시 좌표 대응 → 4:3 PNG. 새 이미지 API/DB 컬럼 없음 |
| 서버 | 최근 실제50건·검색기간 CSV·최종 판정 정책·연관 조회/집계 |
| Flask | 사진 확대·이력 복귀·기간CSV·날짜별 비교 유지. 가상 알림 제거판 |
| Pi | API/Flask 공통 소스로 ARM64 배포본과 설치·복귀 자료를 만드는 별도 도구. 실제 Pi 설치 완료 아님 |

## 그대로 반영하면 안 되는 지점

### 1. 일반 운전 절차의 UI 진입점 제거

원격 CConfigDlg::Build의2491~2494(운전 준비/다음 검사/오류 복구/상세 MCU)와 CMonitoringDlg::Build의2180~2182 생성이 삭제됐다. 핸들러·활성화 코드는 일부 남지만 리소스에 대체 버튼이 없다. Main의 WM_APP+46 → OnOperatorAction 메시지맵도 빠졌다.

새 compact 수동 패널은 상세 창을 여는 경로다. 일반3절차의 대체가 아니며 WAIT_CLEAR의 다음 회차 준비 등에서 기존 사용 흐름을 잃을 수 있다.

**결합 방향:** 최신 배치를 유지하면서 일반3절차와 명시적인 상세 MCU/작업창 접근을 제공한다. 기존 CCommandManager/COperatorSequence에 연결하고 SESSION/HOME/LIVE/VERIFYEMPTY/RESUME/CLEAR를 새로 해석하지 않는다. 버튼을 누른 것과 MCU 완료를 구분하며 자동 START를 추가하지 않는다.

### 2. 환경 설정은 전송 대기만 만들고 송신 연결이 없음

원격 CEnvironmentDlg.cpp149~170의 OnApplyPreview는 environmentPendingCommand만 대입한다. 원격 CConfigDlg::PumpSerial에는 실제 송신·ACK·타임아웃 처리 추가가 없고, 원격 CSerialManager도 ENV_SET을 허용하지 않는다. 정적 연결상 전송 대기에 남는다.

**결합 방향:** 새 화면에 현재 로컬의 OnApplyMcu → ApplyEnvironmentThresholds → 실제 Written → 일치 ACK 흐름을 연결한다. NC·최신 상태·IDLE/BENCH·회차0·출력 종료 제한, STOP/단절/세대 변경 취소, 시간초과와 불확실 표시를 유지한다. PC 참고 기준 저장과 MCU 실제 적용을 구분한다.

### 3. 새 DB 목록 모드가 현재 실검사 표시를 가림

원격 Main::PrepareRecentConnection에서 recentMode=true를 설정한다. CMonitoringDlg.cpp313~325는 local = !recentMode && !browsingHistory && current.hasContext로 현재 실검사 표시를 선택한다. 목록 연결 후에는 실검사 문맥이 있어도 local=false가 된다. 동일 파일의 로컬 저장·작업 귀속 표시도 그 분기에 종속된다.

**결합 방향:** 현재 검사와 DB 이력 보기를 별도 상태로 구분한다. 실제 검사 중에는 현재 요청의 사진·판정·저장 상태를 표시하고, 명시적 과거 선택에는 과거 조회임을 표시한다. 서버 목록 연결 여부만으로 표시 소유권을 넘기지 않는다. 조회가 실제 검사/장비 명령을 발생시키면 안 된다.

### 4. NC 지원이 없는 과거 헤더·표시로 되돌아갈 위험

원격 Advanced MCU는 v0.3 ESTOP 보고 없음 문구이며 환경/NC guard 필드는 현재 로컬에만 있다. 원격 CDataManager.h에 새 목록/outbox 필드를 넣으면서 기존 선언을 덮으면 현재 구현과 맞지 않는다.

**결합 방향:** 현재 D26 OPEN/CLOSED·래치·만료 표시와 EstopBlockedReason, 명시 VERIFYEMPTY/성공 RESUME/CLEAR 제한을 유지한 뒤 새 데이터 필드를 추가한다. 재연결·버튼 해제만으로 자동 복구/HOME/LIVE/START하지 않는다.

### 5. 게시된 운전 절차 시험과 새 품질 모델의 선언이 다름

원격 tests/integration/operator_sequence_check.cpp122~133은 QualitySource, summary.source/types, Publish/SetSourceConnection/Acknowledge/Expire를 호출한다. 새 CQualityMonitor.h·QualityStatus.h에서는 해당 타입·멤버가 제거됐다.

게시된 파일 그대로의 선언/호출 불일치를 확인했다. 이번에 컴파일을 실행한 결과는 아니다. 문서의 과거 운전순서173통과를 현재 게시 소스의 독립 통과로 인용하지 않는다.

**결합 방향:** 품질 시험 부분을 새 서버 권위 모델에 맞추되 기존 운전 준비·HOME·STOP·복구 시험을 보존한다. 최신 UI 시험만 통과했다고 제어 회귀를 생략하지 않는다.

## 정책·운영 경계

- 새 서버/PC는 DEFECT → HOLD → PASS, bundle-defect-first-v1을 사용한다. 현재 로컬은 라벨 DEFECT+SIDE HOLD 집계 보류이며 일반 API 집계도 HOLD 우선이다. 문서에는 다른 작업에서 사용자 확정이라고 적혀 있지만, 이번 읽기 요청만으로 현재 로컬 정책을 변경하지 않는다. 최종 결합 기준과 버전을 확인할 항목이다.
- 라벨·핀 모두 확정 DEFECT일 때 모든 원인 기록, SIDE 필수, 라벨 경로 고정은 유지된다. SIDE HOLD를 핀 DEFECT로 바꾸는 정책은 아니다.
- 새 혼합 회차의 최종 불량 수량과 유형별 유효 분모는 다를 수 있다. 필수 채널 HOLD는 유형별 품질 분모에서 제외하므로 화면 분모를 대조해야 한다.
- UNKNOWN 업로드는 지원 두 품종만 허용하는 계약 때문에 여전히 제한된다. 새 품질 정책이 이 제한까지 해결한 것으로 표시하지 않는다.
- 자동 재전송은 현재 서버 주소/모드가 최초 기록과 같아야 한다. 이전 방식의 pending은 새 주소/모드를 추측하지 않고 review로 보존한다. Pi 주소 전환 전에 pending·review·완료·미확정 자료를 구분해야 한다. 기존 운영 outbox를 승인 없이 재전송하지 않는다.
- 새 camera_frames는1600×1200/설정FPS 불일치를 오류로 처리하며640×480으로 조용히 복귀하지 않는다. 알고리즘 코드는 유지했어도 촬영/축소 입력은 바뀌므로 기존 실카메라 성공을 새 모드의 성공으로 대신하지 않는다.
- feature/flask cdf890c와 새 원격의 Flask는15파일 차이(수정10·삭제3·추가2),112파일 동일이다. 가상 알림 제거판에 이전 브랜치를 통째로 덮으면 제거 기능이 살아날 수 있다.
- Pi 도구는 실제 설치·운영 DB 연결·사진 이전·재부팅 검증 전이다. DB 계정 예시·시작 시 품질 평가·Docker DB 준비 순서는 이전 단계에서 별도 확인한다. 지금 실행하지 않는다.

## 실제 반영 승인 후 결합 순서

1. 현재 소스·사용자 INI·모델 선택·outbox·펌웨어를 보존한 후보를 준비한다. 새 Git 브랜치나 원본 덮어쓰기를 자동 진행하지 않는다.
2. 현재 MFC 제어/환경/NC를 기준으로 새 필드와 UI·리소스를 반영한다. 일반3절차·상세8명령·작업창 접근을 확보한다.
3. 최근50·사진 조회·서버 품질 연결은 각 의존 파일과 프로젝트 등록을 한 묶음으로 맞춘다. 현재 실검사/DB 이력 표시 소유권을 먼저 해결한다.
4. 저장 복원·서버 CSV/최근 목록·확정한 집계 버전을 맞추고, 기존 원문·영수증·검사 기준을 재작성하지 않는다.
5. 고해상도 수집/전송은 별도 연결 단위로 반영해 기존 검사 코드·MCU 요청 문맥을 유지한다. 모델 전환과 동시에 변경하지 않는다.
6. 게시 시험의 품질 선언 불일치를 고친 뒤 Debug/Release·기존 제어·환경/NC·혼합·저장·신규 조회/품질을 장비 없이 검증한다.
7. 사용자 화면 확인과 새 촬영 모드의 실제 동작은 별도 단계로 진행한다. 이미 끝낸 Arduino·카메라 개별 시험을 처음부터 재요구하지 않는다.

## 필수 회귀 항목 — 이번 미실행

- SESSION/HOME/START/PING·STOP 우선·늦은 결과 폐기·단절/재부팅·VERIFYEMPTY/RESUME/CLEAR 순서·일반3절차·상세8명령.
- NC OPEN/래치/만료 시 명령 차단, 환경 일치 ACK·거부/시간초과/STOP/단절 시 다음 명령 없음.
- 카메라→MCP→카메라→MCP의 자동 품종·회차별 검사·작업 고정, 라벨 SIDE 필수.
- 현재 검사와 DB50건 동시 갱신, 과거 선택/최신 복귀/다른 서버·다른 회차 사진 혼입 방지.
- 품질 요약/팝업/서버 ACK·동일 UUID 재시도·시간초과/오래된 자료 표시.
- pending 재시작/같은 원문·중복/409 review/validate 분리/주소 변경 보류와 장비 명령 미발생.
- 새640검사/1600원본·표시/전송 바이트·5MiB 상한·카메라 실패/신선도·세 장치 단일 소유.
- 1280×800·1600×900·1920×1080 레이아웃과 숫자 입력·포커스·수동 이동 확인.

## 근거

- [고정 커밋 전체 변경](https://github.com/smlee11-hash/Moble-2nd-Team-Project/compare/dd454dc0676ff098db5fd238aabba20f71fb2631...ad11797349af51f372f5e67d8c83930572d7ef68)
- [최신 전체 보고](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/ad11797349af51f372f5e67d8c83930572d7ef68/docs/UPDATE_20261024.md)
- [일반 버튼 제거·재전송 연결 기록](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/ad11797349af51f372f5e67d8c83930572d7ef68/mfc/UI_STORAGE_FOLLOWUP_20261023.md)
- [현재 실검사 표시 분기](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/ad11797349af51f372f5e67d8c83930572d7ef68/mfc/ManufacturingHMI/Dialogs/CMonitoringDlg.cpp#L313)
- [환경 대기 값 설정](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/ad11797349af51f372f5e67d8c83930572d7ef68/mfc/ManufacturingHMI/EnvironmentMonitoring/CEnvironmentDlg.cpp#L149)
- [과거 품질 API를 호출하는 운전 시험](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/ad11797349af51f372f5e67d8c83930572d7ef68/tests/integration/operator_sequence_check.cpp#L122)
- [새 품질 모델 선언](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/ad11797349af51f372f5e67d8c83930572d7ef68/mfc/ManufacturingHMI/Core/CQualityMonitor.h)
- 현재 로컬 환경/NC 실제 적용은 ENVIRONMENT_ESTOP_DEPLOYMENT_20261023.md·PROJECT_STATUS.md의 최신 사용자 실물 기록을 따른다.
