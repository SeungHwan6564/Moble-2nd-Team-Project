# Pi 가상 MCP3008 회차 1 — 조회 연동 기준

2026-10-20. **현재 Pi에는 이미 적재돼 있다. 다시 적재하는 작업이 아니다.**
실제 검출/생산 기록이 아닌 SIMULATOR 시험 자료다.

| 내용 | 값 |
| --- | --- |
| 대상 DB | component_inspection, 기존 9테이블·105컬럼 |
| 최초 확인 회차 ID | 1 |
| 품종·최종 판정 | MCP3008 / NG |
| TOP | COMPONENT_CLASSIFICATION / OK |
| LEFT | MISSING_CHECK / NG / 누락 핀 3,6 |
| RIGHT | MISSING_CHECK / OK |
| 이미지 | 모두 NULL |
| 행 수 | work_orders 1 + passages 1 + inspection_results 3 + defect_details 2 = 7 |

DB를 새로 준비하면 ID는 달라질 수 있어 로더는 실제 생성 ID를 출력한다.
기존 Pi의 ID 1을 다른 환경의 고정 ID로 강제하지 않는다.
전체 9테이블 행수는 최초 적재 시 확인값이며 오늘 후속 웹 시험에서 다시 전수 확인하지 않았다.

## 파일과 실행 조건

- fixture.sql: 최초 사용한 INSERT 트랜잭션 원본. 단독 실행하지 않는다.
- check.sql: 식별자 기반 조회 검증. DB 레코드를 변경하지 않으며 세션 변수만 설정한다.
- checksums.txt: 위 SQL 두 파일의 SHA256. 줄바꿈은 LF로 유지한다.
- load.sh: 최초 빈 Pi DB용 보호 로더. 운영 중 자동 실행하지 않는다.

load.sh는 기존 Docker/MySQL·보호된 관리자 비밀 파일·조회 계정 설정을 전제로 한다.
이 자료는 설치/계정 생성 도구가 아니며 실제 비밀번호·클라이언트 설정 파일을 포함하지 않는다.
해시·9테이블/105컬럼·MySQL 버전/루프백 포트·조회 연결을 확인하고,
자료가 없으면 **9개 테이블이 모두 비어 있을 때만** 적재한다.
같은 식별자 자료가 이미 있으면 추가 INSERT 없이 내용을 검증한다.
동시에 운영 쓰기가 진행되는 DB에 적용하는 마이그레이션/백업 복원 도구가 아니다.

관리자가 별도 빈 시험 환경의 최초 적재를 결정한 경우에만 Pi에서 이 폴더의
bash load.sh를 명시적으로 실행한다. sudo Docker 권한이 필요하다.
저장소 공유 과정에서는 실행하지 않았다.
실행 시 생기는 result.txt는 생성 결과이며 커밋하지 않는다.

## 유지·삭제 기준

- 작업 request_id: sim-api-mfc-mcp-20261020-order-v1
- 회차 request_id: sim-api-mfc-mcp-20261020-passage-v1
- 관련 검사 source / 회차 finalization_source: SIMULATOR.

Pi DB 자료는 조회 연동 담당자들이 동일 회차를 확인할 때까지 유지한다.
정리할 때는 해당 식별자와 연결된 작업·검사·불량 행을 확인하고 백업·정리 범위를 합의한다.
ID 1 전체를 무조건 삭제하거나 테이블을 비우는 SQL을 쓰지 않는다.
현재 삭제 작업은 수행하지 않았고 정리 스크립트도 포함하지 않았다.

Flask의 메모리 미리보기 12회차와 기존 seed_test_data.json 20행은 별개다.
가상 이력 화면을 닫거나 미리보기를 꺼도 Pi의 이 DB 자료는 삭제되지 않는다.
[DB 안내](../../README.md) · [실제 Flask 연동 결과](../../../flask_app/docs/PI_PC_API_READ_TEST_2026-10-20.md)
