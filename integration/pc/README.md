# 2026-10-24 — 기존 고해상도·핀 전송과3·4번 결합

카메라 원본 TOP/RIGHT1600×1200·LEFT1280×960(모두4:3·MJPEG·30fps 요청)→검사용640×480→TOP/측면4:3 검출 이미지→MFC Reply PNG 및 submission의 같은 전송 PNG로 연결한다. UNKNOWN도 유효 작업에 TOP HOLD+사진으로 저장하며, DEFECT+HOLD는 기존 본인 브랜치처럼 DEFECT 우선 저장한다. MCU 명령·단일 소유·STOP·회차/작업 문맥은 유지한다. [결합 상세·검증](../../docs/COMBINED_234_RELEASE_20261024.md).

Windows 검사 PC에서 실행한다. MFC/실제 ONNX/loopback API·임시DB·저장 사진으로 검증했고 실제 카메라·COM을 열지 않았다. 새 checkout 시험은 개인 사진 없이 합성으로 가능하며 저장 사진은 별도 선택 인수다.

## 2026-10-24 MFC 결합 후보

[이번 보고](../../docs/MFC_MERGE_REPORT_20261024.md) 기준으로 저장 복원 접점만 결합했다. 기존 촬영640×480·혼합/보류 판정·알고리즘을 유지한다. 원문/작업/목적지 보호·재시도/Windows 이동 검증 완료, 운영 전송은 미실행이다.

# 현재 수정 경로 — 2026-10-23

실제 통합 프로그램이 사용하는 YOLO·OpenCV·카메라 소스는 [`vision/runtime/`](../../vision/runtime/)이다. 이 폴더의 `CMakeLists.txt`가 그 소스를 빌드하며, `vision/top_yolo/opencv_memory_api/`는 이동 안내만 남긴다. 과거 독립 카메라·측면 검사 원본은 [`archive/standalone/vision/`](../../archive/standalone/vision/)에 보존한다. 보존본을 수정해도 현재 MFC 실행에는 반영되지 않는다. 아래 날짜별 완료·미실행 설명은 기존 이력이며, 이 경로 정리로 알고리즘·모델·통신 계약을 변경하지 않았다.

# 현재 후보 — UI·준비·복구 결합 (2026-10-23)

[쉬운 사용 설명서](../../docs/MFC_쉬운_사용설명서_20261023.md)와 [이번 통합 보고](../../docs/UI_MCU_INTEGRATION_20261023.md)를 우선 읽는다. 최신 ZIP UI+환경/품질 기능, 기존 PC 비전/저장/단일 Serial을 유지한다. 일반 조작은 운전 준비·비움 확인/다음 검사·오류 복구로 묶고 8개 명령은 상세 MCU 점검에 보존한다. 실제 장비는 이번에 연결하지 않았다. 아래 FINAL 단계의 승인 대기·미연결 문구는 당시 이력이다.

# 최종 PC 통합 — FINAL-02.5 완료

[현재 전체 보고](../../docs/FINAL025_REPORT_20261022.md) · [변경/해시](../../docs/FINAL025_SOURCES.json) · [담당 검토 초안](../../docs/FINAL025_REVIEW_DRAFT.md)

- 기존 작업·레시피 창에서 API current 조회/작업 시작/종료를 연결함. 서버 ID/상태와 로컬 초안을 구분함. 시작/종료는 MCU 구동 명령이 아님.
- 명시 목록은 config/work_recipes.ini. 서버 recipe_version과 local ID@version의 일치를 확인하고 TOP/SIDE 회차에 고정함. 실제 모델/기준이 다르면 운전 차단.
- MFC는 예전 INI WorkOrderId를 무시함. 실제 WorkOrders 반환 ID와 그 API 원점을 사용하며 ApiEnabled/ApiMode의 명시 저장 설정은 유지함.
- 기존 FINAL-02 MCU 준비·STOP·복구, 카메라/검사 소유권 제한 유지. API 실패/만료 후 이전 작업 유효성 재사용 금지.
- 기존 outbox의 work_binding.json에 작업 ID/검사·업로드 UUID/MCU 식별자/token/버전을 보존함. 서버 DTO/스키마에 새 필드를 만든 것이 아님.
- 새 회귀: tests/integration/run_final025_checks.cmd, tests/integration/run_final025_mock_api.py, integration/pc/tests/run_storage_stack.py --final025. 전용 시험 DB만 사용. 실제 Mega/카메라/운영 DB 쓰기는 별도 승인 대상.

Mega는 현재 다른 사람이 사용 중이고 FINAL-03은 시작하지 않았다. 아래 FINAL-01/02 실행/미연결 안내는 이전 이력이다.

# 최종 PC 통합 구성 — FINAL-02 소프트웨어 완료

최신 MFC `4758be3`와 FINAL-01 비전/API/MySQL/Flask 구성을 유지하며 Mega v0.3 운전 명령을 기존 MFC에 연결했다. **현재 실제 COM·구동은 미실행이며 Mega는 다른 사람이 사용 중이다.**

[FINAL-02 보고](../../docs/FINAL02_REPORT_20261022.md) · [파일/함수](../../docs/FINAL02_CHANGE_INDEX.md) · [프로토콜/복구](../../docs/FINAL02_PROTOCOL_V03.md) · [양승희 초안](../../docs/FINAL02_REVIEW_DRAFT.md)

- 기존 Serial 카드의 세션/HOME/BENCH/LIVE/비움/복구/회차정리 버튼과 기존 시작/정지 버튼을 사용한다. MCU 상태/세션·준비·PING 및 기존 작업/레시피·카메라/검사 소유권이 맞아야 실제 START를 요청한다.
- 재연결로 STOP 잠금을 해제하지 않는다. 명시 CLEAR 송신/응답/IDLE/출력 보고가 필요하다. RESUME만으로 재출발하지 않는다.
- 실제 API 작업/레시피 바인딩은 기존 미완료 항목이다. 시험 fixture를 실제 준비 완료로 해석하지 않는다.
- 장비 없는 새 회귀: `cmd.exe /d /c tests\integration\run_final02_checks.cmd`. MemoryChannel113 assertion이며 MCU 실행 아님. 기존 MFC/PC/저장 회귀 명령도 아래에 유지한다.
- 실제 포트/촬영/운영 저장·펌웨어 업로드·FINAL-03은 사용자 별도 지시 전 시작하지 않는다. FINAL-01~05 로컬 미커밋 통합 방침 유지.

아래 FINAL-01 설명은 당시 구성/검증 이력이다. 그중 Serial 허용 명령·재연결 잠금·운전 연결의 현재 상태는 위 FINAL-02 보고가 우선한다.

# 최종 PC 통합 구성 — FINAL-01

최신 MFC `4758be3`의 비전 연결을 유지하고 기존 PC 통합본의 ASP.NET API·MySQL·Flask 저장/조회 소스를 결합했다. 현재 **FINAL-01 완료, FINAL-02 승인 대기**다. 실제 운전 명령 연결·장비 시험·운영 저장은 아직 진행하지 않는다.

[완료 보고](../../docs/FINAL01_REPORT_20261022.md) · [전체 출처](../../docs/FINAL01_SOURCES.json) · [담당 검토 초안](../../docs/FINAL01_REVIEW_DRAFT.md)

## 최종 실행 구성과 보존한 기능

- MFC: 기존 화면·작업·레시피·알람, currentInspection, 검사 중복 방지, STOP 우선/늦은 결과 차단 유지.
- 검사: IntegrationPipeline·CVisionIntegration, 기존 TOP YOLO·SIDE OpenCV·카메라 관리 소스 유지.
- 모델: `assets/top_yolo_46fd595.onnx`, qualified-v2. 기존 학습/내보내기 파일을 교체하지 않음.
- API/MySQL/Flask: 최신 기존 소스를 반영. DB 접근은 API 경유이며 기존 SQLite 초안으로 되돌리지 않음.
- 이력: Start(base)의 latest 조회 유지. Start(base, positive DB passage ID)로 특정 회차 조회 가능. 잘못된 회차는 표시/이미지 요청 전에 거부함.
- Serial: MFC 단일 소유. 일반 송신은 STATUS/HELP/STOP, 유효 INSPECT에 묶인 TOP_RESULT/SIDE_RESULT/INSPECT_ERROR 접점 유지.
- 실제 SESSION·HOME·START·MODE/PING·명시 복구는 FINAL-02 과제임. START 차단을 제거하지 않았음.

기본 설정은 Enabled=0, ApiEnabled=0이다. 실제 카메라·COM·운영 API를 자동 활성화하지 않는다. 현재 Disconnect의 송신 잠금 초기화와 MCU 명시 복구의 연결도 FINAL-02에서 다룬다. 이번에 이 동작을 변경하거나 해결했다고 주장하지 않는다.

## 빌드와 장비 없는 회귀

VS2022 v143/MFC·Windows SDK·OpenCV4.13.0을 사용한다. 새 패키지·프레임워크 설치는 하지 않았다. 저장소 루트에서 실행한다.

```powershell
./integration/pc/build.ps1 -Configuration Release -OpenCvRoot C:/opencv/build
./integration/pc/build.ps1 -Configuration Debug -OpenCvRoot C:/opencv/build
./tests/integration/run_pc_mfc_checks.ps1 -SkipBuild
cmd.exe /d /c tests\integration\run_inspection_reader_checks.cmd
python tests/integration/run_inspection_reader_checks.py
```

Release/Debug는 CMake 캐시를 공유하므로 순서대로 빌드한다. 빌드가 실제 MFC UI·COM·카메라를 실행하지 않는다. 회귀 시험은 MemoryChannel·저장사진·합성 SIDE·숨김 MFC 및 자체 loopback HTTP를 쓴다. 결과는 `build/verification`에 남긴다.

통합 출력:

- `mfc/x64/Release/ManufacturingHMI.exe`
- `mfc/x64/Debug/ManufacturingHMI.exe`
- 일반 MFC 호환성 검증 출력은 별도 `build/standalone/Release/ManufacturingHMI.exe`임.

위 실행 파일은 빌드 산출물이다. 이 단계에서 실제 장비 연결을 시작하지 않는다.

## API와 저장 통합 재검증

기존 설치 dotnet10.0.301로 net8.0을 빌드했다. `server/api/global.json`의9.0.316은 보존했으므로 **저장소 루트에서** 다음 명령을 사용한다.

```powershell
dotnet build server/api/src/Manufacturing.Server/Manufacturing.Server.csproj --configuration Release --disable-build-servers -p:NuGetAudit=false
```

Flask/pytest와 MySQL8.2 기존 로컬 시험 의존성이 필요하다. 이번 실행에서는 설치 없이 기존 `pc_integration_20261021/python-deps`를 PYTHONPATH로 지정했고 PYTHONDONTWRITEBYTECODE=1을 사용했다. Python 명령은 해당 의존성이 준비된 동일 환경에서 실행한다. 기존 도구 경로·환경은 `build/verification/final01-summary.json`에 기록한다.

```powershell
python -m pytest server/flask_app/tests_api -q
python server/api/검증/submission_api_checks.py --regression
python server/api/검증/submission_mysql_checks.py
python integration/pc/tests/run_storage_stack.py
```

`run_storage_stack.py`는 이 작업 영역 안의 새 데이터 디렉터리와 빈 loopback 포트로 자체 MySQL/API를 시작한다. 실제 포트·datadir를 확인한 후에만 그 전용 DB에 schema.sql을 적용한다. C++ 전송·중복 전송·MFC 특정 회차/이미지·Flask 조회를 확인하고 자신이 시작한 프로세스만 종료한다. 운영 주소·Pi·기존 DB에 접속하는 시험이 아니다.

원본 보존 재확인:

```powershell
python tests/integration/final01_sources.py verify
```

이는 FINAL-01 기준 대조다. FINAL-02 승인으로 코드가 바뀐 후에도 같은 기준을 무조건 적용하지 않고 단계별 승인 변경 목록을 구분해야 한다. capture/assemble 재실행으로 기존 증거를 덮어쓰지 않는다.

## 후속 단계와 Git 전략

FINAL-02 명령/상태 연결 → FINAL-03 실제 AI·Mega 공정 → FINAL-04 운영 저장·조회 → FINAL-05 불량/HOLD/오류/복구 검증 순서다. 다음 단계는 사용자 승인 후 시작한다. 완료된 Arduino·카메라 개별 시험을 처음부터 되풀이하지 않는다.

FINAL-01~05는 `codex/final-integration` 로컬 영역에 미커밋으로 이어간다. 원본 담당자 영역을 보존하고 최종 전체 diff·산출물·민감 설정 검토와 사용자 별도 승인 전 GitHub 게시를 하지 않는다.
