# 제조 AI 품질검사·자동 분류 시스템

카메라로 전자부품을 검사하고, 검사 결과에 따라 컨베이어와 서보를 제어해 분류하며, 웹에서 검사 이력과 통계를 조회하는 팀 프로젝트입니다. 카메라 모듈과 MCP 부품을 대상으로 TOP YOLO 검사와 좌우 OpenCV 검사를 연결했습니다.

## 프로젝트 흐름

1. **제품 감지와 촬영** — Arduino Mega가 공정의 제품 감지·이송을 처리하고, Windows 검사 PC가 카메라 영상을 받습니다.
2. **품질검사** — TOP YOLO와 제품별 SIDE OpenCV 검사 결과를 모읍니다. 최종 판정은 불량·보류·정상 순으로 우선 적용하며, 채널별 결과와 원인도 보존합니다.
3. **분류와 저장** — MCU에 분류 결과를 전달하고, 검사 결과와 사진을 C# API로 저장합니다.
4. **현황 조회** — Flask 웹에서 검사 이력·상세 사진·통계·알림을 조회하고, 조건에 맞는 이력을 CSV로 내려받습니다.

## 담당 역할

기존 [팀 역할 문서](docs/SOURCE_LAYOUT.md)에 기록된 담당 범위를 기준으로 정리했습니다.

| 팀원 | 주 담당 |
| --- | --- |
| 김승환 | Flask 웹·DB |
| 이성민 | 메인 컨베이어·전체 MCU, TOP 검사 공동 작업 |
| 조민경 | 보조 컨베이어·가이드 |
| 홍석민 | TOP 검사 |
| 우지훈 | SIDE 검사·카메라 촬영·C# API |
| 양승희 | MFC 제어 화면 |

### 김승환 담당 영역

[Flask 웹](server/flask_app/)과 [MySQL DB 자료](server/database/)를 담당했습니다. 해당 영역의 코드에는 다음 구성이 들어 있습니다.

- **검사 현황과 이력 화면** — 검사 목록·상세·사진 조회와 조건별 이력 탐색
- **통계와 CSV** — 기간·제품·판정 조건에 따른 조회와 이력 내보내기
- **API 연결** — 웹에서 C# API를 호출하고, 응답 형식·오류·사진 경로를 검사하는 연결 계층
- **DB 구조와 점검 자료** — 작업, 검사 회차·결과, 분류, 설비 이벤트, 알림을 관리하는 MySQL 스키마와 점검 SQL

현재 실행 웹은 **Flask → ASP.NET Core API → MySQL** 경로로 데이터를 조회합니다. 과거 DB 직접 연결용 코드도 자료에 남아 있어, 현재 실행 진입점은 [앱 생성 코드](server/flask_app/app/__init__.py)를 기준으로 확인할 수 있습니다.

## 구성과 사용 기술

```mermaid
flowchart LR
    MCU[Arduino Mega / 컨베이어·센서·서보] <--> PC[Windows MFC / C++ 검사·제어]
    CAMERA[TOP·LEFT·RIGHT 카메라] --> PC
    PC --> API[ASP.NET Core API]
    WEB[Flask 웹 대시보드] --> API
    API --> DB[(MySQL)]
```

| 영역 | 기술·주요 경로 |
| --- | --- |
| 제어 화면 | C++·MFC / [mfc/ManufacturingHMI/](mfc/ManufacturingHMI/) |
| 제품 검사 | YOLO·ONNX·OpenCV / [vision/runtime/](vision/runtime/) |
| PC 통합 | C++ / [integration/pc/](integration/pc/) |
| 장치 제어 | Arduino Mega / [arduino/integration/main_aux_sorting/](arduino/integration/main_aux_sorting/) |
| 보조 분류 | Arduino / [sorting/](sorting/) |
| 서버 API | C#·ASP.NET Core / [server/api/](server/api/) |
| 조회 웹 | Python·Flask·Waitress·JavaScript / [server/flask_app/](server/flask_app/) |
| DB | MySQL / [server/database/schema.sql](server/database/schema.sql) |

## 실행 안내

각 실행 환경은 모듈별 문서에 정리돼 있습니다.

- [Flask 웹 설치·실행](server/flask_app/README.md#새-개발-환경-실행) — API 주소를 설정하고 `run.py`를 실행합니다.
- [API 실행·설정](server/api/README.md) · [DB 구조·점검](server/database/README.md)
- [PC 검사 통합](integration/pc/README.md) · [MFC 사용 안내](docs/MFC_통합본_간단사용법_20261024.md)
- [Mega 통합 펌웨어](arduino/integration/main_aux_sorting/README.md)

검사·분류 전체 동작에는 실제 카메라와 컨베이어 장치, API·DB 환경이 필요합니다. 예제 설정을 각 실행 환경에 맞게 준비해 사용합니다.

## 검증과 남은 확인

이번 포트폴리오 사본은 사용자가 제공한 `2차 팀프로젝트.zip`을 기준으로 준비했습니다. 원본의 소스·학습 자료·테스트·통합 기록을 포함했습니다.

2026년 12월 4일, 별도 실행 환경에서 현재 Flask 웹의 `tests_api` Python 테스트 **291개**, JavaScript 테스트 **40개**가 모두 통과했습니다. 로컬 모의 API와 화면 로직을 검사한 결과입니다. 전체 MFC·비전·MCU 통합 빌드와 실물 반복 운전은 이번 게시 과정에서 재검증하지 않았습니다.

아래 기존 통합 기록에는 당시 빌드와 모의·실물 검증 범위가 함께 적혀 있습니다. 기록에 남은 하드웨어 확인 사항과 전체 공정 반복·장시간 검증 범위도 함께 참고하세요. 이번 업로드 준비에서는 장비 구동과 운영 서버 배포를 수행하지 않았습니다.

원본 프로젝트는 [smlee11-hash/Moble-2nd-Team-Project](https://github.com/smlee11-hash/Moble-2nd-Team-Project)입니다. 팀 저장소는 비공개이며, 본 저장소는 공개 범위에 제한이 없다는 확인을 받아 만든 개인 포트폴리오 사본입니다.

<details>
<summary>기존 통합 기준과 개발·검증 기록 펼치기</summary>

# 제조 AI 품질검사 시스템 — 2026-10-25 통합 기준

**2026-10-26 추가 보완:** STOP 뒤 TOP/SIDE 감지 상태가 포함된 전체 STATUS도 정확히 수신해 운전 준비에서 명시적으로 복구할 수 있도록 수정했다. 센서 감지 중 START/CLEAR·HOME·수동 구동 제한과 비상정지·STOP 잠금은 유지한다. 재연결이나 상태 수신만으로 자동 복구/운전하지 않는다.

현재 통합 기준은 최신 MFC·PC 비전·API·Flask에 아래 로컬 검증 변경을 결합한 소스다. 이전 main2610adc와 우지훈 feature/opencv ad16f98의 커밋 이력을 보존한다. 아래 날짜별 설명은 작성 당시 이력이며 현재 동작은 이 절을 우선한다.

- **혼합 자동 검사:** TOP YOLO가 카메라/MCP를 인식한다. 기존 qualified-v2·활성 모델은 유지하며 새 비교 모델은 비활성이다.
- **연속 운전:** Mega LIVE에서 운전 준비 후 START1회로 한 제품씩 반복한다. 촬영/정상서보 배출 정지는 유지하고 빈 메인·보조 종료 대기에서는 메인을 유지한다. STOP/FAULT/NC 이후에는 명시적 준비와 별도 새 START가 필요하다. 실제 배출·비움은 출력 시퀀스 종료와 구분한다.
- **촬영·결과 이미지:** TOP/RIGHT1600×1200, LEFT1280×960·모두4:3/MJPEG/30fps 요청. 실제 검사는640×480으로 유지한다. 검사 후 제품 확대·핀1~8/9~16·유효 핀 초록/누락 빨강을 표시한 같은PNG를 MFC와 서버 저장에 사용한다. 번호 불확실은 확정 색상으로 표시하지 않는다. 실시간 미리보기는 원영상이며 기존 저장 사진에는 소급 적용되지 않는다.
- **현재 회차·저장:** 과거 조회 중 새 검사 회차가 시작되면 현재 검사로 전환한다. UNKNOWN은 보류·TOP사진·유효 작업으로 저장/조회한다. 최종 판정은 DEFECT→HOLD→PASS이며 채널 원문/복수 원인을 유지한다. 라벨 불량은 SIDE 검사 후 고정 라벨 경로로 분류한다.
- **환경 기준:** 주의/위험값은 환경 기준 저장1회로 요청하고 일치ACK에서만 적용 확인한다. 운전과 독립하며 MCU 재부팅 시RAM 기본값으로 복귀한다.
- **검증 도구:** UI 실패 경로의 잘못된 객체 정리 순서를 수정했다. 이 문제는 검증 프로그램에서 재현한 것이며 실제 MFC에서 발생한 오류로 기록하지 않는다.

실제 수정 입구는 `mfc/ManufacturingHMI/`, `integration/pc/`, `vision/runtime/`, `server/api/`, `server/flask_app/`다. Mega는 `arduino/integration/main_aux_sorting/` 및 루트 메인/보조 코어를 함께 유지한다. [담당별 경로](docs/SOURCE_LAYOUT.md).

빌드: `powershell -ExecutionPolicy Bypass -File integration/pc/build.ps1 -Configuration Release`. MFC 실행은 `mfc/x64/Release/ManufacturingHMI.exe`. 실행 파일·개인INI·검사/outbox·DB·비밀번호·실제 펌웨어 백업은 Git에 포함하지 않는다. 새 빌드의 기본API 업로드는 비활성이며 실제 서버주소·작업·저장 활성은 해당PC에서 설정한다. MCU는 전체 저장소에서 `arduino/integration/main_aux_sorting/compile.ps1`로 컴파일하며 업로드/구동은 별도다.

서버 소스가 Git에 반영돼도 현재Pi 실행본이 자동 갱신되지는 않는다. 운영 설정·DB·이미지를 보존한 배포 및 새 회차 실물 확인은 별도다. 이전 Arduino/카메라 개별 시험을 처음부터 되돌리지 않고 새 연속 운전·LEFT 영상·확대/저장 접점을 확인한다. 과거 실물 성공과 이번 소프트웨어 검증을 구분한다.

게시용 재검증: MFC Debug/Release·API Release·Mega 컴파일, 현재 UI122·확대61·연속/STOP·환경·수동·저장/조회 계약·Flask 브라우저 회귀 통과. 신규 실물 시험·운영 저장·Pi 배포는 실행하지 않았다. Mega SRAM84% 기존 경고는 유지된다.

# 2026-10-24 — 2·3·4번 결합 / feature/opencv

기존 본인 브랜치의 **1600×1200·4:3 확대·핀 번호/검출 PNG 생성→MFC 표시→API 전송**을 최신 main 제어 및 **새 검사 자동 전환·UNKNOWN 보류 저장/조회**와 결합했다. [현재 반영·검증·팀장 병합 기준](docs/COMBINED_234_RELEASE_20261024.md)을 우선한다. 아래 이전 단독 작업/미결합 설명은 당시 이력이다.

게시 대상은 feature/opencv만이다. main/다른 담당 브랜치와 실제 Pi 실행본은 이번 게시로 바뀌지 않는다. 실제 카메라·장비·Pi 확인은 별도이며 Git에 실제 검사 사진·개인 설정·실행본을 새로 올리지 않는다.

**유지한 서버 필수 기록:** MfcInspectionService.cs는 미사용 참고 파일이며 실제 DI/조회 경로에 등록하지 않는다. 제품 최종 판정은 DEFECT→HOLD→PASS, 채널별 HOLD는 보존한다. 기간 CSV와 최근50건은 각각 Flask/MFC 담당자 요청으로 추가한 기능이다. 공정명은 라벨 부착 / 리드 가공 / 렌즈 조립 공정이다.

검증: 결합 MFC Release·실제 ONNX/C++ HTTP61·MFC 저장/사진조회123·UNKNOWN/핀PNG DB26·현재검사 UI111·이미지74·outbox14·경로66 통과. 자세한 포함 관계와 실물 미확인 범위는 위 보고를 따른다.

## 2026-10-24 — 새 검사 자동 전환·UNKNOWN 보류 저장

main@2610adc를 기준으로 사용자 승인 3·4번을 반영했다. 과거 조회 중 새 유효 회차가 시작되면 현재 검사로 전환하고, UNKNOWN도 TOP 사진과 함께 보류 회차로 저장·조회한다. DB 제품 UNKNOWN/원시 판정 UNDECIDABLE, API HOLD, MFC·Flask 제품/판정 보류로 대응한다. DB 스키마 변경 없음. 기존 작업·재전송·STOP/신선도·장비 명령 규칙 유지.

검증: MFC Release/API Release/ARM64 게시 빌드 성공, MFC UI·HTTP111, 실제 ONNX C++54, UNKNOWN 신규 DB 통합19, 기존 DB 회귀509, 저장 서비스22/변환26, Flask Python291, 브라우저40건(기존39+신규1) 통과. 실제 카메라·장비·운영 DB/Pi 교체·Git 게시 미실행.

[구현·검증·적용 범위](docs/CURRENT_UNKNOWN_FIX_20261024.md). 2번 확대·핀 검출 전송은 기존 로컬/feature의 구현을 보존해 별도 결합해야 하며, 이 main 기반 수정본에 자동 복원한 것으로 표시하지 않는다. 기존 DEFECT+HOLD의 MFC 저장 보류 분기도 이번 UNKNOWN-only 범위에서 변경하지 않았다.

## 2026-10-24 — LIVE 연속 운전 로컬 구현 완료

새 펌웨어에서 운전 준비→START1회로 제품을 한 개씩 반복 처리한다. 빈 메인과 보조 종료 대기에서는 메인을 계속 운전하고 기존 촬영·정상 서보 배출 정지는 유지한다. 보조 종료 후 MCU가 다음 투입을 자동 허용하며 MFC는 `투입 가능/투입 대기`를 표시한다. 정지·오류 후는 명시적 운전 준비로 기존 복구와 필요한 HOME/LIVE를 확인하고 START는 별도로 요청한다. 온습도 단일 저장도 유지한다. **코드·빌드·모의 검증까지 완료했으며 새 Mega 업로드·실물 구동·Git 게시를 하지 않았다.** [전체 변경·검증](docs/CONTINUOUS_RUN_20261024.md) · [쉬운 사용법](docs/MFC_통합본_간단사용법_20261024.md).

## 2026-10-24 — 온습도 기준 단일 저장 개선

환경 탭의 주의·위험값은 `환경 기준 저장` 한 번으로 Mega에 요청한다. 운전·검사·STOP·NC 상태와 환경 설정을 분리하고 일치 응답을 받은 값만 적용 확인으로 표시한다. MFC Debug/Release와 장비 없는 회귀를 완료했다. **새 펌웨어 업로드와 실물 적용은 아직 하지 않았다.** [변경·검증·적용 경계](docs/ENVIRONMENT_SAVE_20261024.md). 이 문서의 이후 연속 운전 구현은 위 최신 항목을 따른다.

## 2026-10-24 21:13 KST — 최신 MFC 결합·장비 없는 검증 완료

사용자 승인으로 기존 `final-mfc-ui-integration-20261023`을 보존한 별도 `tmp/final-mfc-merged-20261024` 후보에서 feature/opencv ad11797의 최신 MFC를 기존 통합 제어와 결합했다. 실행은 후보의 `mfc/x64/Release/ManufacturingHMI.exe`다. 새 후보는 파일 폴더이며 Git 커밋/푸시/PR/병합은 하지 않았다. 기존 원본827파일 SHA256 동일·삭제0·기존 게시 checkout HEAD/dirty 동일.

최신 UI·최근DB50·사진 검증/유지·서버 품질 알림/ACK·원문 고정 재전송을 반영하고, 일반3절차/상세8명령·기존 단일Serial/STOP·ENV 일치ACK/NC·혼합 검사/CameraFresh/작업·저장 대응을 보존했다. Arduino·모델·알고리즘·640×480·S3우157°/보조9500ms·서버/DB/Flask는 변경하지 않았다. 새 서버 기능은 최신 서버 계약 제공이 필요하며 이번에 서버 묶음을 반입/배포하지 않았다.

이번 후보에서 Debug/Release 성공. 환경135·NC122·수동136·FINAL02 113·작업46·STATUS401·혼합87·시작설정48·운전복구/품질189·회차조회81·품질HTTP24+4·재전송33+44·Windows잠금14·최근50/UI101·작업HTTP11·PC각43·MFC111·네이티브UI111(실패0) 통과. MemoryChannel/저장사진/실제ONNX/임시파일/loopback HTTP만 사용했다. 실물/COM/카메라/운영 API/DB/Pi는 미실행.

기존 사용자 INI는 바이트 동일하며 이 PC의 ApiEnabled=1 설정을 유지한다. 기존 outbox357파일/90,509,090바이트를 해시 대조해 복사했다(completed31·검사증거35·pending0). 재전송/실제 저장은 하지 않았다. 기존 실제 flash/EEPROM 백업은 원본 build 이력에 남아 있다.

다음은 새 후보와 최신 운영 서버의 연결 확인 및 변경 접점 실물 검증이다. 완료한 Arduino·카메라 개별 시험을 다시 초기화하지 않는다. 기존 부저 무음·S2/S3 반복성·USER_BANG·NC 실물/판정정책 문제는 남아 있다. [전체 보고](docs/MFC_MERGE_REPORT_20261024.md) · [사용법](docs/MFC_통합본_간단사용법_20261024.md). 아래 날짜별 설명은 작성 당시 이력이다.

# 최종 통합 공통 개발 기준 — 2026-10-23

**현재 로컬 추가 작업:** [DHT11 환경·D26 NC 입력 통합 적용 결과](docs/ENVIRONMENT_ESTOP_DEPLOYMENT_20261023.md). COM4 최종 업로드·검증과 온습도20회 연속 정상 수신·NC 해제 입력을 확인했다. 기존 공정·S3 우157°·보조9.5초는 유지한다. 실제 버튼 누름/복구·MFC 환경 화면·부저·분류 동시 시험은 남아 있고 이 추가 작업은 Git에 게시하지 않았다.

**양승희 전달 문서:** [이전 Git·최신 ZIP 대비 MFC 변경 규모, 연결 기능, 후속 작업](docs/양승희_MFC_최종통합_변경전달_20261023.md). 현재 로컬에서 작성한 전달 자료이며 별도 Git 게시 전이다.

**현재 수정할 위치:** [담당별 실행 소스·빌드·동기화 안내](docs/SOURCE_LAYOUT.md). 실제 Mega 코드는 `arduino/integration/main_aux_sorting/`와 루트의 메인·보조 코어, 실제 TOP/SIDE/촬영 코드는 `vision/runtime/`으로 정리했다. 예전 독립 코드는 `archive/standalone/`에 보존했다. 아래 이전 보고의 경로·해시는 당시 기록이다.

사용자 승인으로 이 통합본을 main과 모든 작업 브랜치의 공통 파일 구성으로 맞춘다. 기존 담당자 커밋은 병합 이력에 남기며 force/rebase/브랜치 삭제를 하지 않는다. 이후 각자 최신 자기 브랜치를 받아 담당 부분의 디버깅·추가 개발을 계속한다. `arduino_test`도 이번부터 전체 프로젝트를 포함하는 동일 기준 브랜치다. 과거 테스트 전용 묶음·독립 YOLO 실행 패키지는 이전 커밋에 남아 있다.

**현재 공유 기준:** MFC 최신 2차 ZIP UI + 혼합 자동 검사/저장 + Mega v0.4 수동 제어를 결합한 통합본. 사용자가 본인 `feature/arduino` 게시를 승인했으며 main/다른 담당 브랜치 병합은 이번 범위가 아니다. 아래 과거 게시 금지·미연결 문구는 해당 시점 이력이다. 최신 실제 결과는 [PROJECT_STATUS](PROJECT_STATUS.md)부터 읽는다.

**실제 확인:** 정상 카메라 S1 정상 상자 배출·PASS·작업3/DB회차8 저장·Flask 사진 원본 일치. 렌즈 누락은 1회 PASS 오판(DB9), 재시험 DEFECT/CAM_LENS_MISSING 저장(DB10)이나 서보3 무동작으로 RIGHT 분류 실패. 사용자는 다른 서보로 대조해 서보3 고장을 확인했고 보조 불량 시험을 보류했다. 이번 새 6종 시험의 나머지 MCP4종은 미실행이며 기존 시험 이력과 구분한다. 전체 자동분류 완료로 취급하지 않는다.

**새 PC에서 빌드:** VS2022 C++/MFC·OpenCV4.13 환경에서 `powershell -ExecutionPolicy Bypass -File integration/pc/build.ps1 -Configuration Release`를 실행한다. 기본 OpenCV 경로는 `C:\opencv\build`이며 환경이 다르면 `-OpenCvRoot`로 지정한다. 실행 파일·DLL·빌드 캐시는 Git에 포함하지 않는다. 모델은 `integration/pc/assets/top_yolo_46fd595.onnx`를 포함한다. 실제 COM 연결·장비 이동은 빌드에서 수행하지 않는다.

**적용된 Mega 진입점:** `arduino/integration/main_aux_sorting/main_aux_sorting.ino`. 루트 메인·보조 코어를 포함하는 전체 저장소 구조를 유지한다. 같은 폴더의 helper는 루트 `build/mega`에서 컴파일하고 실제 source-tree 참조를 검증한다. 자동 보조9500ms·라벨 SIDE필수·기존 메인 시간/각도를 유지한다. 실제 flash/EEPROM 백업은 로컬 전용으로 Git에 없다.

**서버·저장:** 서버 설정/비밀번호·운영 DB·실물 사진/outbox는 Git에 없다. API/DB/Flask는 기존 환경을 사용하고 새 PC에서 실제 주소/자격 정보를 별도로 구성한다. `ManufacturingHMI.ini`의 기본 `ApiEnabled=0`이며 실제 검사 저장을 하려면 `ApiEnabled=1`, `ApiMode=store`를 명시 설정한다. 새 설정만으로 실제 작업을 생성하거나 장비를 시작하지 않는다. 현재 작업 조회가 반환한 혼합 RUNNING 작업을 사용하며 제품마다 레시피를 바꾸지 않는다.

`카메라확인_MFC실행.cmd`는 로컬 전용 과거 편의 실행기이며 제외된 `*.local.ini`가 필요하다. 일반 사용은 아래 EXE 기본 설정 경로를 따른다. `verify_ui_mcu_sources.py`/원본 출처 감사는 이 PC의 보존 원본 폴더를 대조하는 별도 도구이므로 새 checkout의 기능 실행 필수조건이 아니다.

## 담당자 원본과 통합 추가의 구분 — MFC 제외

비교 기준은 GitHub의 최신 담당 HEAD다: 우지훈 `feature/opencv@965ead3`, 김승환 `feature/flask@4922017`, 홍석민 `feature/yolo@46fd595`, 조민경 `feature/sorting@5095e91`. 줄바꿈 CRLF/LF 차이는 수정으로 세지 않았다. **양승희 MFC는 이번 비교에서 제외했다.** 아래는 담당 브랜치를 수정했다는 뜻이 아니라 이 통합본에 담긴 원본·별도 연결부의 차이다.

| 담당 영역 | 최신 원본과 비교한 실제 차이 |
| --- | --- |
| 우지훈 API `server/api/` | 최신 원본88파일 전부 동일·누락0. 과거 main의 미사용 `MfcInspectionService.cs` 1개도 보존되어 있으나 현재 DI/실행 경로에 연결하지 않음 |
| 우지훈 SIDE `vision/side_opencv/`, 수집 `vision/camera/` | 각각9·4파일 전부 동일, 원본 수정·추가·누락0 |
| 김승환 Flask `server/flask_app/`, DB `server/database/` | 각각115·20파일 실질 동일, 원본 수정·추가·누락0 |
| 조민경 원본 `sorting/` | 10파일 동일. 실행용 별도 `arduino/manual_v03_20261023/sorting/` 사본은 보조 자동 구동의 기본/허용 시간과 관련 검증·출력 문자열을8000→9500ms로 맞춘1파일 차이. 사용자 승인값이며 기준각5/60/160·PWM192는 유지 |
| 공동 비전 묶음의 카메라 소스2개 | `vision/top_yolo/opencv_memory_api/automatic/camera_frames.h/.cpp`: 기존 촬영 소유자의 프레임·순번·실제 수신 시각·오류를 조회하는 CameraSample/latest 접점 추가. 정규화 diff +38/-2행. 장치 설정·촬영 스레드·fresh 계약 유지 |
| TOP 판정 연결1개 | 같은 묶음의 `automatic/yolo_top_inspector.cpp`: `judge()`의 whole_product 분기에서 기존0.60 기준 이상 유한 후보를 먼저 선별하고 정확히1개일 때 기존 품종/불량으로 대응. 0개/여러개는 UNKNOWN/HOLD. 사용자 승인된 qualified-v2 연결(+14/-5행)이며 추론·전후처리·NMS·원검출 결과·다른 판정 경로는 유지 |

모델은 새 학습/편집본이 아니다. **실제 추론용 `integration/pc/assets/top_yolo_46fd595.onnx`는 최신 원격46fd595의 루트 ONNX(모델 업데이트28aeacd)와 바이트 동일**하다. `vision/top_yolo/best.onnx`·`best.pt`는 최초e145fa3의 학습 폴더 보존본으로 최신 루트 모델과 다르며 현재 추론에 사용하지 않는다. 원격 TOP의 별도 실행 패키지/중첩 모델·독립 실행기 중46항목은 이 통합본에 가져오지 않은 것이며 담당 브랜치에서 삭제한 것이 아니다. 데이터/학습 원본과 통합 추론 경로를 혼동하지 않는다.

### 원본 교체 없이 별도로 추가한 연결 구조

- `integration/pc/` 공유19파일: 기존 검사기를 MCU SESSION/PASSAGE/REQUEST·실제 작업/제품별 레시피에 연결한다. `Engine::inspect`가 TOP/SIDE 결과 명령·저장 묶음을 만들고, `RequestGate`/`AsyncWorker`가 중복·만료·취소·늦은 결과를 제한한다.
- `Engine::preview`는 위 CameraSample/latest를 통해 기존 촬영 소유자의 영상을 전달한다. 별도 카메라를 중복 개방하는 구조가 아니다.
- `persist_upload`는 담당 API의 기존 저장 계약을 사용하며 검사 UUID·작업ID·MCU문맥·제품별 레시피를 로컬 증거/영수증과 연결한다. 서버 DTO·DB 스키마를 새로 만든 기능이라고 세지 않는다. API의 WorkOrders·검사/사진저장·이력/통계/품질 기능은 최신 우지훈 원본이고 Flask 화면·조회 기능은 최신 김승환 원본이다.
- 별도 Mega 통합 `MainAuxController`와 `ManualControl.inc`: 메인/보조 인계, 라벨 SIDE필수·경로 고정·복수 원인 보존, 수동 명령/기한/PING/STOP을 연결한다. 담당 보조 원본을 덮어쓰지 않고 별도 실행 폴더에 유지한다.
- 추가 시험·설정·빌드 연결은 기능과 함께 포함했다. **현재 CMake는 `vision/runtime/`의 검사·촬영 묶음을 링크**한다. 위 비교 표는 경로 정리 전 출처 대조이며, 독립 SIDE/수집 원본은 `archive/standalone/vision/`, 실행용 MCU는 공식 루트 경로로 이동했다. 새 위치와 원본 해시 대응은 `tests/fixtures/source_layout_20261023.json`에 있다.

**실행:** `mfc/x64/Release/ManufacturingHMI.exe` 더블클릭. EXE 옆 `ManufacturingHMI.ini`에서 기본 TOP0/LEFT1/RIGHT2 카메라 설정을 자동 적용한다. 별도 실행 명령 불필요, 검사 업로드는 기본 비활성이다.

**수동 제어:** [MFC·Mega 수동 연결 보고](docs/MFC_MANUAL_CONTROL_20261023.md). **v0.4를 COM4에 업로드·플래시 검증하고 MANUAL_STATUS V=1 / 보조9500ms / 초기 정지 출력을 실제 조회했다.** 기존 flash/EEPROM·복원 소스는 별도 로컬 백업으로 보존했다. [적용·백업·현재 사용 순서](docs/MFC_MANUAL_DEPLOYMENT_20261023.md). 실제 수동 구동은 아직 미시험이다. [운전·점검 화면 항목 전체 설명](docs/MFC_화면항목_검토_20261023.md).

**처음 사용: [MFC 쉬운 사용 설명서](docs/MFC_쉬운_사용설명서_20261023.md)** · [통합/검증 보고](docs/UI_MCU_INTEGRATION_20261023.md) · [파일별 출처와 변경](docs/UI_MCU_CHANGES_20261023.md). 최신 2차 ZIP 화면과 기존 최종 통합 제어를 별도 영역에서 결합했다. 이번 새 버튼의 실물 검증은 아직이며 아래 이전 실행/완료 기록과 구분한다. 원본 보존·Git 게시 금지를 유지한다.

## 최신 후보 통합 완료 — 2026-10-23 00:01 KST

현재 새 영역은 `final-integration-latest-20261022`이며 기존 final-integration-20261022는 그대로 보존했다. [최신 팀원 통합 보고](docs/LATEST_TEAM_INTEGRATION_20261022.md)와 [파일 목록](docs/LATEST_TEAM_FILE_LIST_20261022.md)을 우선 읽는다.

원격 MFC4758be3은 기존 기준과 같아 FINAL-01~03·혼합 자동 인식/STOP/CameraFresh/작업·저장 연결을 보존했다. API965ead3·Flask4922017의97항목을 반영하고 Debug/Release/일반 MFC/API 빌드, 기존 회귀, 혼합4회차, 새 전용 MySQL/API/Flask 이력·CSV·통계·품질·PNG 대조를 통과했다. 원본636파일/Git 상태 불변, 운영 DB·Pi·COM/장비/펌웨어·Git 게시 변경 없음.

이번은 장비 없는 검증이다. 조민경 ZIP의 v0.2 ESTOP/DIRECT와 기존 v0.3 SIDE필수는 별도 승인할 펌웨어 결합 범위다. 현재 NC 입력/실제 펌웨어 미조회, 기존 서보3 라벨 배출 실패·S2 보정 보류·카메라 재연결 제한·MFC 알람 서버 동기화 미완성을 유지한다. 아래 실제 시험/준비 지시는 작성 시점 이력이며 자동 재개하지 않는다.

## 현재 최종 통합 기준 — 혼합 제품 자동 인식 복구 완료

한 작업에서 카메라 모듈과 MCP3008을 번갈아 투입하는 구조로 MFC·비전·저장 연결을 수정했다. 제품 종류는 TOP YOLO가 결정하고, 기존 제품별 qualified-v2 검사 기준을 자동 적용하며, Mega v0.3이 공정을 결정한다. 기존 작업·레시피 화면의 기본값은 ‘혼합 자동 인식’이다.

[복구 내용·검증·남은 조건](docs/MIXED_AUTO_RESTORE_20261022.md) · [진행 현황](PROJECT_STATUS.md) · [집 인계](docs/HANDOFF.md) · [변경 파일·전후 해시](docs/MIXED_AUTO_SOURCES_20261022.json)

MFC Debug/Release, 혼합 4회차 모의 흐름, 전용 로컬 API/MySQL 저장·Flask 이미지 조회를 검증했다. 새 실제 제품 운전은 아직 하지 않았다. 운영 카메라 작업2를 MCP에 재사용하지 않으며, 실제 혼합 작업 전환·장비 운전·Git 게시는 별도 승인 대기다. 아래는 이전 단계의 보존 기록이다.

## 현재 최종 통합 기준 — FINAL-02.5 완료

기존 MFC 작업 관리 창과 실제 WorkOrders API를 연결했다. 서버가 반환한 작업번호를 TOP/SIDE 검사 회차에 고정하고 저장·MFC/Flask 조회까지 전용 로컬 DB로 검증했다. 레시피는 사용자 승인된 명시 로컬 대응 목록이며 서버 레시피 기능이 아니다.

[현재 완료 보고](docs/FINAL025_REPORT_20261022.md) · [변경 파일/해시](docs/FINAL025_SOURCES.json) · [담당자 초안](docs/FINAL025_REVIEW_DRAFT.md)

실제 Mega는 타인 사용 중이며 이번에 COM/구동/실카메라/운영 DB에 연결하지 않았다. FINAL-03과 Git 게시를 자동 시작하지 않는다. 아래는 이전 단계 이력이다.

## 현재 로컬 최종 통합 기준 — FINAL-02 소프트웨어 완료

최신 MFC `4758be3` 기준 `codex/final-integration`에서 FINAL-01 비전·API/MySQL/Flask 결합에 이어 FINAL-02 Mega v0.3 운전 명령 연결·장비 없는 검증을 완료했다. MCU 단일 공정 FSM과 기존 MFC 기능을 유지했다.

- 현재 보고: [FINAL-02 완료/남은 조건](docs/FINAL02_REPORT_20261022.md)
- 변경 전체: [파일·함수](docs/FINAL02_CHANGE_INDEX.md) · [해시](docs/FINAL02_SOURCES.json) · [실제 프로토콜](docs/FINAL02_PROTOCOL_V03.md)
- 담당자 전달: [양승희 검토 초안](docs/FINAL02_REVIEW_DRAFT.md), 아직 발송하지 않음.
- 시작 기준: [HANDOFF](docs/HANDOFF.md) → [PROJECT_STATUS](PROJECT_STATUS.md)

**실물 연결은 미실행이고 Mega는 현재 다른 사람이 사용 중이다.** 실제 시작 전 작업/레시피 API 바인딩도 필요하다. 이를 우회하지 않았다. FINAL-03·운영 저장·펌웨어 업로드·Git 게시는 자동 진행하지 않는다. FINAL-01~05의 로컬 미커밋 통합 방침을 유지한다.

아래 FINAL-01 및 이전 기록은 작성 당시 이력이다.

## 현재 로컬 최종 통합 기준 — FINAL-01 완료

최종 작업 브랜치는 `codex/final-integration`, MFC 기준 커밋은 `4758be3`이다. 최신 MFC + 기존 PC 비전 + 최신 ASP.NET API/MySQL/Flask 소스를 결합했고 장비 없는 빌드·저장·조회 회귀를 통과했다. 실제 AUTO 운전 연결은 FINAL-02이며 아직 구현하지 않았다.

- 현재 보고: [FINAL-01 완료 보고](docs/FINAL01_REPORT_20261022.md)
- 출처 전체: [파일 목록](docs/FINAL01_FILE_LIST.md) · [해시 목록](docs/FINAL01_SOURCES.json)
- 재검증: [PC 연결 안내](integration/pc/README.md)
- 인계: [HANDOFF](docs/HANDOFF.md) → [PROJECT_STATUS](PROJECT_STATUS.md)

FINAL-01~05는 이 로컬 영역에 미커밋 상태로 이어간다. 최종 검증·사용자 별도 승인 전 GitHub 게시 금지다. 아래 문서는 이전 공통 이력도 포함하며 현재 단계는 위 링크를 우선한다.

# Moble-2nd-Team-Project

## 최신 MFC·PC 검사 연결 — 2026-10-22

양승희 최신417589f의 화면·작업/알람 관리와 기존 PC 비전·모의 Serial 연결을 결합했다. PC 모드에서 검사 소유권과 currentInspection을 통일해 실제 PASS/검사 ID/사진 표시, UNKNOWN/HOLD와 실행 오류 구분을 수정했다. 기본 MFC 기능과 STOP/회차 제한을 유지하고 통합은 명시 설정으로만 활성화한다. 현재 공유 대상은 feature/mfc이며 main 병합과 실제 장비/운영 서버 검증은 수행하지 않았다.

[수정·검증 보고](docs/MFC_INTEGRATION_FIX_20261022.md) · [빌드와 재검증](integration/pc/README.md)

검증은 장비 없는 빌드/모의 시험이며 실제 COM·카메라·서버/API·DB·Pi·모터/서보·업로드는 미실행이다. 아래 과거의 미연결/미공유 기록은 작성 시점의 이력이며 이번 수정 범위는 위 보고를 따른다.

<!-- CURRENT_INTEGRATION_START -->
## 현재 통합본과 다음 작업

우지훈 OpenCV·촬영·ASP.NET API / 양승희 MFC API 조회 화면 / 김승환 Flask 조회 웹·DB 자료 / 조민경 보조 단독 시험·함수 연결 준비본를 검토한 범위로 공유한다. **집에서 최신 상태를 볼 때는 [HANDOFF](docs/HANDOFF.md) → [STATUS](PROJECT_STATUS.md) → [통합 후속 작업](docs/INTEGRATION_FOLLOWUPS.md)** 순서로 읽는다. 실제 main 반영 상태/공유 PR은 후속 작업 표에서 확인한다.

| 위치 | 역할 | 실행 시작점 |
| --- | --- | --- |
| PC | C++ MFC 관리자·C++ YOLO/OpenCV·3 USB수집, Python은YOLO학습 | 각 mfc/vision README |
| Mega1대 | 메인/보조 장비와 유일한 전체 공정 FSM | arduino/WORK_REPORT.md. 보조 단독 시험은 통합 전 자료 |
| Pi5 | ASP.NET Core API·Flask 조회 웹·MySQL 최종 배치 | 현재 API는PC 시험, Pi 이전은후속. API5000/Flask5001 |

현재 메인 정상2경로 현장 확인과 YOLO 독립 예제는 유지한다. 모듈을 공유한 상태이며 실제 검사→MCU→보조→DB 저장의 전체 AUTO가 완료된 상태는 아니다. MFC STOP 우선 처리·실COM/검사 호출·보조 단일 펌웨어 결합·API 저장/이미지·목록/통계/알림은 후속이다. 역할과 미정 정책은 임의 변경하지 않는다.

팀원은 담당 feature에서 commit/push·작업 보고까지, 팀장 이성민은 검토·수정 요청·PR/merge commit 병합을 담당한다. 이번 순차 병합은 사용자의 명시 위임으로 진행한다. 원본 feature와 현장 성공본은 보존하며 강제 푸시·장비 실행은 하지 않는다.
<!-- CURRENT_INTEGRATION_END -->

<details>
<summary>이전 시점의 안내·공유 이력 원문</summary>

## TOP YOLO 1차 통합 기준 — 2026-10-20 19:01 KST

모델·데이터·독립 C++ 검사 예제를 공유한다. [TOP 작업 보고](vision/top_yolo/WORK_REPORT.md)에서 이전 요청 반영·빌드/저장 사진 검증·남은 실제 자동 연결을 확인한다. Arduino 정상2경로 성공본은 유지한다. 실제 Git 반영 여부는 PROJECT_STATUS/공유 PR을 따른다.

## Arduino 메인 작업 정리 — 2026-10-20 17:33 KST

카메라 모듈·MCP 정상품 두 경로의 메인 벤치 연동 동작을 사용자 확인했다. [이성민 Arduino 작업 보고](arduino/WORK_REPORT.md)에 업로드할 파일·현장 설정·재현 명령·검증 근거·MFC/보조 연결 작업을 정리했다. 실제 AI 대신 TEST 입력을 쓴 결과이며 팀원 기능 소스 전체 통합/저장은 별도다. Git 반영 여부는 PROJECT_STATUS를 따른다.

**집에서 이어서 작업할 때 먼저 읽을 문서: [docs/HANDOFF.md](docs/HANDOFF.md)**

"최신 GitHub 진행 내용 확인해봐"라고 요청하면 HANDOFF → PROJECT_STATUS 순서로 현재 팀원 제출물·문제·논의할 사항을 확인한다.

**레시피 기반 AI 품질검사 및 제조설비 자동제어 시스템** — 6인 팀 프로젝트. 상위 주제는 제조 데이터 관리 및 전송이다.

작업자가 MCP3008 또는 Raspberry Pi 카메라 모듈을 한 개씩 투입하면, 센서 감지 이후 검사·이송·분류를 자동 수행하고 검사 결과와 설비 동작을 같은 회차로 기록하는 시스템을 개발한다. AI 판정이 실제 검사 단계와 장비 동작에 반영되는 것이 목표다.

현재는 **최신 센서 스탑 타이밍 시험과 사용자 확인 결과를 기준으로 장비 검증·TOP YOLO 공동 작업을 진행하고, 팀원 제출물의 통합 차이를 검토하는 단계**다. 구체적인 타이밍 설정·측정값은 별도 기록한다. 예전D24 단일 센서 로그는 대체된 임시본이며 업로드 대기가 아니다. 정식 AUTO·MFC·AI·Flask/DB 통합이 완료된 상태가 아니다. 이 저장소는 기존 개인 프로젝트에서 필요한 자료를 선별한 새 팀 저장소이며 기존 개인 저장소의 원본·Git 이력은 변경하지 않았다.

## 김승환 Flask·DB 진행 — 2026-10-20

feature/flask에서 **Pi Flask → 우지훈 PC API → Pi MySQL**의 가상 회차 1 조회·웹 표시를 확인했다.
Flask와 MySQL은 Pi에서 실행하고 API의 Pi 이전은 다음 단계다.
[Flask 실행·현재 기능](server/flask_app/README.md) · [DB 9테이블·시험 자료](server/database/README.md) ·
[오늘 작업·검증/남은 일](server/flask_app/docs/WORK_SUMMARY_2026-10-20.md).
실제 검사 저장·전체 이력·통계·장비 통합 완료와 구분한다.

## 먼저 읽을 문서

**집에서 이어갈 때는 [집 인계·팀원 제출 현황과 논의할 사항](docs/HANDOFF.md)을 먼저 읽는다.** main 공통 기준과 각 feature의 고유 소스, 확인/미확인 범위를 구분해 정리했다.

1. [현재 진행 현황](PROJECT_STATUS.md): 실제 완료·시험·문제·다음 작업
2. [프로젝트 배경](docs/PROJECT_CONTEXT.md) / [범위·계획](docs/PROJECT_PLAN.md) / [결정 기록](docs/DECISIONS.md)
3. [팀원 커밋·푸시 / 팀장 PR·병합 절차](docs/GITHUB_WORKFLOW.md) / [역할·작업 보고·검토 기준](docs/TEAM_MANAGEMENT.md)
4. [공통 인터페이스](docs/INTERFACES.md) / [핀·전원·실측](docs/HARDWARE_LAYOUT.md) / [하드웨어 시험 기록](docs/HARDWARE_TEST_LOG.md)
5. [보존 수동 시험 코드·명령](arduino/bench/guide_belt_test/README.md) / [보조 가이드 기구](sorting/SORTING_MECHANISM.md)
6. [조민경 코드 인계](sorting/CODE_HANDOFF.md) / [보조 전용 단일 가이드 시험](sorting/bench/aux_guide_manual_test/README.md)
7. [TOP YOLO 자료 분석·LabelImg 라벨링 안내](docs/YOLO_LABELING_GUIDE.md)

## 검사와 6개 수거 경로

| 제품 | 상부 YOLO | 좌우 OpenCV | 정상 경로 |
| --- | --- | --- | --- |
| MCP3008 | 품종·라벨 누락 | 좌측·우측 핀 누락 | 메인 MCP 정상 서보 → 전용 상자 |
| Raspberry Pi 카메라 모듈 | 품종·렌즈 누락 | NOT_REQUIRED | 메인 카메라 정상 서보 → 전용 상자 |

정상 2경로 외에 HOLD 1경로, 불량 3경로가 있다. HOLD는 슈트를 거쳐 보조 정회전 끝단으로 수거한다. 불량 MCP_LABEL_MISSING / MCP_PIN_MISSING / CAM_LENS_MISSING은 보조 역회전 단일 가이드의 좌/우 분기와 끝단으로 수거하는 최신 우선안이다. **불량별 좌우 대응은 미정**이다. 총3서보(메인2+보조1) 우선안이며 상자는 고정한다.

HOLD는 품질 불확실 제품의 자동 처분이고 FAULT는 장비·통신·공정 오류다. 검사 PASS, 실제 배출 확인, DB·이미지 저장 완료는 따로 기록한다.

## 구성과 기술

| 실행 위치 | 역할·기술 | 확인 상태 |
| --- | --- | --- |
| Windows PC | C++ MFC 운전 관리자, Python YOLO/OpenCV, USB 카메라 3대 수집 | 역할 배치 기준. 실제 앱 연결·동시 촬영 성능 검증 필요 |
| Arduino Mega | C++·Servo, 센서·모터·서보, 전체 공정 상태 머신 | 수동 시험 코드 존재. AUTO 구현·센서 통합은 별도 |
| Raspberry Pi 5 | Flask 웹·MySQL, 최종 ASP.NET Core API 배치 예정 | feature/flask에서 Pi 웹·DB와 PC API 조회 확인. API Pi 이전·통계/알림·전체 통합은 후속 |

MFC는 작업·레시피·운전 요청을 관리하고 **MCU만 전체 공정 상태 전이와 출력 허용을 결정**한다. AI나 Flask가 모터를 독립적으로 구동하지 않는다. pc_bridge는 공통 연동 영역이며 별도 서비스를 반드시 만들기로 확정한 것이 아니다.

## 폴더와 담당

| 담당자 | 브랜치 | 영역 |
| --- | --- | --- |
| 이성민 | feature/arduino | arduino/, 전체 MCU·통합, tests/integration/ 공동 관리 |
| 양승희 | feature/mfc | mfc/ |
| 조민경 | feature/sorting | sorting/, 보조 기구·가이드·시험 자료 |
| 홍석민·이성민 공동 참여 | feature/yolo | vision/top_yolo/, 촬영/라벨링·학습 자료 공동 작업 |
| 우지훈 | feature/opencv | vision/camera/, vision/side_opencv/ |
| 김승환 | feature/flask | server/flask_app/, server/database/ |

pc_bridge/ 담당자는 관련 담당자가 합의한 뒤 지정한다. docs/INTERFACES.md는 영향을 받는 담당자의 합의 없이 변경하지 않는다.

## 실행 방법과 개발 규칙

실행 대상은 [센서2개 정지 타이밍 시험](arduino/bench/sensor_stop_timing_test/README.md)과 [보존된4서보 수동 시험](arduino/bench/guide_belt_test/README.md)이다. 새 타이밍 시험은 메인만 제어하며3서보·검사·연속AUTO는 아직 구현되지 않았다. Arduino IDE에서 Mega2560·실제 포트를 선택한다. 새 타이밍 시험은 기본Arduino만 사용하며 Servo는 기존4서보 시험에만 필요하다. 구형 가이드2=-1은 그대로 보존한다. 최신 단일 가이드에 맞춰 억지로 두 번째 핀을 채우지 않는다. 개인 Project2에는 D24 센서1개 로그 미커밋 수정이 별도로 있다. 이 작업에서는 업로드·실물 구동을 수행하지 않는다.

정식 앱의 실행 명령·의존성·설정 예시는 각 담당 폴더 README에 실제 구현 후 기록한다. 현재 README만 있는 영역을 구현 완료로 표시하지 않는다.

- 담당 기능을 모듈로 분리하고 다른 팀원이 재현할 실행 방법·필수 설정·검증 범위를 남긴다.
- **팀원:** 본인 feature에서 개발·검증 → 파일별 변경 확인 → commit/push → 브랜치·커밋·검증 결과 보고. PR 생성은 팀원의 필수 작업이 아니다.
- **팀장 이성민:** 담당 브랜치 검토 → 수정 필요 시 같은 브랜치에 수정·재푸시 요청 → 재검토 → 적합할 때 직접 PR 생성·최종 확인·main 병합. merge commit을 사용하고 feature는 유지한다. main 직접/강제 push와 검토 없는 일괄 병합은 하지 않는다.
- 다른 담당 영역 수정은 먼저 협의하고 사유·영향을 작업 보고에 남긴다. 팀장이 해당 내용을 PR에 반영한다. 공통 형식/DB 변경은 [변경 절차](docs/TEAM_MANAGEMENT.md)를 따른다.
- 수동 벤치 코드와 AUTO 구현을 분리하고 핀·전원은 실제 결선과 대조한다. 검사 회차 ID로 데이터를 연결하며 Flask 단절·저장 실패와 물리 처리를 구분한다.
- 비밀번호·토큰·개인 PC 경로·환경·빌드·운영 DB·대용량 데이터/모델은 제외한다. 설정 예시·의존성 목록·작은 테스트 자료·문서는 공유할 수 있다.

홍석민 GitHub 계정 hsm1824는 초대 수락·Write 권한을 확인했다. 이 권한은 담당 브랜치만의 접근 제한이 아니며 main 보호는 현재 미적용이다. 각자 담당 브랜치만 푸시하고 팀장만 PR·병합하는 팀 규칙을 따른다. 로컬 CLI 로그인만으로 다른 PC·클라우드의 접근이 자동 설정되지는 않는다. 현재 GitHub 설정의 실제 지원 범위와 초기 구축 상태는 [STATUS](PROJECT_STATUS.md)에 기록한다.

## 2026-10-19 최신 확인과 다음 작업

슈트 설치·메인→보조 실제 전달, 위쪽 IR 센서2개 제품 검출, 단일 가이드 좌/우 배출을 사용자가 확인했다. 각도·검증 경계는 [배치](docs/HARDWARE_LAYOUT.md), 실제 기록은 [로그](docs/HARDWARE_TEST_LOG.md)에 있다. 메인 서보1은 TOP 정상 카메라 즉시 배출, 서보2는 SIDE 이후 추가이송 정상MCP 배출이다.

**현재는 최신 센서 스탑 타이밍 시험 코드와 사용자 확인 결과를 기준으로 진행한다.** TOP/SIDE 지연·서보2 추가이송·정확도의 구체적인 수치/조건은 별도 기록한다. [Arduino 코드 분석/다음설계](docs/ARDUINO_NEXT_STEPS.md)와 [10월23일 첫시연 준비 시험계획](docs/HARDWARE_TEST_PLAN.md)을 먼저 본다. main을 공통 공유 기준으로 사용한다. 팀원은 본인 feature에 커밋·푸시·보고하고, 팀장 검토 후 PR·main 병합을 진행한다. 이번에는 팀장이 본인 변경의 main 반영과 전체 feature 최신화를 명시 위임했다.

홍석민의 feature/yolo에 학습 자료·모델 업로드(e145fa3)가 확인됐다. 이번 작업에서는 그 브랜치를 병합하거나 학습·추론·정확도·실물 통합을 검증하지 않았다. 현재 브랜치의 안내 폴더와 팀원의 원격 작업 상태를 구분한다.

## 보조 담당 코드 인계

사용자 요청으로 보조 벨트1대+단일 가이드1개 수동 시험 코드를 별도 분리하고 원본 코드 대응·명령·개발할 일을 정리했다. 메인·센서·AI·전체AUTO는 제어하지 않는다. 실제 신호 핀은 -1 미설정이며 컴파일/호스트 검증과 실물 미검증을 구분한다. 상세는 위 인계 문서를 따른다. 인계 코드·사용법·호스트 시험을 이번 사용자 승인 공유 범위에 포함한다. 로컬 tmp의 ZIP·라벨링 연습 사진은 Git 공유 대상에서 제외한다.

## 팀원이 지금까지 한 작업을 전달하는 방법

| 담당자 | 전용 브랜치 | 올릴 위치·내용 |
| --- | --- | --- |
| 조민경 | feature/sorting | sorting/: 보조 벨트·단일 가이드 코드, 별도 시험, 실제 핀/각도/조건·결과와 README |
| 김승환 | feature/flask | server/flask_app/: Flask/API·웹·의존성·실행법, server/database/: 스키마·SQL·가상 시험 자료 |

초대 수락 → 팀 저장소 clone → 본인 브랜치 선택 → 담당 폴더에 필요한 파일/실행법 반영 → 변경 파일별 검토 → commit/push → 브랜치 주소·커밋·변경·실제 검증/미검증·문제 보고 순서다. 팀원은 PR 생성·main 병합을 하지 않는다. 비밀번호/토큰·실제 .env·가상환경·빌드·운영 DB는 올리지 않는다. 다른 담당 영역·공통 계약 변경은 먼저 협의한다.

원격 브랜치가 최신화되어도 팀원 PC의 미커밋 파일은 자동 변경되지 않는다. 본인 변경을 보존·커밋한 뒤 `git fetch origin`과 본인 브랜치의 `git pull --ff-only`로 받는다. 실패/충돌 시 강제 초기화·force push 대신 팀장에게 현재 상태를 전달한다. 사용자 보고상 조민경·김승환은 초대했으며 계정별 수락/권한·PC 실행은 별도 확인 사항이다.

## 집에서 확인할 팀원 작업

TOP YOLO 원본은 feature/yolo, 새 Flask 웹/API·MySQL9테이블 초안은 feature/flask, C++ 측면/상부 수집·ASP.NET API 제출물은 feature/opencv에 있다. 이번 main은 코드 구조·학습 기록·담당 검증 보고·팀 규약 차이와 직접 소스 링크를 [HANDOFF](docs/HANDOFF.md)에 공유한다. 팀원 고유 기능의 main 병합 승인과 공통 문서 최신화는 구분한다. 미제출 작업은 담당자의 개인 진행이 없다고 단정하지 않는다.

</details>

</details>
