# 2026-10-24 — 결합본 API / PC·Pi 공통 C# 소스

UNKNOWN + TOP HOLD PNG + 측면 NOT_REQUIRED를 저장·조회한다. DB 원시 제품 UNKNOWN/판정 UNDECIDABLE과 API HOLD를 대응하고 새 DDL은 없다. 확대/핀 검출 PNG는 검사 PC가 생성하며 서버는 수신·저장·조회한다. [2·3·4 결합·검증](../../docs/COMBINED_234_RELEASE_20261024.md).

**미사용 참고:** Services/MfcInspectionService.cs는 DI/실행에 사용하지 않는다. 실제 조회는 InspectionQueryService→Repository→InspectionResultMapper다. **최종 판정 DEFECT→HOLD→PASS**, 개별 채널 HOLD 보존. **담당자 요청 추가 기능:** Flask 기간·조건 CSV, MFC DB 최근50건 목록은 유지한다.

PC 실행 방식은 유지한다. Pi에서는 Linux ARM64로 별도 빌드하고 실제 DB/경로 설정을 사용한다. Git 게시만으로 Pi API가 교체되지는 않는다.

## 2026-10-24 — UNKNOWN TOP 보류 저장·조회

기존 저장 API가 UNKNOWN + TOP HOLD + 실제 PNG + LEFT/RIGHT NOT_REQUIRED를 추가로 허용한다. 기존 DB에는 제품 UNKNOWN/판정 UNDECIDABLE, API에는 HOLD로 대응한다. 새 테이블/컬럼은 없다. 최신/최근/상세/이력/통계와 같은 ID 재전송을 검증했다. [전체 변경](../../docs/CURRENT_UNKNOWN_FIX_20261024.md). 실제 Pi 배포는 아직이다. 기존 C#·ASP.NET Core 구조와 DEFECT 우선 규칙은 유지한다.

> **실행 대상 / 통합 담당자 확인**
> 이 폴더는 PC·Pi 공통 API 소스다. 기존 PC용 VS/Windows 실행 방식은 유지한다. Pi 전용 설정을 PC 설정에 덮어쓰지 않는다.
> Pi에서는 이 소스를 Linux ARM64로 별도 빌드한 USB 묶음을 사용한다. 설치·이미지 경로·DB 접속·수동 실행·선택적 systemd 설정은 `../pi_migration/README.md`를 따른다. 실제 Pi 배포는 아직이다.
> 아래 과거 안내의 `dotnet Manufacturing.Server.dll`·자동 시작 미사용은 당시 수동 배포 설명이다. 이번 Pi 묶음의 정확한 실행은 `pi_setup.py start-api`, 자동 시작은 검증 후 `enable-services`다.

# 2026-10-24 최신 서버 공유 / feature/opencv

Pi 이전에 사용할 현재 API 소스다. 해상도/이전 자체를 위해 새 API·DB 컬럼을 만들지 않았고, 그동안 담당자 요청으로 작성한 기능과 확정 판정을 이번 게시에 함께 반영했다. 아래 10/22 기능/검증은 당시 이력이다. [전체 변경·검증](../../docs/UPDATE_20261024.md).

## README 필수 기록

1. **미사용 파일:** Services/MfcInspectionService.cs는 이전 참고 사본으로 남아 있으나 Program.cs의 DI와 실행 경로에 등록하지 않는다. 실제 조회는 InspectionQueryService·Repository·InspectionResultMapper, DEMO는 별도 MfcDemoService다.
2. **최종 판정 변경:** DEFECT → HOLD → PASS. TOP DEFECT/LEFT HOLD/RIGHT PASS이면 제품 DEFECT이고 LEFT HOLD는 그대로 저장한다. 저장·조회·기간/품질 집계의 해석을 맞췄으며 MCU 물리 분류를 새로 바꾸지 않는다.
3. **Flask 담당자 요청 기능 추가:** 기존 선택일 CSV를 유지하고 기간·품종·판정/상태·출처·회차·조회 상한의 전체 기간 CSV를 제공한다. 같은31일/후보1만 제한과 기존11열을 유지한다. [예제](examples/history.http).
4. **MFC 담당자 요청 기능 추가:** GET /api/v1/mfc/inspections/recent?limit=50. DB 실제 VISION_PC 최대50회차, passage_id 내림차순, 빈 목록은200/items=[], 검사 시각은 UTC를 반환한다. [예제](examples/mfc.http).

공정명은 라벨 부착 공정 / 리드 가공 공정 / 렌즈 조립 공정이다. 불량률은 서버 계산이며 최근60분·유효100개·3%/5%는 임시 감시 정책이다. 기간 통계에 60분/100개 기준을 강제하지 않는다.

[Pi USB 재생성·설치·백업 복귀](../pi_migration/README.md). 실제 PC 설정/비밀번호·실제 PNG·실행본은 게시하지 않았다. 공개 API 설정의 저장/품질 기본 비활성은 유지하며, 이전 도구의 configure에서 승인된 Pi 설정을 별도로 생성한다. 실제 Pi 적용은 아직이다.

# ASP.NET Core API

업데이트: **2026-10-22 / 우지훈 / feature/opencv**

## 구현과 처리 흐름

검사 PC의 YOLO·OpenCV가 만든 판정과 검출 이미지를 받는다. 서버는 영상 추론을 수행하지 않는다.

- 저장: InspectionSubmissionsController → InspectionSubmissionService(규약 검증) → InspectionSubmissionSaveService(저장 조율) → InspectionImageStorageService(PNG 보관)·InspectionSubmissionRepository(SQL) → 커밋·응답.
- 조회: PassagesController/MfcController → InspectionQueryService → InspectionRepository. 공통 변환은 InspectionResultMapper가 담당하며 이력·기간 통계도 재사용한다. DEMO 응답·시험 이미지는 MfcDemoService로 분리했다.
- 작업: WorkOrdersController → WorkOrderService(상태/중복 판단·트랜잭션 조율) → WorkOrderRepository(SQL). MCU 운전 명령과 별개다.
- 품질: QualityController → QualityService(알림 발생/상승·확인/해제 판단) → QualityCalculator(계산)·QualityRepository(SQL).
- 이력/통계: 각 Controller → PassageHistoryService 또는 PeriodStatisticsService·PeriodStatisticsCalculator → PassageHistoryRepository.
- [Program.cs](src/Manufacturing.Server/Program.cs)는 설정·처리 객체·JSON/오류 응답을 등록한다. [DTOs](src/Manufacturing.Server/DTOs)는 계약, [Data](src/Manufacturing.Server/Data)는 DB 연결·쓰기 잠금·트랜잭션이다. 각 파일과 핵심 판단 지점에 담당 범위·재전송·잠금·커밋 이유를 한국어 주석으로 설명한다.

## 실행·설정

.NET SDK는 [global.json](global.json), 대상 프레임워크는 net8.0이다. PC에서는 Visual Studio의 [솔루션](Manufacturing.Server.sln)이나 실행.cmd를 사용한다. .cmd는 Windows용이며 Pi에서는 Linux ARM64용 배포 후 터미널에서 `dotnet Manufacturing.Server.dll`로 수동 실행하고 Ctrl+C로 종료한다. 서비스 등록·자동 시작은 사용하지 않는다.

- 실행.cmd: localhost5000.
- 실행_MFC연결시험.cmd: LAN5000·명시적 DEMO 활성화.
- 실행_Flask연결시험.cmd: LAN5000·DEMO/사진 시험 비활성화. 실제 DB 공동 시험에 사용 가능하다.
- 같은5000포트의 API 실행 파일을 동시에 켜지 않는다. 위 파일들은 같은 서버의 실행 설정을 바꾸는 도구다.

[appsettings.Local.example.json](src/Manufacturing.Server/appsettings.Local.example.json)을 같은 폴더의 appsettings.Local.json으로 복사하고 실제 비밀번호를 로컬에서 입력한다. 예시의 REPLACE_WITH_LOCAL_DB_PASSWORD는 실제 비밀번호가 아니다. Local 설정 변경 후 서버를 재시작한다.

| 설정 | PC 시험 | Pi 이전 후 |
| --- | --- | --- |
| DB 주소·포트 | 기존 SSH 터널127.0.0.1:13306 | 같은Pi MySQL127.0.0.1:3306 |
| DB·계정 | component_inspection / inspection_api | 동일DB·계정, 별도 로컬 비밀번호 |
| InspectionImages:RootPath | API PC의 전용 보관 폴더·OS 쓰기 권한 | Pi 보관 폴더·OS 쓰기 권한, 이미지도 함께 이전 |
| InspectionStorage:Enabled | 기본false. 저장 시험 준비 후true | 준비된 운영 설정에서true |
| QualityMonitoring:Enabled | 기본false. 품질 시험 시true | 준비 후 명시 활성화 |
| QualityMonitoring:AutoEvaluate | 기본true. 품질/저장 활성 시 서버 내부 주기 평가 | 동일. 웹 수동 갱신과 별개 |

DB 담당자 준비 완료 보고(10/21): inspection_api 생성, work_orders·검사3테이블·알림3테이블 권한 적용, Pi 컨테이너 내부 TCP 로그인·회차1 조회 성공. 사용자가 우리PC의 새 계정 연결 시험 통과를 확인했다. 실제Pi 저장·재전송·이미지와 공동 시험은 별도다. DB 계정 Host=%와 MySQL LAN 공개는 다른 설정이다. MySQL3306을 LAN에 새로 열 필요가 없다.

현재 SQL 권한은 work_orders SELECT/INSERT/UPDATE와 passages·inspection_results·defect_details SELECT/INSERT다. 계정·DDL·DELETE는 실행하지 않는다. 알림3테이블은 명시적으로 활성화한 평가·조치에서 사용한다. 조회 GET은 알림을 생성하지 않는다.

## 주요 API

| 방식·경로 | 역할 |
| --- | --- |
| GET /api/v1/health | API 실행 상태. DB 연결·쓰기 검증과 별개 |
| GET /api/v1/database/health | DB 로그인·SELECT1. 전체 스키마/쓰기 준비 완료를 뜻하지 않음 |
| POST /api/v1/work-orders/start | 작업 생성+시작 |
| GET /api/v1/work-orders/current | 현재 RUNNING 작업 |
| GET /api/v1/work-orders/{id} | 특정 작업 |
| POST /api/v1/work-orders/{id}/finish | 작업 종료, 본문 없음 |
| POST /api/v1/inspection-bundles/identity | UUID 발급만 수행, DB 회차 생성 아님 |
| POST /api/v1/inspection-bundles/validate | 통합 JSON 관계 검증만 수행, saved=false |
| POST /api/v1/inspection-submissions/validate | multipart JSON·PNG 검증만 수행, saved=false·database_checked=false |
| POST /api/v1/inspection-submissions | 검증 후 실제 검사 저장·동일 재전송 처리 |
| GET /api/v1/passages/{id} | DB 코드 기준 제품 회차·채널·불량 상세 |
| GET /api/v1/mfc/inspections/latest 또는 /{id} | MFC 규약으로 변환한 실제 DB 회차 |
| GET /api/v1/mfc/images/{resultId} | DB 채널 결과에 연결된 이미지 |
| GET /api/v1/passages | 한국 날짜·품종·출처·판정·회차 검색/페이지 |
| GET /api/v1/passages/export.csv | 선택 한국 날짜·출처 전체 CSV |
| GET /api/v1/statistics/inspections | 오늘/최대31일·품종/유형/일별 통계 |
| GET /api/v1/quality/summary | 최근 품질 집계·서버 판단 |
| GET /api/v1/quality/alerts | 상태·한도별 알림 조회 |
| POST /api/v1/quality/evaluations | 즉시 평가·알림 생성/갱신 |
| POST /api/v1/quality/alerts/{id}/acknowledgements | 확인·조치 중복 방지 |
| POST /api/v1/quality/alerts/{id}/resolutions | 조치 완료 해제 |

기존 /api/v1/inspections/validate는 초기 측면 형식 검증용이며 실제 저장 경로가 아니다. DEMO는 설정으로 켠 시험 결과이며 실제 DB 기록과 구분한다.

### 작업 번호와 검사 번호

작업 시작 요청 예시는 [work_orders.http](examples/work_orders.http)에 있다. name과 소문자32자리 UUID request_id를 보내면 DB 자동 생성 work_order_id가 반환된다. 같은 시작ID·같은 내용은 기존 작업을 반환하고 종료된 작업을 재시작하지 않는다. 다른 내용은409, 다른 RUNNING작업 중 새 시작도409다. 현재 작업 없음404·다중 활성409이며 번호를 임의 선택하지 않는다. 종료 반복은 최초 종료 시각을 유지한다.

생산 작업 하나에 제품 검사 회차가 여러 개 속한다. 제품 하나의 inspection_id와 전송 request_id는 PC가 유지하는 별도 UUID이고 passage_id는 저장 후 DB가 생성한 제품 회차 번호다. MCP제품 한 개는 회차1개·채널 결과3개이며 누락 핀은 각 채널 아래 불량 상세로 기록한다. 카메라 모듈은 TOP만 검사하고 좌우는 NOT_REQUIRED다.

### 실제 검사 업로드

Content-Type은 multipart/form-data다. metadata 텍스트 필드1개에 JSON을 넣고 top_image·left_image·right_image 필드에 검출 PNG를 보낸다. 검사 비대상 채널은 파일을 생략한다.

```json
{
  "contract_version": "inspection-upload-v1",
  "work_order_id": 1,
  "top_model_version": "실제-모델-버전",
  "bundle": {
    "schema_version": 2,
    "inspection_id": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    "request_id": "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
    "component_type": "MCP3008",
    "process_context": null,
    "cameras": [
      {"position":"TOP","status":"PASS","criteria_version":"top-v1","inspected_at":"2026-10-21T13:00:00+09:00","image_path":null,"reason":null,"defects":[]},
      {"position":"LEFT","status":"DEFECT","criteria_version":"side-v1","inspected_at":"2026-10-21T13:00:01+09:00","image_path":null,"reason":null,"defects":[{"defect_type":"MCP_PIN_MISSING","pin_number":3},{"defect_type":"MCP_PIN_MISSING","pin_number":6}]},
      {"position":"RIGHT","status":"PASS","criteria_version":"side-v1","inspected_at":"2026-10-21T13:00:01+09:00","image_path":null,"reason":null,"defects":[]}
    ]
  }
}
```

위 작업 번호는 실제 시작 응답으로 바꾼다. UUID는 새 제품마다 생성하고 재전송에서는 원래 값을 유지한다.

- metadata 최대32KiB, PNG 각5MiB 이하, 전체 요청16MiB 이하. 비인터레이스8bit RGB/RGBA PNG, 한 변 최대8192px·2000만 화소. 확장자뿐 아니라 PNG 구조·CRC·압축 내용을 검증한다.
- 필수 채널은 PASS/DEFECT/HOLD로 완료된 뒤 저장한다. PENDING/ERROR·미확정 품종은 최종 저장 대상이 아니다. HOLD는 사유가 필수이며 실행 오류와 구분한다.
- LEFT 핀1~8, RIGHT9~16. TOP 불량은 MCP_LABEL_MISSING 또는 CAM_LENS_MISSING, 측면은 MCP_PIN_MISSING이다. DEFECT→HOLD→PASS 우선순위로 제품 최종 판정을 모은다.
- API PASS/DEFECT/HOLD는 DB OK/NG/UNDECIDABLE로 변환한다. 시간대가 있는 ISO8601을 받아 UTC로 저장한다.

| 응답 | 의미·PC 처리 |
| --- | --- |
| 201 SAVED | 신규 저장 성공. saved=true, inspection_id·request_id·passage_id·final_judgment 반환 |
| 200 ALREADY_SAVED | 같은 UUID·같은 내용의 저장된 결과. 최초와 같은 passage_id를 반환하며 행을 늘리지 않음 |
| 400 INVALID_SUBMISSION | 규약·이미지 오류. 내용 확인 |
| 409 SUBMISSION_CONFLICT | 같은 검사/요청 ID에 다른 내용. 덮어쓰지 않고 원본과 ID 확인 |
| 422 WORK_ORDER_NOT_RUNNING | 신규 저장 대상 작업이 RUNNING이 아님. 원본을 보관하고 상태 확인 |
| 503 | 저장 비활성·DB/이미지/설정 장애·잠금 대기. 원본을 보관하고 원인 확인 후 같은 요청으로 재전송 |

이미지는 `<inspection_id>/<payload_hash>/<ROLE>.png`로 서버에 보관하고 DB에는 상대 경로를 기록한다. 같은 원본 재전송에서 이미지를 대조·재사용한다. 이미지 보관 후 SQL을 확정하고 중간 SQL 실패 시 전체 행을 롤백한다. DB 확정 여부가 불분명하면 이미지를 즉시 삭제하지 않고 재전송에 재사용한다. 장기 미참조 이미지 정리는 후속이다.

**재전송은 재촬영이 아니다.** UUID·검사 시각·판정·이미지까지 같은 자료를 다시 보낸다. 저장된 요청은 작업 종료 후에도 성공 결과를 다시 받을 수 있다. 미전송 신규 결과는 종료 후 저장할 수 없으므로 PC 보관 큐가 전송을 마친 뒤 작업을 종료한다. PC의 영속 보관·자동 재전송은 검사 프로그램 담당이 구현한다.

## 품질·이력·기간 통계 규칙

- 품질 임시 기준: 최근60분·유형별 유효100제품 이상·주의3% 이상/점검 요청5% 이상. 설정으로 변경 가능하며 운영 확정값이 아니다. HOLD·불완전·출처 불일치·모순 자료는 제외한다. 여러 핀/좌우 누락도 같은 제품이면 핀 불량 제품1개다.
- 알림은 서버가 판단한다. MFC는 API 응답으로 목록·팝업·상태를 표시하며 독립 재계산하지 않는다. 서버 주기 평가 기본5초는 OS 서비스 등록이나 웹5초 갱신을 뜻하지 않는다.
- OPEN=미확인, ACKNOWLEDGED=확인, RESOLVED=해제. 주의→점검 상승 시 같은 알림이 OPEN으로 돌아올 수 있다. 비율 하락으로 자동 해제하지 않는다. status=OPEN은 미확인, active는 확인 상태도 포함한다. limit은1~100이며 전체 미확인 총건수 필드는 아직 없다.
- 확인·해제 본문은 request_id(소문자32자리UUID)·actor·note. 같은 조치 재전송에는 원본 UUID/본문을 유지한다. 새 조치에는 새 UUID를 쓴다. 공정명은 라벨 부착 공정·리드 가공 공정·렌즈 조립 공정으로 확정했다.
- 이력은 한국 날짜 양끝 포함·기본 VISION_PC, page/page_size와 snapshot_max_passage_id로 조회한다. SIMULATOR/all은 내부 시험용 명시 선택이다. 웹에서 시험 출처 선택을 제거하는 UI 작업과 서버의 기존 조회 계약은 별개다.
- CSV는 기존 date·source 선택일 전체와 from_date/to_date·검색 조건·조회 상한을 사용하는 기간 형식을 함께 지원한다. 기간은 최대31일·필터 전 후보1만 제한이며 현재 페이지와 무관하다. UTF-8 BOM·인용·수식 셀 보호를 유지한다.
- 기간 통계 조건은 from_date/to_date·component_type·source다. 한국 날짜 양끝 포함 최대31일·최대1만 후보, 요약·품종·유형·빈 날짜 포함 일별 결과를 한 응답으로 제공한다. 화면 조회/새로고침에서 GET을 호출한다.
- 기간 통계는 최근60분 감시와 달리 최소100개나 알림 단계를 적용하지 않는다. 유형별 불량률=불량 제품/유효 제품×100, 유효0은 null이다. total_count=pass+defect+hold+pending이다. 웹에서 미완료를 숨겨도 서버 pending_count는 유지한다.
- 확대·검출 ROI·핀 번호 그리기는 검사 프로그램 담당이다. 서버는 받은 PNG를 그대로 보관·반환하며 재검출/자동 크롭하지 않는다.

예제: [history.http](examples/history.http), [statistics.http](examples/statistics.http), [quality.http](examples/quality.http). 기존 [검사 형식](examples/bundle.http)·[작업](examples/work_orders.http) 예제도 유지한다. 실제 multipart 전송은 위 업로드 계약과 검증/submission_api_checks.py를 참고한다.

## 코드 리뷰 순서

1. Program.cs: 설정·객체 등록·HTTP 연결.
2. DTOs: 요청/응답 계약. Data/QualityPersistence.cs는 외부 JSON이 아닌 DB 전달 자료.
3. WorkOrderService.StartAsync/FinishAsync: 재전송·현재 작업·상태 전이와 커밋.
4. QualityService.EvaluateAsync/ApplyAlertsAsync/ActionAsync: 계산 결과를 알림으로 적용하고 조치 상태를 바꾸는 규칙.
5. 각 Repository: Service가 결정한 값을 SQL로 읽기/쓰기. 작업/알림 Repository는 자체 커밋하지 않는다.
6. InspectionResultMapper.FromDatabase: 실제 공통 변환. MfcDemoService: 시험 전용 생성.

분리 후에도 HTTP 주소·기존 JSON·이미지 URL·DB 스키마와 쓰기 잠금/롤백 경계를 유지한다. 공통 변환을 MFC 시험 코드와 분리했고 필수 채널 누락·판정 모순을 정상으로 처리하지 않는다.

## 검증과 남은 작업 — 2026-10-22

- Release 빌드 경고0·오류0.
- 별도 로컬 MySQL SQL/HTTP192건: 검사/작업 저장, 재전송·동시 요청·롤백, 품질 평가·알림 조치·주기 평가, 이력·CSV·기간 통계.
- HTTP 회귀133건: 기존 형식·MFC DEMO·비활성 품질·업로드/작업.
- 공통 결과 변환·이미지 경로19건, 품질 계산·정책23건. 합계367건 통과.
- MySQL 시험은 Windows8.2·새datadir·DB13317/API5020, HTTP는 전용5019다. 실제 Pi DB·실행 서버에 쓰지 않았다. 자체 프로세스와 임시 DB 경로 정리 완료.
- 사용자 제공 화면에서 VISION_PC 회차3·3채널 이미지의 MFC/Flask 표시 확인. 전체 자동 촬영·물리 분류·실제 장애 재전송·알림 조치 공동 시험 완료와 구분한다.
- Flask 담당자는 Pi5001에 통계/이력/CSV/품질/알림 GET 연결을 완료했다고 보고했다. 최신 웹과 현재 브랜치의 Flask 소스가 같다고 가정하지 않는다.

```powershell
dotnet build src/Manufacturing.Server/Manufacturing.Server.csproj --configuration Release
python 검증/submission_api_checks.py --regression
python 검증/submission_mysql_checks.py --quality --history --statistics
dotnet run --project 검증/mfc_contract/Checks.csproj --configuration Release
dotnet run --project 검증/quality_contract/QualityChecks.csproj --configuration Release
```

남은 공동 시험: 실제 촬영→검사→저장→MFC/Flask의 같은 회차·사진·통계·CSV 대조, 검사 프로그램의 영속 보관/재전송, DB/통신 장애와 중복 요청, MFC 알림 확인/해제 후 Flask 상태, 자동 촬영 신호·MCU 회차 연결. 서버의 재전송 수신이 검사 프로그램의 자동 재전송이나 장비 정지를 구현하는 것은 아니다.

논의 후 추가할 범위: 전체 알림 조치 이력 조회, 알림 최초 발생 근거 별도 보존. 공정명 매핑은 이미 확정·반영했다. 기간 통계 API는 이번에 구현했으므로 미구현 논의 항목이 아니다. 미참조 이미지 정리·실행 오류 영속 기록은 별도 후속이다.

MFC 이미지 깜빡임, 표시 ROI/확대·해상도 변경과 카메라 지원 해상도 조사는 이번 서버 변경에서 제외한다. 통합 확인 후 API와 저장 이미지를 Pi로 이전하고 수동 시작/종료를 시험한다. 서비스 등록·자동 시작은 하지 않는다.

Visual Studio 기본 프로필도 LAN 수신 인수를 사용한다. 접속자는 실제 서버PC의 LAN IP를 사용한다. DB3306 공개와 별개다. 실제 Local 설정·개인 문서·빌드/이미지 결과는 Git 제외다.

