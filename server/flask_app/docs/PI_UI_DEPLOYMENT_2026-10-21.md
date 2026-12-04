# Pi 최신 Flask UI 적용 결과 — 2026-10-21

김승환 / feature/flask. 사용자 Pi 실행 성공 출력과 이후 PC의 실제 HTTP 확인을 구분해 기록한다.

## 1. 적용 완료

**최신 모니터링 UI를 실제 Pi Flask 5001에 적용했다.** PC 미리보기만 수정된 상태가 아니다.

| 항목 | 확인값 |
| --- | --- |
| 접속 주소 | `http://192.168.0.204:5001/inspections` |
| 실행 소스 | `eac8b096dacc29ed08106990abb4c539ce163056` |
| 새 실행 폴더 | `/home/moble/flask_web_eac8b09` |
| 적용 성공 출력의 PID | `4765` — 당시 값이며 재실행하면 바뀔 수 있음 |
| 프로필 | 실제 ASP.NET Core API 조회 웹. 필요한 15파일만 배포 |
| API 설정 | 기존 Flask 설정을 보존해 복사. API 주소를 임의 변경하지 않음 |
| 가상 데이터 파일 | 새 실행본에 `preview_data.py`·`history_export.py`를 배포하지 않음 |
| 미리보기 경로 | 404로 차단 |
| DB 변경 | 구조·데이터·계정·권한 변경 없음 |
| 프로세스 유지 | SSH 종료 후 유지. 재부팅 자동 실행은 미설정 |

기존 `~/flask_web_b2e1037`은 복구용과 공유 Python 가상환경 보존용으로 남겼다. 새 실행본의 `.venv`가 기존 가상환경을 가리키므로 기존 폴더를 삭제하지 않는다. 기존 폴더의 개발용 파일을 새 서비스로 불러오지 않는다.

## 2. 실제 확인한 것

### 사용자 Pi 실행 결과

`SUCCESS: latest operational Flask UI verified on port 5001.`과 위 소스·경로·PID를 확인했다. 배포 도구는 설정/가상환경/새 페이지 렌더를 검사하고 5001 포트의 기존 Flask 소유를 확인한 뒤 전환했다. 새 실행본의 health·최신 정적 파일·미리보기 404·실제 CSV 501을 검증했다.

### PC에서 독립 HTTP 확인 — 15:11:11 KST

| 요청·항목 | 확인 결과 |
| --- | --- |
| `/api/health` | 200, `service=flask-web`, `database_access=false` |
| `/`·`/inspections`·`/inspections/1` | 모두 200, 실제 모드, 최신 검사 조회/연동 준비 메뉴 |
| `api_dashboard.css`·`api_dashboard.js` | 모두 200, 배포 패키지의 고정 Git 소스와 바이트 일치 |
| 실제 이력 페이지의 CSV 버튼 | 비활성. 가상 CSV 날짜창을 렌더하지 않음 |
| `/preview/data`·`/preview/inspections`·`/preview/inspections/9002` | 모두 404 |
| `/preview/inspections.csv?date=2026-10-20` | 404 |
| `/api/dashboard/export.csv` | 501, 실제 이력 CSV 연결 전 상태 유지 |

HTML·정적 파일·차단 동작 확인이다. 새 UI에서 실제 카메라 결과 저장·이미지·Flask/MFC 공동 시험을 완료했다는 뜻은 아니다. 소스 전환 후 API/DB health·회차 내용까지 다시 성공했다고 기록하지 않는다.

## 3. PC 미리보기와 Pi의 차이

PC 개발 저장소에는 UI 검토용 예시 12회차와 가상 CSV 코드가 남아 있다. Pi 실행본에는 해당 모듈·예시를 배포하지 않았고 가상 경로도 열지 않는다. Pi DB의 기존 SIMULATOR 회차 1은 별도의 실제 DB 시험 자료이며 이번 UI 배포에서 삭제/수정하지 않았다.

Pi와 PC는 같은 최신 UI 구성을 사용하지만, 실제 Pi 목록·CSV는 필요한 API가 연결될 때까지 준비 상태다. API 실패를 가상 자료로 대체하지 않는다.

## 4. 실제 이력 CSV가 남은 이유와 역할

공유 시 확인한 API 담당 브랜치 `fefa284`에는 최신 회차·지정 회차 조회와 저장/작업 관리가 있다. 선택한 날짜 전체의 검사 목록을 제공하는 API는 확인되지 않았다. CSV를 하루 전체 기록으로 제공하려면 날짜 기준·시간대·페이지/전체 건수·품종/판정·불량 요약·시험 자료 출처를 맞춰야 한다.

1. 우지훈: 날짜별 전체 이력 조회 API와 응답 계약 준비.
2. 김승환: Flask 목록·실제 CSV 연결, 기존 버튼 활성화, 날짜 전체를 빠짐없이 내보내는지 검증.
3. 공동: 실제 DB의 해당 날짜 건수·내용과 CSV를 대조. 가상/실제 자료와 미검사·실행 오류를 구분.

CSV 때문에 DB 테이블을 추가하거나 Flask에 DB 직접 접근을 넣지 않는다. 단일 회차를 하루 전체로 내보내거나 ID를 순차 스캔해 전체 이력을 추정하지 않는다.

## 5. 재현 자료와 다음 작업

- [실제 사용한 배포 도구·고정 패키지 생성 방법](../scripts/pi/deploy_ui_eac8b09/README.md)
- [오늘 작업 요약](WORK_SUMMARY_2026-10-21.md)
- [DB 계정 준비](../../database/docs/API_ACCOUNT_HANDOFF_2026-10-21.md)·[실제 DB 점검](../../database/docs/DB_AUDIT_2026-10-21.md)

새 실행 기록은 `~/flask_web_eac8b09/flask.pid`, `flask.log`, `DEPLOYMENT_RESULT.json`이다. 이전 b2e1037 전용 API 주소 변경 도구를 새 실행본에 사용하지 않는다. 이후 실제 데이터 연동·API Pi 이전·이미지 이전·재부팅 자동 실행은 별도 점검한다.

이번 Git 공유는 이미 적용된 실행 소스 eac8b09의 배포 결과와 도구를 정리한 후속이다. 문서 커밋 SHA가 달라도 Pi의 실행 소스가 자동으로 바뀌지는 않는다. 실제 `.env`·로그·비밀번호·가상환경·생성 ZIP은 Git에 포함하지 않는다.
