# MySQL DB — 김승환 / feature/flask

2026-10-21 기준. **Pi의 component_inspection은 기존 업무 테이블 9개를 사용한다.**
Flask와 PC 검사 프로그램은 ASP.NET Core API를 사용하고, 운영 DB 접근은 API가 담당하는 구성이다.
저장·판정·ID 등 남은 계약은 영향 담당자와 합의한다.

## 2026-10-21 계정 준비·실제 점검

우지훈 담당자의 회신에 맞춰 `inspection_api`를 생성하고 요청한 7개 테이블 권한을 적용했다.
[전달용 계정 준비 결과·연결/저장 시험 순서](docs/API_ACCOUNT_HANDOFF_2026-10-21.md).
`inspection_test`는 기존 9개 테이블 SELECT만 유지한다. 계정 생성은 저장 API 통합 시험 완료를 뜻하지 않는다.

13:57:25 KST에 사용자가 Pi에서 조회 전용 점검을 실행했다.
9테이블·105컬럼·35인덱스·6외래키·18CHECK가 기존 정의와 일치하고, 점검한 데이터 이상 후보가 없었다.
기존 SIMULATOR 회차 1의 총 7행만 있으며 이미지 경로 3건은 NULL이다.
[쉬운 점검 결과](docs/DB_AUDIT_2026-10-21.md) · [동일한 조회 전용 도구](checks/pi_db_audit_2026-10-21/README.md).
아래 행 수·설정은 확인 시점 기준이며 이후 API 저장으로 달라질 수 있다.

## 현재 Pi 상태

| 항목 | 확인 내용 |
| --- | --- |
| MySQL | Docker component-mysql / MySQL 8.4.11 |
| Pi OS에서의 접속 | 127.0.0.1:3306 / component_inspection |
| 데이터 보존 | Docker 볼륨 component_mysql_data |
| 구조 | 9개 테이블 / 105개 컬럼, 10/21 실제 점검·기존 정의 대조 완료 |
| 조회 계정 | inspection_test, 테이블별 SELECT 전용 |
| API 계정 | inspection_api, 요청한 7개 테이블 SELECT/INSERT 및 3개 테이블 UPDATE |
| 조회용 시험 자료 | MCP3008 회차 1, SIMULATOR, 최초 7행 적재 확인 |
| 후속 연동 | 우지훈 API의 DB 연결 후 Pi Flask → PC API → Pi DB 조회 성공 |

MySQL은 Pi의 루프백 주소에만 공개했다. PC에서 Pi IP:3306으로 바로 접속하는 구조가 아니다.
API가 PC에 있는 현재 시험에서는 담당자가 사용 중인 DB 접속 경로/SSH 터널을 유지한다.
API를 같은 Pi OS에 배포하면 API에서 127.0.0.1:3306을 사용한다.
실제 비밀번호는 별도 전달하며 Git이나 Flask 설정에 저장하지 않는다.
inspection_test는 조회 시험용이다. 실제 저장은 새 inspection_api 계정과 요청 범위의 권한으로 시험한다.

10/21 계정 작업은 새 계정과 권한만 준비했고 기존 테이블 구조·업무 데이터는 바꾸지 않았다.
이후 조회 전용 점검에서는 9개 테이블 행수를 다시 확인했으며 구조·데이터·권한을 바꾸지 않았다.
10/20 Flask 배포·API 주소 변경·조회 시험은 당시 DB 권한을 변경하지 않은 별도 이력이다.
[실제 조회 결과](../flask_app/docs/PI_PC_API_READ_TEST_2026-10-20.md)

## 포함 자료

| 파일 | 용도 |
| --- | --- |
| [schema.sql](schema.sql) | 빈 DB용 9테이블·105컬럼 생성 SQL. 운영 데이터·비밀번호 없음 |
| [DB 설명서](DB_설명서.md) / [ERD](ERD.mmd) | 컬럼·관계·제약 설명 |
| [9테이블 점검표](TABLE_CHECKLIST_2026-10-20.md) | 쉽게 정리한 역할·오류 가능성·미합의 사항 |
| [읽기 점검 SQL](checks/read_only_table_checks.sql) | 기존 SELECT 점검. 10/21 실행 묶음이 이를 포함하고 정의·권한 조회를 추가함 |
| [Pi 조회 전용 실행 도구](checks/pi_db_audit_2026-10-21/README.md) | 10/21 실제 실행한 점검 도구. 관리자 비밀번호는 출력하지 않음 |
| [실제 점검 결과](docs/DB_AUDIT_2026-10-21.md) | 9테이블 구조·데이터·권한의 확인 결과와 남은 시험 |
| [API 계정 전달 문서](docs/API_ACCOUNT_HANDOFF_2026-10-21.md) | 실제 적용 권한·기존 SSH 터널·새 회차 저장 시험 요청. 비밀번호 없음 |
| [Pi 가상 회차 자료](fixtures/pi_mcp_read_test/README.md) | 10/20 사용한 7행 시험 자료·검증 SQL·최초 적재 도구 |
| seed_test_data.json | 별도 빈 개발 DB용 과거 20행 예시. Pi에 넣은 자료가 아님 |

## 테이블은 총 9개

work_orders, passages, inspection_results, defect_details, sort_results,
equipment_events, alert_rules, alerts, alert_actions.

추가 관리 테이블을 만들지 않는다. 구조 변경이 필요하면 API/검사/화면 담당자와
변경 SQL·기존 데이터 이행·검증 방법을 먼저 검토한다.

## 가상 자료를 구분하는 방법

| 자료 | 위치·규모 | 현재 처리 |
| --- | --- | --- |
| Pi 회차 1 | MySQL: 작업 1 + 회차 1 + 검사 3 + 불량 상세 2 = 7행 | 조회 연동의 공통 기준으로 유지 |
| Flask 이력 미리보기 | app/preview_data.py의 예시 12회차, 메모리 생성 | 기본 비활성. DB 기록이 아님 |
| 기존 JSON 샘플 | seed_test_data.json의 20행 | Pi에 적재하지 않음 |

Pi 회차 1은 MCP3008 / TOP OK / LEFT NG(핀 3,6) / RIGHT OK / 최종 NG이며
이미지는 NULL이다. TOP은 COMPONENT_CLASSIFICATION 예시 한 건이므로
실제 라벨 검사까지 완료됐다는 의미가 아니다.
조회 시험이 끝나고 담당자와 정리 시점을 맞춘 뒤 해당 시험 자료만 삭제한다.
현재 삭제하지 않았으며 실제 운영 집계에 섞지 않는다. 상세 식별자는 Pi 가상 회차 안내를 따른다.

## 신규 DB 생성·기존 샘플 도구 주의

schema.sql은 **빈 DB 신규 생성용**이며 이미 준비된 Pi DB나 데이터가 있는 PC DB에 다시 실행하지 않는다.
CREATE DATABASE IF NOT EXISTS component_inspection과 USE가 포함되며,
이미 있는 테이블을 덮어쓰지 않아 재실행 시 생성 오류가 난다.
MySQL 8.2 격리 환경 검증과 사용자 Pi 8.4.11 구조 가져오기 성공은 기록돼 있다.

새 빈 시험 DB에 적용할 때만 관리자 계정으로 다음 명령을 사용한다.

~~~bash
mysql -u YOUR_ADMIN_USER -p < schema.sql
~~~

기존 JSON 20행의 scripts/load_test_data.py는 별도 관리자 환경과
requirements-database-tools.txt를 쓰는 도구다.
9개 테이블이 모두 비어 있을 때만 동작하고 기존 데이터가 있으면 중단한다.
지금 Pi에 실행할 다음 작업이 아니며 기본 Flask 시작/배포에서 호출하지 않는다.

## 남은 점검과 합의

현재 DB는 가상 회차 조회를 지원하지만 전체 공정 저장 규칙까지 완성된 것은 아니다.
TOP 라벨·렌즈 불량 표현, 필수 검사/미검사 상태, MCU와 회차 ID 관계, 재검사·중복 요청,
원문 판정과 표시 판정, 같은 회차의 핀 누락 통계, 이미지 경로와 실제 배출 확인은 합의·검증이 필요하다.
구체 사항은 점검표와 [기존 초안 호환성 검토](../flask_app/TEAM_COMPATIBILITY.md)를 읽는다.
