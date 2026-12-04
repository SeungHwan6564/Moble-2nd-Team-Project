# 최신 팀원 코드 결합·장비 없는 검증 완료 보고

마지막 갱신: 2026-10-23 00:01 KST. **최신 PC 소프트웨어 후보 결합·빌드·로컬 회귀 완료. 실제 장비 시험은 진행하지 않았다.**

## A. 최신 원격 팀원 코드

최초 조회 후 격리된 원격 객체 캐시에서 고정 커밋의 원문과 문서를 읽었다. 원본 작업 영역에서 fetch/checkout/reset/merge하지 않았다. 아래는 이번 검증 대상으로 고정한 커밋이며 마지막 원격 재조회 근거는 build/verification/latest-remote-final.txt에 별도 보존한다.

| 브랜치 | 이번 원격 HEAD | 커밋 시각 |
| --- | --- | --- |
| main | `5095e91be53d7e2912d2ae5dc7c1806c77229f86` | 2026-10-20T21:23:21+09:00 |
| feature/mfc | `4758be3c22d664cb00632578b6616f0066e1a565` | 2026-10-22T01:53:57+09:00 |
| feature/opencv | `965ead383e7787ddceb63eb2d5b8c96c2200981e` | 2026-10-22T23:21:37+09:00 |
| feature/flask | `492201710545982f9e805589c6ebebd7502d5f4c` | 2026-10-22T23:22:42+09:00 |
| feature/yolo | `46fd5950256342554a413726f8d44ff1d4965cd7` | 2026-10-21T14:31:45+09:00 |
| feature/arduino | `5095e91be53d7e2912d2ae5dc7c1806c77229f86` | 2026-10-20T21:23:21+09:00 |
| feature/sorting | `5095e91be53d7e2912d2ae5dc7c1806c77229f86` | 2026-10-20T21:23:21+09:00 |

- **양승희/MFC:** 최신4758be3은 기존 통합 기준과 동일하다. 이후 새 원격 변경이 없으므로 통째 덮어쓰거나 기존 통합 연결을 다시 작성하지 않았다.
- **우지훈/API:** 기존fefa284 이후965ead3의 이력 검색/페이지·CSV, 기간 통계, 품질 계산/알림/조치, 선택적 주기 평가, 결과 Mapper/DEMO 분리와 Service/Repository 책임 정리를 반영했다. 기존 업로드·중복 방지·작업·이미지 계약은 유지한다. 카메라/SIDE 알고리즘 변경은 이번 원격 차이에 없었다.
- **김승환/Flask:** 기존3f4ea44 이후4922017까지의 조회 화면·실제 이력/CSV·기간 통계·품질 조회·사진 재조회·오류 처리·사무실 UI를 반영했다. 첫 화면은 검사 이력, 현황은 /overview다. 저장/알림 조치/장비 제어는 웹에 추가하지 않았다.
- **홍석민/YOLO:** 원격46fd595 유지. 고정 ONNX/qualified-v2 및 기존 판정 알고리즘을 변경하지 않았다.
- **Arduino/보조/main:** 원격5095e91을 조회했지만 현재 실제 v0.3 참조를 이 원격의 과거 Arduino 파일로 교체하지 않았다.

## B. 최종 후보와 원본 보존

- 새 후보 폴더: `final-integration-latest-20261022`. 기존 폴더와 같은 tmp 부모 아래에 있다.
- 출처: 기존 `codex/final-integration / 4758be3`의 **실제 추적·미추적636파일** 복사. 새 HEAD만 체크아웃한 폴더가 아니다.
- 이 후보는 독립 소스 복사본이다. 새 개발 브랜치/커밋/병합을 만들지 않았다. build/verification/upstream.git은 원격 소스 확보만을 위한 별도 로컬 캐시다.
- 기존 통합본636파일의 해시 및 원본 Git 상태가 유지됐는지 최종 대조했다. 기존 팀원 작업 폴더/브랜치도 수정하지 않았다.
- 원래 Git 미추적 소스·설정·시험·문서를 포함했다. 무차별 복사하지 않은 ignored 경로4894개의 목록은 로컬 previous-ignored-inventory.json에 기록했다. 운영 DB/이미지 outbox·개인 환경/비밀번호·빌드 캐시는 새 후보의 실행 환경으로 복사하지 않았다.
- 예외적으로 기존 혼합 회귀에 필요한 원본 LEFT/RIGHT 사진2장만 해시를 대조해 tests/fixtures/mixed_saved_frames에 포함했다. 원래 Git 제외 build에만 있던 의존성을 명시 시험 자료로 보존한 것이다.
- 기존 빌드3종 해시·설치된 VS2022/MSVC v143·OpenCV4.13·dotnet10.0.301/MySQL8.2/Python3.12.14/Node24.19.0 정보는 LATEST_TEAM_PREVIOUS_BUILD_20261022.json에 기록했다. 기존 Python 의존성을 읽어 사용했으며 새 도구를 설치하지 않았다.

## C. 실제 결합·충돌 해결

### 실제 반영

API44항목·Flask53항목, 총97항목을 반영했다. 그중70추가·26수정·클래스 분리1이다. 전체 파일/담당자/전후 해시는 [파일 목록](LATEST_TEAM_FILE_LIST_20261022.md)과 JSON 명세에 있다.

각 변경 파일을 담당 기준 커밋·기존 실제 통합 파일·최신 원격 파일로 비교했다. 최신 변경96개는 기존 통합 쪽에서 같은 기준 원문을 유지하던 파일이어서 이중 수정 충돌이 없었다. 줄바꿈 LF/CRLF 차이는 별도 해시로 기록했다. 양쪽이 같은 함수를 수정해 수동으로 결합한 제품 파일은 없다.

| 파일/함수 | 처리·이유 |
| --- | --- |
| API Program.cs | History/Statistics/Mapper/Demo/Quality Service·Repository 및 선택적 worker를 일관된 최신 버전으로 등록 |
| MfcController와 InspectionResultMapper.FromDatabase | 기존 latest/특정 회차/이미지 주소·JSON 계약을 유지하며 실제 변환 책임 분리 |
| MfcDemoService | 기존 DEMO 생성 기능 보존. 운영에서 자동 활성화하지 않음 |
| 기존 MfcInspectionService | 담당자 책임 분리에 따라 활성 클래스는 Mapper/Demo로 대체. 원문은 원본 영역/로컬 이전 소스 보존. 기능 삭제가 아님 |
| WorkOrderService.StartAsync/FinishAsync 및 WorkOrderRepository | 중복 요청·현재 작업·잠금/커밋을 유지한 담당자 책임 분리를 전체 적용 |
| PassageHistoryService.ListAsync/Csv, PeriodStatisticsService.ReadAsync | 실제 DB 회차·출처·품종·한국 날짜·페이지/CSV·기간 집계 연결 |
| QualityService/QualityRepository/QualityMonitorWorker | 최신 품질 계산/알림/조치 코드 반영. 운영 기본 비활성 및 TEMPORARY 기준 유지 |
| Flask api_web/api_client·history/statistics/quality 계약 모듈 | API GET만 사용. DB 직접 쓰기 없이 최신 목록·CSV·통계·품질·이미지 연결 |
| Flask 템플릿/CSS/JS | 최신 메뉴·이력 첫 화면·수동 갱신·이미지 표시/오류·통계 표시 유지 |

### 보존한 기존 통합 기능

MFC 제품 코드·PC 비전·YOLO/OpenCV·CameraFresh·Serial 단일 소유·회차/요청/검사 UUID/작업 ID·STOP 우선/늦은 결과 폐기·SESSION/HOME/START/PING/복구·중복 검사 차단을 유지했다. 제품마다 레시피를 다시 고르지 않는 혼합 자동 인식도 그대로다. MIXED_AUTO@qualified-v2 한 작업 아래 실제 TOP 품종에 따라 CAM_TOP/MCP_TOP_SIDE를 고정한다.

라벨 불량 SIDE 필수·라벨 경로 고정·라벨/핀 원인 보존은 v0.3 참조와 모의 시나리오에서 유지된다. 라벨 DEFECT+SIDE HOLD의 미확정 최종 저장 차단을 임의로 제거하지 않았다. UNKNOWN에 임의 품종/작업을 부여하지 않고 검사 실행 오류를 품질 HOLD로 바꾸지 않았다.

DB schema.sql은 원본과 해시가 같다. 신규 DB 마이그레이션·AI 판정 기준·모델·OpenCV 알고리즘 변경은 없다. 품질 기본3%/5%·최근60분·최소100개는 담당자 TEMPORARY 설정이며 운영 확정 정책으로 선언하지 않는다. 실제 검증에서는 새 전용 DB에만 명시 적용했고 주기 자동 평가는 끄고 GET 계약을 대조했다. 운영 활성화는 하지 않았다.

### 분류와 남는 경계

- A/B: 최신 API/Flask 추가 기능·문서는 원격 원문 그대로 반영 가능했다.
- C: 같은 제품 함수를 양쪽에서 다르게 고친 충돌은 발견되지 않았다.
- D: 원본 측면 시험 사진의 명시 포함과 새 검증기의 응답 변환/시험 설정만 보완했다.
- E: 조민경 ESTOP ZIP을 기존 v0.3으로 합치는 일은 펌웨어/정책 변경이라 이번에 적용하지 않았다. 별도 검토·승인이 필요하다.
- F: 최신 API/Flask는 이번 장비 없는 검증에서 보류할 제품 코드 오류가 남지 않았다. 아래 기존 미완성 기능과 물리 실패는 별개다.

## D. 이번 후보에서 실제 실행한 빌드·검증

| 검증 | 이번 결과 | 실제 범위 |
| --- | --- | --- |
| MFC x64 통합 Release/Debug | 모두 성공 | 실제 컴파일, COM/장비 미개방 |
| 일반 MFC x64 Release | 성공 | EnablePcIntegration=false, 별도 출력 |
| PC 비전 Debug/Release | 각43 통과 | 고정 ONNX·저장 사진/합성 SIDE |
| 기존 MFC/비전/Serial | 111 통과 | 기반94 포함, MemoryChannel |
| 기존 화면 회귀 | 41개 실패0 | 숨김 MFC, 실제 장비 없음 |
| SESSION/HOME/START/PING/STOP/복구 | 113 assertion 통과 | 모의 Serial/실제 프로토콜 형식 |
| 작업·레시피 단위/오류 HTTP | 46 / 11 통과 | 모의 API와 loopback HTTP |
| CameraFresh/STATUS 원자 반영 | 44 / 401 assertion 통과 | 저장 영상/모의 프레임·MemoryChannel |
| 특정 DB 회차 조회 경계 | 81 assertion 통과 | 자체 loopback HTTP |
| 혼합 카메라→MCP→카메라→MCP | 87 assertion 통과 | 같은 모의 작업/세션·실제 ONNX/기존 OpenCV·모의 MCU |
| 실제 v0.3 참조 host | 13 시나리오 통과 | 혼합4회차·불량/HOLD/복수 불량·실행 오류/STOP, 센서/구동은 모의 |
| API Release | 경고0·오류0 | 실제 빌드 |
| API 변환/품질 계약 | 19 / 23 통과 | 계약·계산 시험 |
| 기존 API HTTP | 133건 통과 | 전용 loopback API |
| 최신 API MySQL/이력/통계/품질 | 192건 통과 | 새 전용 MySQL/HTTP, 자체 프로세스/데이터 정리 |
| Flask Python / JavaScript | 238 / 23 통과 | 웹/계약·사진/그래프·갱신 동작 |
| 실제 로컬 저장·MFC·Flask 기본 대조 | 49개 통과 | 기존 PC48·MFC123·실제 작업87 및 숨김 작업UI10 포함 관계 주의 |
| 실제 로컬 혼합4회차 저장 | 92 assertion 통과 | 한 시험 작업1에 두 품종, DB 회차 [4, 5, 6, 7] |
| 최신 Flask 이력/CSV/통계/품질/PNG 공동 대조 | 43개 통과 | API·SQL·Flask 값/원본 PNG 바이트까지 확인 |
| 전용 DB/API 정리 | 성공 | 소유 프로세스 종료·시험 DB 포트 닫힘 확인 |

횟수는 서로 포함되므로 합산해 독립 시나리오 수로 표현하지 않는다. 원격 팀원 보고의 367건/238건 등을 그대로 재검증 완료로 옮긴 것이 아니라 이번 후보에서 실제 실행한 로그를 위 표에 기록했다.

최종 저장 영수증: `build/stack-fixtures/b40c2a8604c7486399ce7b8a95b946bc/result.json`. 전체 결과 인덱스는 build/verification/latest-final-summary.json이다. 새 DB에만 작업/검사를 생성했고 운영 작업3·운영 검사/이미지·Pi는 바꾸지 않았다. 혼합 검사 UUID와 DB 회차를 구분하고 MFC 특정 회차 조회·Flask 동일 회차·8채널 PNG의 동결 원본/API/Flask 바이트 일치를 확인했다. 최신 이력 총수·두 품종 통계는 SQL과, CSV는 API/Flask 바이트와 대조했다.

### 발견·해결한 검증 환경 문제

1. 새 후보의 build 캐시 제외로 기존 LEFT/RIGHT 실제 시험 사진도 빠져 혼합 시험이 중단됐고, wire 산출물을 읽는 MCU 시험도 이어서 중단됐다. 원본2장 해시를 확인해 명시 시험 자료로 포함하고 실행 CMD에서 준비하도록 보완했다. 두 시험 재검증 성공. 제품 알고리즘/시험 PASS 조건은 변경하지 않았다.
2. 새 공동 검증기가 Flask 통계의 화면용 totals/devices 변환을 API의 counts/components와 동일한 키로 가정했다. 기존 계약을 읽고 시험기만 정확한 매핑으로 고쳤다.
3. 전용 API를 새 datadir 작업 폴더에서 실행해 appsettings의 품질 설정이 자동 로드되지 않았다. 시험 실행 인수에 기존 TEMPORARY 값을 명시했다. 정책 검증을 약화하거나 운영 설정을 고치지 않았다.

처음 실패 로그는 latest-mixed-auto.log/mixed-mcu-v03.log 및 latest-full-stack-initial.log/latest-full-stack-recheck.log에 남긴다. 최종 성공 로그는 각 recheck 및 latest-full-stack-final.log다. 최종 판정과 처음 실패 이력을 구분한다.

## E. 실제 장비 시험 준비 판단과 남은 문제

**최신 PC 소프트웨어의 장비 없는 검증은 완료했다. 다음 실물 단계는 별도 승인 후 진행하며, 현재 상태에서 전체 설비 준비 완료로 선언하지 않는다.**

1. **Arduino/ESTOP 버전 결합은 미완료:** 조민경 ZIP은 D26 NC 정지 입력이 있는 v0.2이며 DEFAULT_LABEL_DIRECT=true다. 이전 v0.3 참조는 라벨 SIDE 필수/경로 고정 변경이 있지만 D26 ESTOP 추가가 없다. ZIP의 SIDE 생략 기본값으로 교체하지 않았다. 앞으로 두 요구를 합치는 펌웨어 변경은 별도 승인 대상이다. 현재 Mega 실탑재/NC 입력은 이번에 조회하지 않았다.
2. **조민경 보고와 이번 확인 구분:** 보고서는 해당 담당 시험에서 NC_OPEN 문제 해결·정지/복구 성공을 기재한다. 이번 AI가 현 장비의 버튼 배선/입력 정상·물리 정지를 재확인한 것은 아니다. 소프트웨어 버튼은 외부 전원 차단 회로가 아니다.
3. **보조 가이드 실제 미동작:** 직전 라벨 불량 DB7은 검사/저장 성공이지만 서보3이 중앙에서 무음으로 남아 물리 배출 실패했다. 전압 측정 어려움/접촉 재확인 제안 이후 결과가 제공되지 않아 해결로 기록하지 않는다. 이번 PC 결합으로 고쳐졌다고 주장하지 않는다.
4. **정상 MCP S2 배출 보정:** 앞선 정상 혼합 수거 성공 이력과 마지막 반복의 아슬아슬한 배출 실패를 함께 유지한다. 사용자가 ms 보정을 미뤘으며 이번에 설정/펌웨어를 바꾸지 않았다.
5. **MFC 품질 알림 서버 동기화:** 최신 MFC 알람 화면의 확인/조치는 로컬 기록이다. 실제 quality GET 수신·서버 ACK/RESOLVE 송신까지 연결돼 있지 않다. API·Flask 조회/알림 코드를 반영했다고 MFC 원격 조치 완료로 표시하지 않는다. 양승희·우지훈 공동 후속이다.
6. **카메라 USB 재연결:** 분리 감지/Fresh 차단은 보존했지만 재삽입 자동 복구는 기존처럼 미지원이며 앱 재실행 운영이다. 새 후보의 실제3카메라 성능·장시간 부하·실물 STOP/단절/복구는 이번에 시험하지 않았다.
7. **품질 미확정:** 라벨 DEFECT+SIDE HOLD 최종 저장 정책은 기존 차단을 유지한다. 운영 품질 감시 임계값/공정명과 물리 배출 확인 계수도 별도 결정/구현 범위다.

실물 전에는 이 후보의 새 실행 파일/명시 설정을 선택하고, 장비의 실제 펌웨어·NC 안전 입력·가이드 상태 및 운영 API 버전을 확인해야 한다. 기존 작업/레시피를 제품마다 새로 선택하지 않는다. 이후 비구동 COM→정상 두 품종/혼합→DB/이미지→불량/HOLD/STOP의 통합 단계로 진행하며 이미 완료한 개별 시험을 처음부터 다시 요구하지 않는다. 이번에는 새 실행 파일을 실제 장비에 연결하지 않았다.

## 출력·재현 및 담당 검토 초안

- 통합 실행 파일: `mfc/x64/Release/ManufacturingHMI.exe`, Debug도 동일 구성 하위 폴더.
- 일반 MFC: `build/standalone/Release/ManufacturingHMI.exe`. 통합 실물 시험용과 구분.
- API: `server/api/build/bin/Release/net8.0/Manufacturing.Server.dll`.
- [전체 파일 목록](LATEST_TEAM_FILE_LIST_20261022.md), [양승희 초안](LATEST_TEAM_REVIEW_MFC_20261022.md), [우지훈 초안](LATEST_TEAM_REVIEW_API_20261022.md), [김승환 초안](LATEST_TEAM_REVIEW_FLASK_20261022.md), [조민경 ZIP 검토](LATEST_TEAM_ESTOP_REVIEW_20261022.md).
- 일반 빌드/회귀는 integration/pc/build.ps1, tests/integration/run_pc_mfc_checks.ps1 및 기존 FINAL-02/02.5/03 시험을 사용한다. 혼합 CMD는 포함된 원본2장을 자동 준비한다.
- 최신 실제 저장 공동 시험: `python integration/pc/tests/run_storage_stack.py --mixed-auto --final025 --latest-team` (빌드된 시험 실행 파일/기존 Python·MySQL 의존성 필요). loopback 새 시험 DB만 사용한다.

보고서는 초안만 작성했다. 팀원에게 전송하거나 원격에 게시하지 않았다. Git stage/commit/push/PR/main 병합·원본 덮어쓰기·Mega/구동/업로드·운영 DB 쓰기·Pi 배포를 하지 않았다.
