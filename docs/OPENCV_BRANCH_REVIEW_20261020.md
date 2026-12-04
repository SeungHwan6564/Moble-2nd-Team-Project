# 우지훈 feature/opencv 검토 — 2026-10-20

- 검토 시각: 2026-10-20 19:17 KST.
- 고정 제출물: feature/opencv=1e573e90777b12242f99ceadae1b3880e7e5476e.
- 비교 main: 61b30747958e9eac3b9ac8df7f9ce84e2ea1100d. 공통 조상00df477.
- 이전 상세 검토 a86aff1693563e3e6d9ff78ba2704a733d03a02e 이후 새 커밋은1개이며 README5개만 변경됐다. 로컬 새 TOP 결과 헤더/어댑터가 공유됐다고 해석하지 않는다.
- 이번은 읽기 전용 검토다. 팀 소스·설정·작업 트리·원격 브랜치를 바꾸거나 PR/병합/장비 실행을 하지 않았다. 검증 산출물은 개인 tmp/opencv_review_20261020에만 둔다.

## 1. 현재 공유된 기능

| 영역 | 코드에서 확인 | 남은 연결 |
| --- | --- | --- |
| SIDE OpenCV | C++ 좌8/우8 핀 검사, 기울기/위치 탐색·누락 번호·표시 이미지·원본/CSV/메타데이터 저장. 640×480 조건과 증거 부족 보류가 있음 | 센서 요청으로 좌우 실행·동일 회차 반환·MFC 호출 |
| TOP 촬영 | Space 수동 촬영, 새 BGR 프레임 복사·고유 폴더 저장·콜백 전달, 실패/중복/이전 사진 재사용 방지 | 실제 YOLO 호출과 구조화 결과 반환 |
| API 형식 검증 | 단일 측면 및 v2 3채널 요청 검증, 실행 오류와 품질 판정 구분, 공통 코드/검사 기준·시각·핀 범위 확인 | 실제 저장·중복 방지·재전송 |
| MySQL 조회 | DB 상태, 특정/최신 회차 및 카메라별 검사/불량 상세 조회 코드 | 새 검사 데이터를 적재하는 경로 |
| MFC 조회/이미지 | TOP/LEFT/RIGHT 묶음 JSON·이미지 URL/다운로드·명시적 DEMO 응답 | 실제 검사 사진 업로드·실제 DB 결과의 화면 표시 종합 확인 |

현재 동작은 수동 검사/파일 보관 및 기존 DB 조회 단계다. 검사 PC→결과 취합→API 저장→MFC/Flask 조회의 전체 흐름은 아직 연결되지 않았다. API의 validate 성공은 형식 검증이고 saved=false다. DB latest 조회 결과를 현재 MCU 검사 응답으로 사용해서는 안 된다.

## 2. 이전 요청 반영 상태

| 이전 요청 | 판단 | 근거 |
| --- | --- | --- |
| TOP 실제 모델 호출 또는 미연결 명시 | 부분 반영 | 미연결을 정확히 명시했다. 현재 TopImageHandler는 void이며 시험 콜백만 출력한다. 실제 추론/판정 반환은 없음 |
| 카메라 번호·촬영 조건 공통 설정 | 부분 반영 | camera_config.ini에 좌/우/TOP 장치번호, TOP 해상도·백엔드가 있다. SIDE는640×480 고정이며 실제 번호 대조와 YOLO 독립 데모 설정 통합은 남음 |
| 검사 결과·역할·시각·불량·이미지 정보 | 부분 반영 | TopCapture·LiveInspection·API DTO에 정보가 있으나 공통 제품/MCU 회차 연결·API 요청 변환이 없음 |
| API 검증/조회 요청·응답 예제 제공 | 반영 | examples/inspection.http·bundle.http·mfc.http, README·DEMO API가 있음 |
| 저장 전 saved=false 유지 | 반영 | identity/단일·묶음 검증이 실제 저장을 주장하지 않음 |
| 저장·이미지 전달·재전송 미연결 목록 | 반영 | 최신 README에서 구현 전/후속을 구분함. 기능 구현 완료라는 의미는 아님 |
| 실행 오류/품질 HOLD 구분 | 반영 | bundle에서 ERROR→execution_status=FAULT/final=null, 미완료는PENDING |

새 TopInspectionResult/top-result-v1 헤더는 담당자가 로컬 준비를 보고했지만 이 커밋 트리에는 없다. 다음 연결 담당자가 사용할 수 있는 제출물은 현재 원격 파일을 기준으로 판단한다.

## 3. 10월20일 진행 보고의 근거 범위

최신 README는 다음을 담당자/사용자 시험 결과로 보고한다.

- PC API→SSH 터널→Pi MySQL 인증·SELECT 1과 passages/1·MFC 특정/최신 회차 조회 성공.
- 회차1은 시뮬레이터 기록: MCP3008, LEFT 핀3·6 누락. 실제 생산 검사 기록은 아님.
- 해당 기록의 이미지 경로는NULL. 실제 검출 사진 조회 성공으로 확대하지 않음.
- MFC health·DEMO 연결 확인. 실제 DB 결과/검출 사진 화면의 최종 검증은 별도.
- Pi Flask→PC API 연결 시험 준비. 실제 웹 표시·API Pi 배포·서비스 등록은 미완료.

이번 검토에서 Pi·MySQL·MFC·Flask를 직접 실행하거나 개인 자격증명을 열지 않았다. 위 현장 결과는 README의 보고이며 이번 독립 실행 결과와 구분한다. 이전 통합 검토 문서의 DB 미접속/Flask 직접DB 문구는 당시 기록이므로 최신 진행 보고와 대조한다.

## 4. 독립 검증

| 검증 | 실제 결과 |
| --- | --- |
| C++ 검사 프로그램 Release | VS2022 MSVC/C++17·OpenCV4.13.0 빌드 성공, 빌드 로그 경고/오류0 |
| 실행 의존성 | inspect_images --check-runtime 성공. 실제 USB 카메라는 열지 않음 |
| TOP 촬영 전달 기존 시험 | 25건/오류0. 합성 사진·파일 프레임 입력이며 실카메라가 아님 |
| MFC 변환/이미지 경로 기존 시험 | 원본19건 통과. 원본 DTO/서비스/시험 소스를 참조한 별도 임시 프로젝트로 실행 |
| API 전체 빌드/HTTP96건 | 재검증 미완료. MySqlConnector2.6.2 로컬 캐시가 없어 오프라인 복원 NU1101. 패키지 설치/다운로드 안 함. 19건 부분 시험을 전체 서버 검증으로 표시하지 않음 |
| 실제 핀 검사 정확도 | 이번 독립 측정 없음. 담당자 현장 개선 보고와 구분 |
| 가상 병합 | main61b3074 + opencv1e573e9, 충돌0·exit0. 실제 checkout/index/브랜치 병합 없음 |

전체 API 빌드는 소스 컴파일 전에 환경 의존성 복원에서 중단됐다. 코드 컴파일 오류가 발견된 것이라고 단정하지 않는다. 이 PC는 .NET SDK10.0.301로 임시 검증했으며 저장소 global.json의9.0.316을 설치/변경하지 않았다. 기존 담당자 HTTP96건 통과 보고는 별도 과거 근거다.

## 5. A/B/C와 후속 작업

**A — 현재 형태로 공유 가능한 부분:** SIDE 검사·TOP 수동 촬영/안전한 파일 보관·조회/검증 API·예제·기존 시험. 제한된 이 모듈 범위에서 병합을 막는 결함은 이번 검토에서 발견하지 못했다. 전체 자동 공정 완료 승인이 아니다. 현재 main과 가상 병합 충돌은 없다.

**B — 실제 자동 연결 전에 구현해야 할 부분:**

1. TOP 공동 담당·우지훈: 로컬 결과 헤더/연결 코드를 본인 브랜치에 공유하고, 전달받은 사진으로 YOLO를 실행한 결과를 반환해야 함. 별도 카메라를 중복으로 열지 않도록 해야 함.
2. 우지훈·양승희·이성민: MFC가 현재 MCU SESSION/PASSAGE/REQUEST에 해당하는 사진/결과를 받도록 호출·반환 연결해야 함. 조회용 DB latest를 장비 판정 응답으로 대신하지 않아야 함. 장비 다음 공정은 Mega가 결정해야 함.
3. 우지훈·김승환: 검사 결과 저장 API·DB 트랜잭션·이미지 업로드와 같은 요청 재전송의 중복 방지를 연결해야 함. 저장 재시도로 재검사/재배출이 일어나면 안 됨. 실사진 MFC/Flask 표시는 이후 검증해야 함.

위 항목은 현재 수동/조회 기반 모듈 병합 전 전부 완성해야 한다는 요구가 아니다. 각 모듈의 다음 통합 작업이다.

**C — 공통으로 맞출 계약/정책:**

| 항목 | 확인된 차이·필요한 합의 |
| --- | --- |
| ID | 수동 TOP 생성 ID는TOP_시각_순번, v2는32자리 소문자 UUID, DB조회 응답은passage:정수다. 같은 용도의 값으로 그대로 교환하면 안 됨. 통합 호출자가 공통 ID와 MCU 회차 관계를 보존해야 함 |
| 시각·상태 | 로컬 capture_time은 시간대 없는 표시 시각, v2 inspected_at은T/시간대 포함 ISO8601. SIDE 내부 한글 상태도 공통 실행/품질 코드로 변환해야 함. 촬영/설정 실패를 품질 불량으로 바꾸지 않아야 함 |
| 생략 | v2는MCP 3채널 필수이며SKIPPED 상태가 없음. 상부 불량 후 측면 생략을 채택한다면 그 기록/판정 계약을 별도 합의해야 함. 미정 정책을 이번 검토에서 확정하지 않음 |
| 혼합 판정 | bundle 초안은HOLD+DEFECT에서HOLD 우선. 이는 초안 정책이며 실제 대표 배출 경로를 확정하지 않음 |
| MFC 응답 역할 | DB 조회 이미지 표시와 MCU 실시간 검사 응답은 용도가 다름. 데이터 저장 지연 때문에 장비가 과거 회차 결과를 받게 만들지 않아야 함 |
| 배치 | API5000·Flask5001 기준의 개발 연결 보고. 최종 API Pi 이전/운영은 미완료. 저장 함수가 MCU의 공정 전이 권한을 가지지 않음 |

## 6. Git 범위

브랜치 고유 변경은 공통 조상 기준61파일(+3249/-14)이다. 이전 검토 이후 README5개만 바뀌었다는 사실과 main 대비 전체 제출61파일을 구분한다. 가상 병합은 충돌 없이 생성됐고 팀 작업 트리는clean, 원격 main61b3074·feature/opencv1e573e9를 종료 전 재확인했다. 원본 브랜치 코드·모델·데이터·팀원 작업을 수정/커밋/푸시하지 않았다.

참고: [비전 README](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/1e573e90777b12242f99ceadae1b3880e7e5476e/vision/README.md), [서버 README](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/1e573e90777b12242f99ceadae1b3880e7e5476e/server/README.md), [TOP 전달](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/1e573e90777b12242f99ceadae1b3880e7e5476e/vision/camera/top_capture.h), [검사 묶음 검증](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/1e573e90777b12242f99ceadae1b3880e7e5476e/server/api/src/Manufacturing.Server/Services/InspectionBundleService.cs).
