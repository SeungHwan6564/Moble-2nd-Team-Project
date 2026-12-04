# MFC 현재 검사 자동 전환·UNKNOWN 보류 저장

2026-10-24 / 기준 main `2610adc47daebb3d1d3cf3877c6dc1675e65d40e`

## 변경 범위

### 3. 새 검사 시작 시 현재 검사로 전환

과거 회차를 보고 있어도 새 유효 검사 회차가 시작되면 현재 검사로 전환한다. 완료를 기다리지 않고 검사 중 상태부터 표시하며, 이전 회차 사진을 재사용하지 않는다.

전환 기준은 연결 세대·MCU 세션·회차다. 같은 회차의 주기 갱신이나 늦게 도착한 DB 조회 응답은 현재 검사를 덮어쓰지 않는다. 새 검사 시작 후 사용자가 다시 과거 회차를 선택하면 다음 새 회차까지 해당 조회를 유지한다. 화면 전환은 검사 재실행·MCU 명령·DB 저장을 발생시키지 않는다.

### 4. 제품 미인식도 사진·회차로 보존

| 위치 | 제품 종류 | 최종 판정 |
| --- | --- | --- |
| 검사 전송·API 응답 | `UNKNOWN` | `HOLD` |
| 기존 DB 원시 값 | `UNKNOWN` | `UNDECIDABLE` |
| MFC·Flask 표시 | 보류 | 보류 |

기존 DB의 품질 판정 코드는 OK/NG/UNDECIDABLE이므로 HOLD 문자열을 DB 열에 새로 넣지 않는다. 기존 변환 규칙을 사용하며 **테이블·컬럼·제약 변경은 없다.**

- TOP 미인식이 HOLD로 완료되면 촬영 TOP PNG를 기존 저장 API로 전송한다.
- 촬영하지 않은 LEFT/RIGHT는 `NOT_REQUIRED`다. 사진이나 검사 결과를 가상으로 만들지 않는다.
- 실제 유효 작업 번호·검사 UUID·전송 UUID와 기존 재전송/409 충돌 규칙을 유지한다. 작업 번호가 없거나 종료된 작업이면 계속 저장을 거부한다.
- 제품 미인식에 PASS/DEFECT를 보내거나 측면 판정을 붙이는 잘못된 요청은 거부한다.
- 최근50건·최신1건·특정 회차·기간 이력·CSV에서 UNKNOWN을 처리한다. MFC 응답 파서도 UNKNOWN과 TOP-only 구성에 대응한다.
- Flask의 전체·일별 수량에는 미인식 보류가 별도 UNKNOWN 그룹으로 포함된다. 확정 품종의 불량률 분모에는 섞지 않는다. 최대31일×3그룹=93행을 처리한다.
- 새 보류 사유 표시 UI는 추가하지 않는다. 기존 계약이 요구하는 내부 사유 값은 유지한다.

## 주요 파일

- MFC 자동 전환: `mfc/ManufacturingHMI/Dialogs/CMonitoringDlg.h/.cpp`
- 실제 검사·전송: `integration/pc/src/IntegrationPipeline.cpp`, `vision/runtime/automatic/submission.cpp`
- MFC 표시·수신: `Core/CVisionIntegration.cpp`, `Communication/CInspectionParser.cpp`, `Communication/CRecentInspectionReader.cpp`
- API: `InspectionBundleRequest`, `InspectionBundleService`, `InspectionResultMapper`, 이력 필터·최근/기간 조회 Repository, 기간 통계 계산
- Flask: 이력 응답 검증, 제품 표시명, 상세/이력/CSV/기간 통계 화면 스크립트

## 검증

| 검증 | 결과 |
| --- | --- |
| MFC·비전 Release 빌드 | 성공 |
| API Release 빌드 | 성공·오류0 |
| Linux ARM64 자체 포함 게시 빌드 | 성공 (.NET 8.0.29). 실제 Pi 실행과 구분 |
| MFC 네이티브 UI·HTTP | 111건 통과. 새 회차 자동 전환, 과거 선택 유지, 미인식 보류 상세·TOP 사진 조회 포함 |
| 실제 C++ ONNX 파이프라인 | 54건 통과. 정상·불량/보류 기존 경로, UNKNOWN 업로드·작업 미설정 차단·같은 ID 재전송 포함 |
| UNKNOWN 신규 임시 MySQL/API 통합 | 19건 통과. 실제 SQL·TOP PNG 다운로드·최근/상세/기간 조회·중복/409/422·API 재시작 확인 |
| 기존 MySQL/API 회귀 | 509건 통과. 저장·최근 목록·품질/알림·이력/CSV·기간 통계·최종 판정 규칙 |
| 서버 저장 서비스 / 응답 변환 | 각각22건 / 26건 통과 |
| Flask Python API 시험 | 291건 통과 |
| 브라우저 스크립트 | 기존39건 통과 + UNKNOWN 포함 한 달 통계 추가1건 통과 (기간 통계 파일13건 재검증 포함) |

시험 MySQL/API는 별도 신규 datadir·loopback 포트로만 실행하고 종료·정리했다. 운영 Pi·기존 DB·실제 COM·카메라·장비는 이번 검증에서 조작하지 않았다.

## 2번 결합 완료

사용자 후속 지시로 기존 feature/opencv의 고해상도·4:3 확대/핀 검출 이미지 생성→MFC 표시→API 저장을 최신 main과3·4번에 결합했다. DEFECT 우선 처리도 기존 본인 브랜치 기준으로 유지했다. 이 문서의 앞선 시험은3·4번 단독 확인 이력이며, 최신 결합 결과·실물 미확인 범위는 [COMBINED_234_RELEASE_20261024.md](COMBINED_234_RELEASE_20261024.md)를 우선한다.

## 적용 상태

로컬 수정·격리 검증 완료. GitHub 게시·실제 Pi API/Flask 교체·실물 시험은 아직 하지 않았다. 기존 Pi의 서버·웹을 계속 쓰면 새 UNKNOWN 저장 기능이 적용되지 않는다. MFC만 새로 실행해서 완료로 판단하면 안 된다.

실제 반영 시 순서:

1. 검사 종료·저장 상태 확인 후 Pi API/Flask 실행을 종료한다.
2. Pi의 기존 `api/appsettings.Local.json`, `web/.env`, `.venv`, `storage/inspection-images`를 유지하면서 API 실행본·변경된 Flask를 갱신한다.
3. API와 Flask를 재실행하고 DB 연결을 확인한다.
4. 새 MFC에서 Pi API 주소·실제 저장 설정을 확인한다. 공개 기본 INI는 업로드 비활성이므로 기존 운영자 설정을 확인해 적용한다.
5. 새 검사 중 과거 조회에서 자동 전환되는지, 미인식 1건의 보류·TOP 사진·회차가 MFC/Flask 양쪽에 나오는지 확인한다.

기존 로컬 작업본·실행 설정·사진·outbox는 보존한다. Git에는 소스·규칙·검증 문서만 올리고 실행본·설정·실제 자료를 올리지 않는다.
