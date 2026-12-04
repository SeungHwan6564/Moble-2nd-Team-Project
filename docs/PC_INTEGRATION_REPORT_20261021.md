# PC 비전·서버 전체 통합 검토 및 실행 결과

갱신: 2026-10-21 18:06 KST. **로컬 코드 연결·빌드·장비 없는 검증 및 운영 기존 자료의 읽기 전용 조회 결과다. 실제 Mega를 연결하거나 컨베이어를 구동한 전체 시연 성공이 아니다.**

후속 INT-03(2026-10-21 22:24 KST): [실제 카메라 시험 기록](INT03_CAMERA_TEST_RESULTS_20261021.md)을 최신 기준으로 확인한다. 사용자 승인으로 단일사진 시험 실행기와 확정60% 후보 선별을 추가했다. 따라서 아래 최초17:59의 ‘담당 비전 원문 전부 동일’은 당시 이력이며, 현재는 가져온 yolo_top_inspector.cpp 한 파일의 whole_product 판정이 승인 범위에서 변경됐다. 모델/전후처리/수치는 유지하고 판정기준 버전을 qualified-v2로 구분했다. 원격feature와 기존팀/INT-01·02 폴더는 변경하지 않았다.

최신 재확인: 사용자가 우지훈 PC에서 터널 점검을 수행한 후 API health·DB health(CONNECTED)·기존 회차1·MFC용 조회·Pi Flask 연결/상세 6항목이 모두 HTTP 200이다. 기존 회차1은 SIMULATOR 자료이며 DB health의 schema_verified/ready_for_inspections는 false다. 운영 신규 저장과 실제 검사/분류는 별도이며, 아래의 앞선 503은 당시 이력이다. API 사용 중 터널 창을 유지해야 한다.

이번 사용자 지시는 Arduino 실물 시험을 다른 담당자에게 맡기고 홍석민·우지훈·김승환 최신 구현을 우선 연결하는 것이다. MFC는 필요한 최소 접점만 추가했으며 사용자 승인 없이 Git 게시·운영 배포·운영 DB 쓰기를 하지 않았다.

## A. 현재 전체 시스템 통합 상태

| 구간 | 상태 | 실제 근거와 남은 범위 |
| --- | --- | --- |
| TOP 촬영 프레임 → YOLO | 코드 연결 완료 / 실물 미검증 | 기존 CameraFrames·YoloTopInspector 재사용. 새 ONNX를 저장된 사진으로 실제 추론했음. 실제 카메라 번호·시야·새 프레임 수집은 미시험 |
| SIDE 촬영 → 좌우 OpenCV | 코드 연결 완료 / 실물 미검증 | MCU SIDE 요청 후 기존 핀 검사 호출. 합성 무특징 영상의 HOLD를 확인했음. 실제 핀 정상/누락 성능과 좌우 배치는 별도 |
| MCU INSPECT → MFC → 비전 | 코드 연결 완료 / 실물 미검증 | MFC의 기존 수신 문맥에서 TOP/SIDE를 분리. 실제 모델·모의 Serial로 연결 검증 |
| MFC → MCU 결과 명령 | 부분 연결 | TOP_RESULT/SIDE_RESULT/INSPECT_ERROR 생성·검증·단일 송신·STOP 취소 모의 시험. 실제 USB, SESSION 바인딩·HOME/START/LIVE PING은 후속 |
| Mega → 정상/불량 실제 분류 | 부분 연결 | 기존 INT-02 시험 담당자 작업 유지. S1 센서 충돌·정상2종·보조 분류 실물 결과를 기다려야 함 |
| 검사 결과 → API → MySQL | 연결 및 검증 완료 | 별도 로컬 MySQL/API에 실제 C++ 결과·PNG 저장, 같은 요청 재전송 및 회차/이미지 검증. 운영 Pi 쓰기는 미실행 |
| MySQL/API → Flask·MFC 조회 | 연결 및 검증 완료 | 별도 로컬 시험에서 같은 저장 회차를 Flask 원본과 기존 MFC HTTP reader로 조회·이미지 대조. 실제 Pi 경로는 아래 별도 상태 |
| 실제 PC API → Pi DB → Pi Flask | 기존 자료 조회 복구 확인 | 18:06 재조회: DB CONNECTED·기존 회차1·MFC용 조회·Pi Flask 연결/상세 모두 200. 앞선 503 이력 보존. 운영 신규 저장/이미지는 미시험 |
| 실제 신규 사진 → 실제 분류 → 운영 DB/웹 | 미구현 또는 차단 | Mega 사용 불가 및 실물 시험 별도 승인 필요. 현재 운영 DB 데이터 변경하지 않음 |

표의 ‘연결 및 검증 완료’는 명시한 로컬 시험 환경의 해당 구간에 한정한다. 실제 하드웨어 전체 통합 완료로 확대하면 안 된다.

## 1. 기준 브랜치와 보존

| 대상 | 고정 기준 |
| --- | --- |
| 공통 main | 5095e91be53d7e2912d2ae5dc7c1806c77229f86 |
| 홍석민 TOP·메모리/전송 | feature/yolo · 46fd5950256342554a413726f8d44ff1d4965cd7 |
| 우지훈 SIDE·촬영·API | feature/opencv · fefa284c7b5f2ea8bd394c860a30786d16a3c367 |
| 김승환 Flask·MySQL | feature/flask · 3f4ea44c18887dfe0b1c8acdf42aa5846003b175 |
| 양승희 MFC·INT-01 | feature/mfc · b9f61ba9a95352ac6ded0a5b64e919269e1a4d1d |
| 이성민·조민경 원본 | feature/arduino·feature/sorting · main 기준과 같음. 이번 변경 없음 |
| 실물 시험 전달본 | arduino_test · e05ef66. 시험 파일 전용이므로 전체 브랜치를 여기로 병합하지 않음 |
| 새 로컬 작업 | codex/integration-vision-api, main 기준 새 worktree 한 개 |

원래 팀 폴더의 23개 미커밋 파일/620줄 변경과 기존 INT-01/02 폴더의 15개 미커밋 파일은 사전 해시·인덱스·HEAD를 기록하고 보존했다. 기존 폴더에 checkout/reset/stash를 하지 않았다. fetch는 원격 추적 참조를 갱신했으며 팀원 feature를 재작성하지 않았다. 새 통합 영역은 미커밋/미푸시다.

브랜치 전체 병합 대신 담당 영역을 고정 커밋에서 원문으로 가져왔다. 문서의 오래된 ‘저장 미구현’ 표기보다 fefa284의 실제 저장 소스·검증 기록을 우선했다. 홍석민의 새 GPU 학습·모델 교체 설명, 메모리 검사/서버 전송/작업 번호 안내, 김승환의 DB 점검·API 계정·Pi UI 배포/제약 문서를 확인했다. 담당 보고와 이번 독립 실행은 구분한다.

## B. 실제 파일 반영과 변경

전체 가져온 파일 목록·기준 커밋·가져온 뒤 수정 여부는 [파일별 출처 목록](PC_INTEGRATION_SOURCES_20261021.json)에 빠짐없이 기록했다. 학습 데이터·모델·담당자가 올린 실행 패키지도 원문 보존용으로 가져왔지만, 새 배포/게시 승인을 받은 것은 아니다. 향후 stage 시 일괄 추가하면 안 된다.

### 기존 담당 파일을 실제 수정한 목록

| 파일 | 변경 전 → 변경 후 / 이유·영향 |
| --- | --- |
| mfc/ManufacturingHMI/Communication/CSerialManager.h | 조회/STOP 전용 → 현재 검사 문맥을 지정하는 ArmInspection·타입 제한 SendInspectionResult 접점 추가. 일반 SendLine의 구동/임의 문자열 차단은 유지 |
| 같은 폴더 CSerialManager.cpp | 결과 전용 대기열·문맥/값 검사, STOP 시 결과 폐기·래치, 동일 잠금 아래 결과 쓰기, MCU HALT/재부팅/상태 변경에 따른 전송 무효화 추가. OS 쓰기·MCU 접수·물리 정지는 구분 |
| mfc/ManufacturingHMI/Core/CDataManager.h | 기존 apiInspection 유지. 별도 liveVision·저장 표시/회차 추가로 PC 검사와 DB 조회를 혼동하지 않게 함 |
| mfc/ManufacturingHMI/Dialogs/CConfigDlg.h | 통합 빌드일 때만 CVisionIntegration 소유. Serial 소유자는 기존 CSerialManager 그대로 |
| 같은 폴더 CConfigDlg.cpp | 기존 초기화·PumpSerial·해제 위치에 검사 연결부를 조건부 호출. 새 화면/장비 제어 버튼 없음 |
| 같은 폴더 CMonitoringDlg.cpp | PC 검사 PNG·단계 결과와 조회 이력을 구분 표시. 이전 회차의 저장 응답이 현재 제품에 붙지 않게 구분. 수량·물리 배출 성공을 만들지 않음 |
| mfc/ManufacturingHMI/ManufacturingHMI.vcxproj | EnablePcIntegration=true/x64일 때만 추가 코드·라이브러리 속성 포함. 일반 빌드 구조 유지 |

양승희 기존 파일 변경은 위 7개다. 새로운 CVisionIntegration.h/.cpp는 연결부이며 기존 MFC 전체 구조를 대체하지 않는다. 홍석민·우지훈·김승환 담당 파일은 가져온 고정 커밋과 바이트가 같고, 알고리즘·API 계약·DB 스키마를 바꾸지 않았다. 조민경/Arduino 원본은 이번에 수정하지 않았다.

### 새 통합 코드·설정·시험 전체

- `integration/pc/CMakeLists.txt`
- `integration/pc/MfcIntegration.props`
- `integration/pc/README.md`
- `integration/pc/build.ps1`
- `integration/pc/config/mfc.example.ini`
- `integration/pc/config/yolo.yml`
- `integration/pc/include/IntegrationPipeline.h`
- `integration/pc/src/IntegrationPipeline.cpp`
- `integration/pc/tests/mfc_pipeline_checks.cpp`
- `integration/pc/tests/pipeline_checks.cpp`
- `integration/pc/tests/run_mfc_checks.cmd`
- `integration/pc/tests/run_storage_stack.py`
- `mfc/ManufacturingHMI/Core/CVisionIntegration.h`
- `mfc/ManufacturingHMI/Core/CVisionIntegration.cpp`

추가 공통 변경은 .gitignore의 로컬 설정 제외, README/PROJECT_STATUS/HANDOFF·DECISIONS·PLAN·CONTEXT·INTEGRATION_CHANGELOG의 이번 범위/결과 기록과 이 보고서/출처 목록이다. 원본 소스 변경과 문서 변경을 구분한다.

## 2. 연결 방법과 기술적 판단

### 비전 실행

홍석민 독립 자동 실행기는 DETECTED/STOPPED/CLEAR를 읽고 STOP/DONE을 보내며 MCP 측면을 바로 검사한다. 현재 Mega는 SESSION/PASSAGE/REQUEST/VIEW 기반 INSPECT와 TOP_RESULT/SIDE_RESULT를 사용한다. 따라서 독립 실행기의 공정 루프·SerialBoard를 그대로 실행하면 COM 소유·공정 순서가 충돌한다.

독립 루프는 사용하지 않고 기존 CameraFrames·YoloTopInspector·inspect_live_frame·build_submission·Outbox·HttpResultClient를 직접 연결했다. TOP MCP 단계에는 TOP만 검사하고, 같은 MCU 회차의 SIDE_LEFT_RIGHT 요청이 와야 두 측면을 검사한다. 모델은 작업자마다 한 번 로드한다. 카메라/프레임/PNG/완성 요청 본문은 객체가 소유하며 UI와는 불변 자료로 전달한다.

상부 설정은 별도 config/yolo.yml에서 최신 vision/top_yolo/best.onnx를 가리킨다. 제출물의 중첩 models/best.onnx는 구형이어서 최신 파일을 선택한 것이다. 모델 내부·전처리·임계값·핀 알고리즘은 수정하지 않았다. 모델 버전은 YOLO26n-28aeacd-20261021로 기록한다.

### STOP·오류·식별자

MCU connection/session/passage/request/view를 묶어 결과를 대조한다. 같은 요청 중복, 세션/회차 변경, STOP/FAULT/재부팅/단절, 완료 기한 초과 결과는 현재 명령으로 사용하지 않는다. 실행 실패는 INSPECT_ERROR이며 미확정 품질 HOLD와 구분한다.

STOP은 보류 중인 결과·조회를 취소하고 이후의 낡은 결과 재등록을 막는다. 결과 쓰기는 STOP 큐와 같은 잠금으로 순서를 정한다. 이미 시작한 OS 쓰기를 되돌리거나 물리 장치를 즉시 멈춘다고 보장하는 것은 아니다. 기존 쓰기 제한 시간과 단일 송신 소유자를 유지한다.

MCU passage와 DB passage_id는 다른 번호다. PC의 UUID inspection_id/request_id는 기존 제출 builder가 만들고, 저장 응답으로 DB passage_id가 확정된다. 같은 frozen multipart를 다시 보내 중복 저장을 검증했다. 원래 검사·필수 채널·UTC 시각·모델/기준 버전·원본 응답은 보존한다.

### 저장·조회

시리얼 결과 반환과 HTTP 전송은 별도 작업이다. 저장 장애가 START/RUN·재검사·재촬영을 발생시키지 않는다. 기존 outbox로 보관 후 전송하며 검증 전용·저장 성공·재시도 가능·검토 필요를 구분한다. 현재 MFC의 자동 재시도/운영 복구 UI는 완성하지 않았다. pending 원본을 보존한 상태에서 같은 ID·본문으로 후속 처리해야 한다.

원본 API/DB의 CAMERA_MODULE → RASPBERRY_PI_CAMERA_MODULE → MFC CAMERA_MODULE 변환을 그대로 사용한다. 카메라 제품은 실제 TOP 결과 1행이고 측면 NOT_REQUIRED는 실제 검사 행으로 저장하지 않는다. 이 부분의 최초 시험 가정을 수정했으며 서버/스키마를 바꾼 것이 아니다.

기존 조회 API는 DB 회차 ID를 중심으로 표시한다. 업로드 UUID와의 대응은 전송/저장 영수증에 있으며 조회 DTO에 없는 UUID를 Flask 화면이 반환한다고 주장하지 않는다. 검사 PASS·DB 저장·장치 처리·실제 배출·확인 양품 수량은 서로 다른 사실이다.

## C. 검증 결과

| 종류 | 실제 결과 | 한계 |
| --- | --- | --- |
| ASP.NET Release | 경고0·오류0 | 기존 SDK10으로 net8.0 빌드, 지정 SDK9.0.316 재현과 구분 |
| 담당 C++ 원본 Release/시험 | 메모리 계약·전송 계약 2개 CTest 통과 | 독립 프로그램의 기존 검사·전송 회귀, 실제 COM 자동 운전 아님 |
| 새 PC 연결부 Debug/Release | 빌드 통과 | OpenCV4.13/MSVC19.44 Windows x64 |
| MFC 통합 Debug/Release | 빌드 통과 | 실제 COM/운전 화면 현장 조작은 미실행 |
| API 기존 HTTP | 32개 업로드 + 기존96개 통과 | 운영 DB 쓰기 없음 |
| API 기존 MySQL 회귀 | 53개 통과 | 별도 로컬 MySQL8.2. 운영 Pi8.4 시험과 다름 |
| Flask 기존 tests_api | 65개 통과 | 임시 Python 의존성·로컬 시험, 운영 배포 변경 없음 |
| PC 요청/실제 ONNX/합성 SIDE | 기본31개, 실제 원격 검증 API 포함33개, 로컬 저장/중복 전송 포함36개 통과 | 같은 기반 시험에 옵션을 더한 결과이므로 서로 더해 독립 표본 수로 세면 안 됨 |
| MFC 기존/새 모의 연결 | 기본111개, 실제 로컬 API 저장·기존 MFC HTTP reader 포함115개 통과 | 기존94개 포함. 전부 MemoryChannel, 실제 COM 접근 없음 |
| 저장→Flask/이미지 연결 | 23개 통과 | 전용 로컬 MySQL/API, Flask 원본 test_client. 운영 Pi 새 회차 저장 아님 |
| 원격 서버 검증 전용 | 실제 C++ metadata/PNG에 saved=false·validated=true | 실제 운영 저장으로 세지 않음 |
| 운영 Pi 웹 | HTML·Flask health 및 18:06 기존 회차 상세 200 | 앞선 DB 상세503 후 사용자 API-PC 점검·재조회로 복구 확인. 새 이미지/저장 및 배포 변경 없음 |

통합 저장 시험은 직접 C++ 카메라/MCP 2회차와 MFC 모의 검사 요청의 MCP 1회차, 합계 3개 제품 회차·실제 검사 결과 7행을 저장했다. 카메라는 TOP1행, MCP 각3행이다. 같은 요청 재전송으로 추가 회차가 생기지 않았으며 MFC reader와 Flask에서 반환 ID·품종·판정·이미지를 대조했다. 시험 데이터는 로컬 전용이며 실제 제품 생산량이 아니다.

추가 검증 과정에서 원격 API가 처음 DB 조회200이었다가 후속503으로 바뀌는 것을 확인했다. 사용자는 API 서버를 다시 켰다고 알려줬다. API-PC의 SSH 터널/설정 확인을 안내한 뒤 사용자 점검 보고를 받았고 18:06에 DB 및 Pi 상세200 복구를 확인했다. 에이전트가 운영 설정을 수정하지 않았다. 최초 장애의 정확한 원인·장시간 신뢰성 및 운영 신규 저장은 별도다.

## D. 남은 문제

### 전체 시연 전에 해결해야 할 것

1. **Mega 외부 세션 준비:** 기존 matchRequest는 externalSessionBound가 필요하다. BENCH_LOCAL만으로 외부 결과는 접수되지 않는다. MFC의 SESSION/HOME/START/MODE/PING 준비 절차가 아직 연결 완료가 아니다. 유효한 문맥을 주입한 모의 시험을 실제 AUTO 성공으로 기록하면 안 된다.
2. **Arduino 실물 문제:** S1 배출 도중 센서 가드 충돌·정상2종/대표 불량/STOP 시험은 다른 담당자의 INT-02 결과를 받아야 한다. 이번에 펌웨어·핀·각도·PWM·시간을 바꾸지 않았다.
3. **실제 카메라 배치:** TOP/LEFT/RIGHT 장치 번호·방향·해상도·정지 위치·새 프레임을 확인해야 한다. 기본 장치 번호를 임의 확정하지 않았다.
4. **운영 DB 경로:** 18:06에 DB CONNECTED·기존 회차·Pi Flask 조회200 복구를 확인했다. API-PC 터널을 유지해야 한다. 운영 DB 쓰기·실제 새 촬영/이미지 공동 확인·Pi API 배포는 미실행이다.
5. **작업 번호:** MFC 작업·레시피 화면의 기존 가상 기능과 실제 work-orders API를 연결해야 한다. 현재 연결부의 작업 번호는 명시 설정이며 0이면 업로드하지 않는다. 목표 수량 종료도 실제 운영 연결 완료가 아니다.
6. **MCP 상부 불량 후 SIDE 생략:** 현재 API는 MCP 양쪽 결과가 모두 있어야 최종 저장된다. MCU가 SIDE를 생략하는 정책이면 이 계약으로는 완성 업로드를 만들 수 없다. 검사 생략을 PASS/NOT_REQUIRED로 속이지 않는다. ‘MCP는 불량이어도 SIDE 수행’이라는 시험 선택 또는 SKIPPED 계약 확장은 사용자·담당자 결정이 필요하며 임의 적용하지 않았다.
7. **Unknown/실행 오류 기록:** 기존 최종 저장 계약은 품종 미확정·실행 오류를 받지 않는다. MCU에는 HOLD/INSPECT_ERROR로 구분하고 로컬 기록을 보존하되 API에 정상 완료로 저장하지 않는다. 별도 이벤트/미완료 저장은 새 계약 검토 대상이다.
8. **혼합 판정/다중 불량:** MCU 경로 우선순위는 미정이다. API의 현재 HOLD→DEFECT→PASS 집계는 기존 구현이며 이번에 최종 공정 정책으로 확정하지 않았다. MFC 혼합 결과 표시는 PENDING으로 두고 원래 채널 결과를 보존한다.

### 이후 보완할 것

- MFC 자동 재전송·검토/저장 실패 복구 UI, 디스크 보존/정리 정책.
- Flask 실제 목록/CSV·통계/알림, 실제 검사 출처/배출 확인 표시. 없는 API를 회차 순차 조회로 대신 만들지 않는다.
- DB 회차와 MCU 이벤트/실제 배출·장비 동작 이력의 추가 연결.
- 카메라 드라이버의 종료/재연결·USB 대역폭·부하, 장시간 메모리/스택·화면 응답 실측.
- STOP 후 일시 재연결 실패 이력은 기존 미해결로 유지한다.

## E. 담당자별 전달할 작업

### 홍석민

- 기존 메모리 검사/서버 전송 원본은 수정하지 않았음. 최신 root best.onnx와 별도 통합 yolo.yml이 맞는지 확인해야 됨.
- 원래 중첩 models/best.onnx와 root의 새 모델을 구분해야 됨. 모델 버전·임계값·클래스 대응을 실제 촬영으로 확인해야 됨.
- standalone auto의 COM 제어/즉시 SIDE 순서 대신 TOP 함수만 호출하는 연결을 확인해야 됨. 측면은 Mega 요청 후 실행돼야 됨.

### 우지훈

- API·SIDE·촬영 원본을 수정하지 않았음. 검사 저장·재전송·조회 계약은 그대로 연결했음.
- API-PC 터널 점검 후 18:06 DB health·기존 조회200 복구 확인됨. 터널 유지해야 됨. 로컬53개/실제 C++ 저장 시험 통과와 운영 Pi 신규 저장 성공을 구분해야 됨.
- 실제 좌우 카메라 매핑·프레임/핀 기준을 확인해야 됨. MCP SIDE 생략·실행 오류/Unknown 기록은 API 계약 변경 필요 여부를 함께 검토해야 됨.
- 현재 목록/통계/이벤트 API 미제공 범위를 Flask 담당자와 맞춰야 됨.

### 김승환

- DB·Flask 원본을 수정하지 않았음. 최신 조회 화면·API client를 그대로 사용해 로컬 저장/이미지 연결을 확인했음.
- 운영 Pi 연결/기존 상세는 18:06에 200으로 복구 확인됨. API-PC 터널 유지 및 재발 여부 확인 필요함. 앞선 503의 최초 원인·장시간 신뢰성은 미확정임.
- 실제 새 저장 승인이 나면 반환 passage_id로 Flask 상세/이미지를 대조해야 됨. 기존 SIMULATOR 회차1과 새 실제 결과를 구분해야 됨.
- 목록/CSV·불량률/알림은 기존 미제공 API와 정책 합의 후 연결해야 됨. 직접 DB 접근으로 되돌리면 안 됨.

### 양승희

- 위 7개 기존 MFC 변경과 신규 CVisionIntegration 2파일을 검토해야 됨. 기존 API 조회는 별도로 유지했고 새 화면은 만들지 않았음.
- EnablePcIntegration 빌드·로컬 설정 파일·TOP/SIDE 요청별 작업자·Serial 결과 대기열·STOP 취소를 확인해야 됨.
- 실제 SESSION 바인딩·운전 준비/HOME/START/LIVE PING·실제 작업 번호/레시피 연결은 후속으로 구현해야 됨. 모의 통과만으로 실물 운전 가능하다고 처리하면 안 됨.
- PC 검사 이미지·API 이력·저장 상태·배출 미확인을 화면에서 계속 구분해야 됨.

### 조민경·Arduino 실물 시험 담당

- 이번 작업에서 보조/메인 펌웨어 원본·기구·교정값은 건드리지 않았음. 진행 중인 INT-02 실물 시험을 유지하면 됨.
- 현재 소스/설정/원문 로그와 S1 센서 충돌 해결·정상2종·보조 분류·STOP 결과를 전달해야 됨.
- 기존 INSPECT/결과/SESSION 규약이 바뀌면 변경 전후와 이유를 알려줘야 됨. MCU 단일 FSM과 실제 분류 경로는 계속 MCU가 결정해야 됨.

## F. 다음 실제 통합 시험 방법

1. 이 로컬 코드·보고서의 파일별 변경을 검토한다. 아직 commit/push/PR/main 병합하지 않는다.
2. API-PC 터널·DB health·기존 회차·Pi Flask 조회는 18:06에 복구 확인했다. 터널을 유지하고, 이후 운영 데이터 쓰기는 별도 승인한다.
3. MFC/비전/API의 장비 없는 시험을 실행한다. [실행 안내](../integration/pc/README.md)에 전체 명령이 있다.
4. 사용자가 카메라 시험을 시작할 때 화면으로 장치 번호·시야·촬영 방향을 확인하고 역할을 지정한다. 카메라만 쓸 때도 Mega/장비 구동은 하지 않는다.
5. Arduino 시험 담당자의 정상2종·대표 불량·STOP 결과를 받은 뒤 실제 Mega 연결을 별도 승인받는다. 그때 새 SESSION·운전 준비·현재 회차를 대조한다.
6. TOP 한 제품부터 실제 요청→새 사진→YOLO→결과 송신/MCU 접수를 확인한다. 이어 MCP SIDE 이동·좌우 검사·반환을 확인한다. MFC가 이동을 독립 결정하지 않는다.
7. 실제 분류/상자 도착을 관측하고, 저장 승인이 난 환경에서 실제 작업 번호·같은 검사 UUID·DB 회차·MFC/Flask·이미지를 비교한다.
8. STOP·FAULT·단절·지연·이전 회차·재연결을 시험하고 새 시작이 자동으로 일어나지 않는지 확인한다. 저장 실패가 제품 재실행을 일으키면 안 된다.

이번 결과를 GitHub에 게시하거나 팀원에게 메시지를 보내지는 않았다. 필요한 요청은 이 보고서의 담당자 절을 전달하면 된다.


## 최종 보존·검증 확인 — 2026-10-21 18:04 KST

최종 코드로 MFC115개·직접 PC 저장36개·저장/Flask/이미지23개를 다시 확인했다. 원래 팀23파일·기존INT01/02의15파일·HEAD·활성브랜치·인덱스가 사전 상태와 같았고, 세 담당자의 가져온 원문도 전부 일치했다. 최신 원격 재조회에서도 기준 main/feature/arduino_test 커밋은 같았다. 문서 링크 확인과 diff 공백 검사를 통과했다. 소스별 추가/삭제 줄 수는 출처 JSON에 포함했다.
