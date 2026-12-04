# 검사 시스템 DB 전달 설명서

기준일: 2026-10-19. 현재 구현된 MySQL 구조를 추출한 초안입니다.
처음 정한 업무 테이블 9개·105컬럼만 포함합니다. 내부 관리 테이블은 없습니다.
검사·설비·알림 데이터, 계정·비밀번호, 웹/API 코드는 포함하지 않았습니다.

## 현재 소자·불량 코드

| 소자 코드 | 허용 불량 코드 |
|---|---|
| MCP3008 | LABEL_MISSING(라벨 누락), PIN_MISSING(핀 누락) |
| RASPBERRY_PI_CAMERA_MODULE | LENS_MISSING(렌즈 누락) |

TOP은 소자 종류 분류, LEFT/RIGHT는 누락 불량 검사로 사용할 계획입니다.
샘플 항목명은 COMPONENT_CLASSIFICATION / MISSING_CHECK입니다. 검사 알고리즘과 실물 연동은 이 DB에 포함되지 않습니다.

## 테이블 목록

| 테이블 | 용도 |
|---|---|
| work_orders | 생산 작업 |
| passages | 소자 검사 회차 |
| inspection_results | 위치·항목별 결과 |
| defect_details | 개별 불량 상세 |
| sort_results | 분류·배출 결과 |
| equipment_events | 설비 이벤트 |
| alert_rules | 불량률 알림 규칙 |
| alerts | 발생 알림 |
| alert_actions | 알림 조치 이력 |

## 관계

```mermaid
erDiagram
    work_orders ||--o{ passages : contains
    passages ||--o{ inspection_results : has
    inspection_results ||--o{ defect_details : describes
    passages ||--o{ sort_results : tracks
    alert_rules ||--o{ alerts : triggers
    alerts ||--o{ alert_actions : records
    equipment_events {
        int id PK
        string device
        json sensor_state
        json motor_state
        json servo_state
        datetime occurred_at
    }
```

| 부모 → 자식 | 관계 | 연결 컬럼 |
|---|---|---|
| work_orders → passages | 1:N | work_order_id |
| passages → inspection_results | 1:N | passage_id |
| inspection_results → defect_details | 1:N | inspection_result_id |
| passages → sort_results | 1:N(재시도 허용) | passage_id |
| alert_rules → alerts | 1:N | rule_id |
| alerts → alert_actions | 1:N | alert_id |

equipment_events는 독립적인 장치/공정 이벤트이며 회차 FK가 없습니다.
불량 상세는 inspection_results를 통해 회차에 연결합니다. 별도의 passage_id를 중복 저장하지 않습니다.
DB 구조 변경 이력은 DB 밖의 검토된 SQL 파일과 변경 기록으로 관리합니다.

## 공통 저장 규칙

- InnoDB, utf8mb4. 정확한 collation은 schema.sql에 기록했습니다.
- 시각은 DATETIME(6)에 UTC로 저장합니다. DATETIME 자체에는 시간대 정보가 없으므로 쓰는 쪽에서 UTC로 변환해야 합니다.
- request_id는 VARCHAR(64), utf8mb4_bin으로 대소문자를 구분하고 테이블 내 UNIQUE입니다.
- payload_hash는 요청 내용 비교용 문자열이며 DB가 생성·검증하지 않습니다.
- FK는 ON DELETE RESTRICT입니다. 연결된 자식 기록이 있으면 부모만 먼저 삭제할 수 없습니다.
- NULL과 빈 문자열은 다릅니다. 미완료 final_judgment는 NULL로 표현합니다.
- 비율은 0~100, confidence는 0~1입니다. FLOAT를 사용하므로 근사 실수입니다.
- 이미지 파일은 DB에 넣지 않고 image_path 문자열만 저장합니다.
- 여러 핀 누락은 defect_details 여러 행으로 기록합니다. 불량 소자 수는 회차를 기준으로 계산합니다.

## DB 제약조건과 상위 프로그램 검증의 구분

PK/FK/UNIQUE/CHECK/NOT NULL과 아래 인덱스는 실제 DB에서 적용합니다.
소자별 허용 불량 조합, TOP에 불량 상세 금지, pin_number 상한 512, JSON 내부 키/수치 검증,
종료 작업에 회차 추가 금지, 최종 판정 후 검사 추가 금지, 상태 전이·재전송 내용 비교는 현재 상위 프로그램의 로직입니다.
해당 규칙을 DB 트리거나 별도 기준정보 테이블로 구현하지 않았습니다. 직접 SQL로 쓰는 프로그램은 별도로 검증해야 합니다.
component_type·defect_type·검사 항목·경로는 VARCHAR이며 모든 코드가 DB CHECK로 제한되는 것은 아닙니다.
따라서 이 SQL 파일을 생성했다고 해서 검사 알고리즘·통계·자동 알림·중복 내용 비교 로직이 함께 설치되는 것은 아닙니다.

온습도 값은 equipment_events.sensor_state JSON에 저장합니다. 키는 temperature_c, humidity_percent,
entry_sensor, inspection_sensor, discharge_sensor, fault_active 등을 사용합니다.
motor_state는 main/auxiliary별 state·rpm·current_a, servo_state는 b_angle/c_angle을 사용합니다.
온습도 허용 범위 설정은 현재 DB 테이블에 저장하지 않습니다.

## 컬럼 설명

아래 DB 기본값은 실제 DB에 선언된 값입니다. '-'는 DB 기본값이 없음을 뜻합니다.
기존 프로그램에서 자동으로 채우던 시각·해시·boolean 등을 직접 INSERT할 때는 필요한 값을 명시해야 합니다.
NOT NULL 컬럼의 값은 AUTO_INCREMENT 또는 DB DEFAULT가 있는 경우를 제외하고 생략할 수 없습니다.

### work_orders — 생산 작업

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| name | VARCHAR(100) | 불가 | - | 작업명 또는 규칙명 |
| recipe_version | VARCHAR(64) | 허용 | NULL | 적용 검사 레시피 버전명 |
| started_at | DATETIME(6) | 불가 | - | 작업 시작 시각 |
| created_at | DATETIME(6) | 불가 | - | 레코드 생성 시각 |
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| request_id | VARCHAR(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin | 불가 | - | 중복 요청 구분용 ID; 테이블 내 유일 |
| payload_hash | VARCHAR(64) | 불가 | - | 요청 내용 비교용 SHA-256 해시 문자열; DB가 자동 계산하지 않음 |
| ended_at | DATETIME(6) | 허용 | NULL | 작업 종료 시각 |
| status | VARCHAR(16) | 불가 | 'RUNNING' | 상태 코드 |

제약조건·인덱스:

- UNIQUE `uq_work_orders_request_id`: request_id
- CHECK `ck_work_orders_status`:

```sql
(`status` in (_utf8mb4'RUNNING',_utf8mb4'COMPLETED',_utf8mb4'CANCELLED'))
```

- CHECK `ck_work_orders_time_order`:

```sql
((`ended_at` is null) or (`ended_at` >= `started_at`))
```

- INDEX `ix_work_orders_created_at`: created_at

### passages — 소자 검사 회차

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| work_order_id | INTEGER | 불가 | - | 소속 작업 ID; FK → work_orders.id |
| component_type | VARCHAR(40) | 불가 | - | 소자 코드 |
| created_at | DATETIME(6) | 불가 | - | 레코드 생성 시각 |
| final_judgment | VARCHAR(16) | 허용 | NULL | 회차 최종 판정; NULL은 미완료 |
| final_policy_version | VARCHAR(64) | 허용 | NULL | 최종 판정 정책 버전명 |
| finalization_source | VARCHAR(64) | 허용 | NULL | 최종 판정 입력 출처 |
| finalized_at | DATETIME(6) | 허용 | NULL | 최종 판정 등록 시각 |
| finalization_request_id | VARCHAR(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin | 허용 | NULL | 최종 판정 요청 ID; NULL 허용·유일 |
| finalization_payload_hash | VARCHAR(64) | 허용 | NULL | 최종 판정 요청 내용의 해시 |
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| request_id | VARCHAR(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin | 불가 | - | 중복 요청 구분용 ID; 테이블 내 유일 |
| payload_hash | VARCHAR(64) | 불가 | - | 요청 내용 비교용 SHA-256 해시 문자열; DB가 자동 계산하지 않음 |

제약조건·인덱스:

- UNIQUE `uq_passages_finalization_request_id`: finalization_request_id
- UNIQUE `uq_passages_request_id`: request_id
- CHECK `ck_passages_judgment`:

```sql
((`final_judgment` is null) or (`final_judgment` in (_utf8mb4'OK',_utf8mb4'NG',_utf8mb4'UNDECIDABLE')))
```

- INDEX `ix_passages_component_created`: component_type, created_at
- INDEX `ix_passages_created_at`: created_at
- INDEX `ix_passages_work_order_id`: work_order_id

### inspection_results — 위치·항목별 결과

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| passage_id | INTEGER | 불가 | - | 소속 검사 회차 ID; FK → passages.id |
| position | VARCHAR(8) | 불가 | - | TOP/LEFT/RIGHT 위치 코드 |
| inspection_item | VARCHAR(64) | 불가 | - | 검사 또는 분류 항목 코드 |
| judgment | VARCHAR(16) | 불가 | - | 위치·항목별 OK/NG/UNDECIDABLE 결과 |
| criteria_version | VARCHAR(64) | 불가 | - | 검사 또는 분류 기준 버전명 |
| source | VARCHAR(64) | 불가 | - | 기록 입력 출처; 현재 예제는 SIMULATOR |
| confidence | FLOAT | 허용 | NULL | 신뢰도; NULL 또는 0~1 |
| measurements | JSON | 허용 | NULL | 측정 근거·분류 정보 등 JSON 객체 |
| image_path | VARCHAR(1024) | 허용 | NULL | 이미지 경로 문자열; 이미지 파일 자체는 저장하지 않음 |
| inspected_at | DATETIME(6) | 불가 | - | 검사 또는 분류 수행 시각 |
| received_at | DATETIME(6) | 불가 | - | 서버 수신 시각 |
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| request_id | VARCHAR(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin | 불가 | - | 중복 요청 구분용 ID; 테이블 내 유일 |
| payload_hash | VARCHAR(64) | 불가 | - | 요청 내용 비교용 SHA-256 해시 문자열; DB가 자동 계산하지 않음 |

제약조건·인덱스:

- UNIQUE `uq_inspection_results_request_id`: request_id
- CHECK `ck_inspection_results_confidence`:

```sql
((`confidence` is null) or ((`confidence` >= 0) and (`confidence` <= 1)))
```

- CHECK `ck_inspection_results_judgment`:

```sql
(`judgment` in (_utf8mb4'OK',_utf8mb4'NG',_utf8mb4'UNDECIDABLE'))
```

- CHECK `ck_inspection_results_position`:

```sql
(`position` in (_utf8mb4'TOP',_utf8mb4'LEFT',_utf8mb4'RIGHT'))
```

- INDEX `ix_inspection_results_inspected_at`: inspected_at
- INDEX `ix_inspection_results_passage_position`: passage_id, position

### defect_details — 개별 불량 상세

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| inspection_result_id | INTEGER | 불가 | - | 소속 위치·항목별 결과 ID; FK → inspection_results.id |
| defect_type | VARCHAR(40) | 불가 | - | 불량 유형 코드 |
| location | VARCHAR(100) | 허용 | NULL | 불량 위치 설명 |
| pin_number | INTEGER | 허용 | NULL | 핀 번호; NULL 또는 양의 정수 |
| measurements | JSON | 허용 | NULL | 측정 근거·분류 정보 등 JSON 객체 |

제약조건·인덱스:

- CHECK `ck_defect_details_pin_number`:

```sql
((`pin_number` is null) or (`pin_number` > 0))
```

- INDEX `ix_defect_details_defect_type`: defect_type
- INDEX `ix_defect_details_inspection_result_id`: inspection_result_id

### sort_results — 분류·배출 결과

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| passage_id | INTEGER | 불가 | - | 소속 검사 회차 ID; FK → passages.id |
| target_route | VARCHAR(16) | 불가 | - | 목표 배출 경로 |
| actual_route | VARCHAR(16) | 허용 | NULL | 확인된 실제 배출 경로 |
| discharge_confirmed | TINYINT(1) | 불가 | - | 실제 배출 확인 여부; 확인 시 actual_route 필요 |
| completed_at | DATETIME(6) | 불가 | - | 분류 완료 시각 |
| source | VARCHAR(64) | 불가 | - | 기록 입력 출처; 현재 예제는 SIMULATOR |
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| request_id | VARCHAR(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin | 불가 | - | 중복 요청 구분용 ID; 테이블 내 유일 |
| payload_hash | VARCHAR(64) | 불가 | - | 요청 내용 비교용 SHA-256 해시 문자열; DB가 자동 계산하지 않음 |

제약조건·인덱스:

- UNIQUE `uq_sort_results_request_id`: request_id
- CHECK `ck_sort_results_confirmed_route`:

```sql
((`discharge_confirmed` = 0) or (`actual_route` is not null))
```

- INDEX `ix_sort_results_completed_at`: completed_at
- INDEX `ix_sort_results_passage_id`: passage_id

### equipment_events — 설비 이벤트

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| device | VARCHAR(64) | 불가 | - | 장치명 |
| event_type | VARCHAR(40) | 불가 | - | 이벤트 종류; TELEMETRY는 상태 스냅샷 |
| level | VARCHAR(16) | 불가 | - | INFO/WARNING/ERROR |
| message | VARCHAR(500) | 불가 | - | 이벤트 또는 알림 설명 |
| process_stage | VARCHAR(64) | 허용 | NULL | 공정 단계 |
| sensor_state | JSON | 허용 | NULL | 온습도·센서·FAULT 상태 JSON |
| motor_state | JSON | 허용 | NULL | 메인/보조 모터 상태·RPM·전류 JSON |
| servo_state | JSON | 허용 | NULL | 서보 상태·각도 JSON |
| error_code | VARCHAR(64) | 허용 | NULL | 오류 코드 |
| occurred_at | DATETIME(6) | 불가 | - | 발생 시각 |
| source | VARCHAR(64) | 불가 | - | 기록 입력 출처; 현재 예제는 SIMULATOR |
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| request_id | VARCHAR(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin | 불가 | - | 중복 요청 구분용 ID; 테이블 내 유일 |
| payload_hash | VARCHAR(64) | 불가 | - | 요청 내용 비교용 SHA-256 해시 문자열; DB가 자동 계산하지 않음 |

제약조건·인덱스:

- UNIQUE `uq_equipment_events_request_id`: request_id
- CHECK `ck_equipment_events_level`:

```sql
(`level` in (_utf8mb4'INFO',_utf8mb4'WARNING',_utf8mb4'ERROR'))
```

- INDEX `ix_equipment_events_occurred_at`: occurred_at
- INDEX `ix_equipment_events_type_occurred`: event_type, occurred_at

### alert_rules — 불량률 알림 규칙

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| code | VARCHAR(64) | 불가 | - | 규칙 식별 코드; 유일 |
| name | VARCHAR(100) | 불가 | - | 작업명 또는 규칙명 |
| component_type | VARCHAR(40) | 불가 | - | 소자 코드 |
| defect_type | VARCHAR(40) | 불가 | - | 불량 유형 코드 |
| window_minutes | INTEGER | 불가 | - | 알림 집계 구간(분) |
| minimum_count | INTEGER | 불가 | - | 최소 유효 검사 회차 수 |
| threshold_percent | FLOAT | 불가 | - | 발생 임계 비율(0~100%) |
| undecidable_policy | VARCHAR(16) | 불가 | - | 판정불가 포함 정책 include/exclude |
| enabled | TINYINT(1) | 불가 | - | 규칙 활성 여부 |
| inspection_item | VARCHAR(64) | 허용 | NULL | 검사 또는 분류 항목 코드 |
| position | VARCHAR(8) | 허용 | NULL | TOP/LEFT/RIGHT 위치 코드 |
| request_id | VARCHAR(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin | 불가 | - | 중복 요청 구분용 ID; 테이블 내 유일 |
| payload_hash | VARCHAR(64) | 불가 | - | 요청 내용 비교용 SHA-256 해시 문자열; DB가 자동 계산하지 않음 |

제약조건·인덱스:

- UNIQUE `uq_alert_rules_code`: code
- UNIQUE `uq_alert_rules_request_id`: request_id
- CHECK `ck_alert_rules_policy`:

```sql
(`undecidable_policy` in (_utf8mb4'include',_utf8mb4'exclude'))
```

- CHECK `ck_alert_rules_position`:

```sql
((`position` is null) or (`position` in (_utf8mb4'TOP',_utf8mb4'LEFT',_utf8mb4'RIGHT')))
```

- CHECK `ck_alert_rules_positive_window`:

```sql
((`window_minutes` > 0) and (`minimum_count` > 0))
```

- CHECK `ck_alert_rules_threshold`:

```sql
((`threshold_percent` >= 0) and (`threshold_percent` <= 100))
```


### alerts — 발생 알림

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| rule_id | INTEGER | 불가 | - | 알림 발생 규칙 ID; FK → alert_rules.id |
| title | VARCHAR(150) | 불가 | - | 알림 제목 |
| message | VARCHAR(500) | 불가 | - | 이벤트 또는 알림 설명 |
| check_guide | VARCHAR(300) | 불가 | - | 발생 당시 점검 안내 |
| defect_count | INTEGER | 불가 | - | 대상 불량 발생 회차 수(개별 핀 개수 아님) |
| valid_count | INTEGER | 불가 | - | 집계 정책에 따른 유효 검사 회차 수 |
| defect_rate_percent | FLOAT | 불가 | - | 발생 당시 특정 불량 비율(%) |
| threshold_percent | FLOAT | 불가 | - | 발생 임계 비율(0~100%) |
| status | VARCHAR(16) | 불가 | - | 상태 코드 |
| severity | VARCHAR(16) | 불가 | - | 알림 수준 |
| window_start | DATETIME(6) | 불가 | - | 집계 시작 시각 |
| window_end | DATETIME(6) | 불가 | - | 집계 종료 시각 |
| occurred_at | DATETIME(6) | 불가 | - | 발생 시각 |
| source | VARCHAR(64) | 불가 | - | 기록 입력 출처; 현재 예제는 SIMULATOR |
| active_rule_key | VARCHAR(64) | 허용 | NULL | 미해제 알림의 중복 방지 키; 유일·해제 후 NULL |
| rule_snapshot | JSON | 허용 | NULL | 발생 당시 규칙 조건 JSON; 이후 규칙 변경과 분리하여 보존 |
| acknowledged_at | DATETIME(6) | 허용 | NULL | 확인 시각 |
| resolved_at | DATETIME(6) | 허용 | NULL | 조치 완료 시각 |

제약조건·인덱스:

- UNIQUE `uq_alerts_active_rule_key`: active_rule_key
- CHECK `ck_alerts_counts`:

```sql
((`defect_count` >= 0) and (`valid_count` >= `defect_count`))
```

- CHECK `ck_alerts_percentages`:

```sql
((`defect_rate_percent` >= 0) and (`defect_rate_percent` <= 100) and (`threshold_percent` >= 0) and (`threshold_percent` <= 100))
```

- CHECK `ck_alerts_status`:

```sql
(`status` in (_utf8mb4'OPEN',_utf8mb4'ACKNOWLEDGED',_utf8mb4'RESOLVED'))
```

- CHECK `ck_alerts_time_order`:

```sql
(`window_end` >= `window_start`)
```

- INDEX `ix_alerts_occurred_at`: occurred_at
- INDEX `ix_alerts_rule_id`: rule_id
- INDEX `ix_alerts_status_occurred`: status, occurred_at

### alert_actions — 알림 조치 이력

| 컬럼 | MySQL 타입 | NULL | DB 기본값 | 설명 |
|---|---|---|---|---|
| alert_id | INTEGER | 불가 | - | 소속 알림 ID; FK → alerts.id |
| action_type | VARCHAR(16) | 불가 | - | ACKNOWLEDGE/NOTE/RESOLVE |
| actor | VARCHAR(64) | 불가 | - | 조치 작성자 표시명; 현재 인증된 계정이 아님 |
| note | VARCHAR(1000) | 불가 | - | 조치·점검 메모 |
| created_at | DATETIME(6) | 불가 | - | 레코드 생성 시각 |
| id | INTEGER | 불가 | AUTO_INCREMENT | 레코드 고유 번호; 자동 증가; PK |
| request_id | VARCHAR(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin | 불가 | - | 중복 요청 구분용 ID; 테이블 내 유일 |
| payload_hash | VARCHAR(64) | 불가 | - | 요청 내용 비교용 SHA-256 해시 문자열; DB가 자동 계산하지 않음 |

제약조건·인덱스:

- UNIQUE `uq_alert_actions_request_id`: request_id
- CHECK `ck_alert_actions_action_type`:

```sql
(`action_type` in (_utf8mb4'ACKNOWLEDGE',_utf8mb4'NOTE',_utf8mb4'RESOLVE'))
```

- INDEX `ix_alert_actions_alert_id`: alert_id

## 상태·코드

| 항목 | 코드 |
|---|---|
| 작업 상태 | RUNNING / COMPLETED / CANCELLED |
| 검사·최종 판정 | OK / NG / UNDECIDABLE (최종 판정 NULL: 미완료) |
| 검사 위치 | TOP / LEFT / RIGHT |
| 분류 경로 | A / B / C / D / REJECT / HOLD / UNASSIGNED (소자별 A~D 배정 미정) |
| 이벤트 수준 | INFO / WARNING / ERROR |
| 알림 상태 | OPEN / ACKNOWLEDGED / RESOLVED |
| 조치 종류 | ACKNOWLEDGE / NOTE / RESOLVE |
| 판정불가 정책 | include / exclude |

알림의 defect_count는 특정 불량이 발생한 중복 없는 회차 수이며, 불량 상세 행 수와 구분합니다.
rule_snapshot은 발생 당시 조건 보존용입니다. 규칙 변경 후 과거 알림의 근거를 덮어쓰지 않습니다.
actor는 현재 입력한 표시명입니다. 관리자 계정·로그인 테이블은 없습니다.

## 수신자가 DB를 생성하는 방법

1. MySQL 8.x에서 빈 component_inspection DB를 사용할 준비를 합니다.
2. Workbench에서 File → Open SQL Script로 schema.sql을 열고 전체 실행합니다.
3. SCHEMAS를 새로고침하고 component_inspection의 Tables 9개를 확인합니다.
4. 모든 테이블은 0건입니다. INSERT와 내부 버전 테이블은 없습니다.

schema.sql은 CREATE DATABASE IF NOT EXISTS를 사용하지만 CREATE TABLE은 기존 테이블을 덮어쓰지 않습니다.
같은 이름의 테이블이 있으면 실행 오류가 발생할 수 있습니다. 이 SQL은 기존 DB 업그레이드용이 아닌 신규 생성용입니다.
SQL에 사용자 생성·권한 부여·비밀번호·DROP TABLE·DROP DATABASE는 포함하지 않았습니다.
기존 DB 구조 변경은 별도로 검토한 ALTER SQL로 수행하며, 이 파일을 기존 데이터 위에 재실행하지 않습니다.
MySQL 8.2로 검증하며, 다른 MySQL 버전·MariaDB·라즈베리파이 실기 호환성은 별도 확인이 필요합니다.
DB 생성 권한이 없는 계정은 관리자에게 빈 DB 생성을 요청하고 USE 이후의 테이블 생성 부분을 실행할 수 있습니다.
