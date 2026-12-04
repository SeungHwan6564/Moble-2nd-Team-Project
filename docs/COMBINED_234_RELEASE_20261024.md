# 2·3·4번 결합 반영 — feature/opencv

2026-10-24 / 우지훈

## 결합 기준과 게시 범위

기존 `feature/opencv@ad11797349af51f372f5e67d8c83930572d7ef68`의 2번과 `main@2610adc47daebb3d1d3cf3877c6dc1675e65d40e`의 최신 통합 제어를 보존하고, 승인된 3·4번을 결합했다. 게시 대상은 **feature/opencv 한 브랜치**다. main·다른 담당 브랜치·실제 Pi를 변경하는 작업이 아니다.

| 항목 | 결합된 동작 |
| --- | --- |
| 2. 확대·검출 이미지 | 세 카메라1600×1200·MJPEG·30fps 요청. 기존640×480 검사 유지. TOP 제품/검출 영역 확대, 측면 몸통·핀·번호·정상 초록/누락 빨강 표시를 포함한4:3 PNG 생성. 같은 PNG를 MFC에 표시하고 서버에 전송·저장해 Flask에서 조회 |
| 3. 현재 검사 자동 전환 | 과거 조회 중 새 연결 세대·MCU 세션·회차가 시작되면 현재 검사 중 화면으로 전환. 같은 회차의 주기 갱신은 과거 수동 선택을 강제로 해제하지 않음 |
| 4. UNKNOWN 보류 저장 | 제품 미인식도 유효한 실제 작업에 TOP 이미지와 함께 저장. 미촬영 측면은 NOT_REQUIRED. MFC·Flask 제품/판정은 보류로 표시하며 최근/최신/회차/기간 이력에서 조회 |

DB 제품 값은 UNKNOWN, 기존 DB 최종 판정은 UNDECIDABLE, API 최종 판정은 HOLD다. **DB 테이블·컬럼·제약은 변경하지 않았다.** 사유 표시 UI는 추가하지 않았다. 기존 요청 UUID·재전송·중복/409 규칙과 정상·불량 품종 정보는 유지한다.

## 팀장 병합 확인 사항

2번 함수 파일만 포함하고 실제 호출을 기존 이미지로 남겨두는 병합을 반복하지 않는다. 아래 두 경로가 같은 전송용 이미지를 사용해야 한다.

```text
실제 고해상도 촬영 → inspection_frame(640×480) → 기존 YOLO/OpenCV 검사
                         ↓ 원본·검출 좌표로4:3 전송 이미지 생성
                         ├─ Reply PNG → MFC 현재 검사 imageBytes
                         └─ submission PNG → API 저장 → MFC/Flask 이력 image_url
```

- `camera_frames` → `camera_modes`: 공통 촬영 모드와 실제 수신 크기 확인
- `IntegrationPipeline`: `top_transfer_image`/`side_transfer_image` 생성, MFC 표시 PNG 연결
- `submission`: 동일한 `transfer_image`를 서버에 전송
- `CMakeLists`: camera_modes·transfer_images 구현과 시험 대상 빌드
- 고해상도 원본·검사용 사본·표시용 이미지는 분리하며 검사 임계값·모델·핀 번호 규칙은 바꾸지 않음
- 최신 main의 MFC 제어·환경·NC·단일 Serial·STOP·작업/회차 고정·신선도 처리를 유지

**기존 본인 브랜치의 DEFECT → HOLD → PASS 최종화도 유지했다.** main에 남아 있던 DEFECT+HOLD 저장 보류 분기로 되돌리지 않는다. 채널별 HOLD와 기존 MCU 분류 명령은 보존한다.

## 서버 README 필수 기록

1. `server/api/src/Manufacturing.Server/Services/MfcInspectionService.cs`는 **미사용 참고 파일**이다. Program의 DI/실행 경로에 등록하지 않는다. 실제 조회는 QueryService·Repository·InspectionResultMapper를 사용한다.
2. 최종 판정은 **DEFECT → HOLD → PASS**다. 예: TOP DEFECT/LEFT HOLD/RIGHT PASS이면 제품 DEFECT, LEFT HOLD 원문 유지.
3. **Flask 담당자 요청 기능:** 기간·검색 조건 CSV. 기존11열 및 기간/후보 상한 유지.
4. **MFC 담당자 요청 기능:** DB 실제 최근50건 목록 API. passage_id 내림차순·UTC 시각·기존 상세/사진 조회 연결 유지.

품질 불량률은 서버 계산이며 최근60분·유효100개·3%/5%는 임시 알림 정책이다. UNKNOWN은 보류 수량으로 집계하고 확정 품종의 불량률 분모에 섞지 않는다.

## 검증 결과와 한계

| 검증 | 결과 |
| --- | --- |
| 결합 MFC·PC 비전 Release 빌드 | 성공 |
| 확대·핀 표시·전송 PNG 시험 | 합성41건, 별도 저장 사진을 포함한74건 통과 |
| 결합 실제 ONNX/C++·HTTP 저장 | 61건 통과.1600×1200 표시·업로드 바이트 일치, UNKNOWN 저장 포함 |
| 결합 MFC 메모리 통신·검사 | 111건 통과. 같은 실행본의 실제 API 저장·최신/과거 사진 조회 포함 시123건 통과 |
| 결합 신규 MySQL/API 시험 | 26건 통과. 핀 표시 PNG 저장/다운로드 바이트 일치·DEFECT/HOLD·UNKNOWN·409·재시작 포함 |
| 결합 MFC UI·최근 목록 HTTP | 111건 통과. 새 검사 자동 전환·보류 표시·상세/사진 조회 포함 |
| Windows outbox 폴더 이동 | 14건 통과 |
| 공식 소스 경로·변경 해시 | 66건 통과. 이전 이동 기록과 승인된 후속 해시 분리 |
| 변경 없는 서버/Flask 회귀 근거 | 앞선3·4번의 DB509·저장서비스22·변환26·Flask Python291·브라우저40건 통과. 결합 과정에서 해당 처리 코드는 추가 변경하지 않음 |
| Pi API 빌드 | 3·4번 서버의 Linux ARM64 자체 포함 빌드 성공.2번 결합은 PC 검사/전송 코드 변경이므로 API 실행본은 동일 |

실제 카메라1600×1200 수신·30fps 실측·USB 동시 안정성·실물 최종 화질·장비 운전은 이번에 시험하지 않았다. saved-photo/synthetic 시험을 실제 촬영 성공으로 표시하지 않는다. 시험 DB/API는 운영 Pi와 분리된 신규 로컬 인스턴스만 사용했다.

## 실행·배포 구분

- Windows 검사 PC: `mfc/ManufacturingHMI.sln`으로 빌드. MFC·YOLO/OpenCV·카메라·Arduino는 Windows PC에서 실행.
- PC·Pi 공통 API 소스: `server/api` (C#·ASP.NET Core 유지).
- PC·Pi 공통 Flask 소스: `server/flask_app` (Python 유지).
- Pi용 빌드·설치 절차: `server/pi_migration`. 기존 PC용 소스·설정은 보존한다.
- 이번 Git 게시로 기존 Pi의 실행 파일과 웹이 자동 갱신되지 않는다. 새 API·Flask를 적용해야 UNKNOWN 저장/표시를 사용할 수 있다. [기존 Pi 갱신 절차](PI_UPDATE_UNKNOWN_20261024.md).
- 검사 사진·outbox·개인 INI·DB 비밀번호·실행본·USB payload는 Git에 새로 포함하지 않는다.

이전3·4번 단독 확인 기록은 [CURRENT_UNKNOWN_FIX_20261024.md](CURRENT_UNKNOWN_FIX_20261024.md)이며, **현재 결합 범위와 최신 검증은 이 문서를 우선한다.**
