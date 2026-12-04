# Pi DB 조회 전용 점검 도구

기존 [SELECT 점검 SQL](../read_only_table_checks.sql)에 실제 컬럼·외래키·CHECK 정의·계정 권한·회차 1 확인을 추가한 도구다. [2026-10-21 실제 점검 결과](../../docs/DB_AUDIT_2026-10-21.md)를 먼저 읽는다.

## 실행 조건과 범위

- **Pi SSH 터미널에서 실행한다.** 기존 `component-mysql` 컨테이너가 동작하고 관리자 비밀번호가 컨테이너 내부 `/run/secrets/mysql-root-password`에 마운트되어 있어야 한다.
- sudo로 기존 관리 접속을 사용한다. 비밀번호·인증 해시는 조회 결과에 넣지 않는다. `inspection_api`·`inspection_test` 계정이 준비된 환경을 대상으로 한다.
- 조회 전용 트랜잭션으로 구조·행 수·이상 후보·현재 권한을 확인한다. 서비스 시작, DB 초기화, 테이블/데이터/계정/권한 변경은 하지 않는다.
- 점검 파일과 결과 파일만 만든다. 데이터가 많으면 전체 행 수·정합성 조회에 시간이 걸릴 수 있다.
- 실행 완료는 SQL 실행 완료라는 뜻이며, 모든 점검 항목이 정상이라는 뜻이 아니다. 복수 검사·반복 상세는 재검사일 수 있어 자동 수정/삭제하지 않는다.

## Pi에 저장소가 있는 경우

저장소 루트에서 다음을 실행한다.

```bash
bash server/database/checks/pi_db_audit_2026-10-21/run.sh
```

## PC에서 도구만 보내는 경우

**PC PowerShell**, 저장소 루트에서 두 명령을 순서대로 실행한다. SSH와 sudo는 Pi 로그인 비밀번호를 사용한다. DB 계정 비밀번호와 구분한다.

```powershell
scp -r server/database/checks/pi_db_audit_2026-10-21 moble@192.168.0.204:~/
ssh -t moble@192.168.0.204 "bash ~/pi_db_audit_2026-10-21/run.sh"
```

IP·사용자명은 해당 시험 환경 예시다. 현재 SSH 접속 대상이 다르면 변경한다. 이 절차는 Pi의 Flask 배포를 갱신하지 않는다.

결과는 Pi의 `~/component_db_audit_20261021_XXXXXX.txt`에 소유자만 읽고 쓸 수 있는 권한으로 저장된다. 화면의 `REPORT:`에 정확한 경로를 표시한다. 비밀번호가 없어도 검사 내역·내부 구조를 포함하므로 원본 로그는 Git에 올리지 않는다.

PC로 받으려면 **PC PowerShell**, 저장소 루트에서 Git 제외 경로인 `server/database/local/`을 사용한다.

```powershell
New-Item -ItemType Directory -Force server/database/local
scp "moble@192.168.0.204:component_db_audit_20261021_*.txt" server/database/local/
```

## 한계와 실행 근거

- 테이블 9개·컬럼 105개·외래키 6개를 비교 기준으로 사용한다. 실제 정의는 출력과 기존 스키마를 대조한다.
- 이미지 경로 조회로 파일 존재·전송 성공을 보장하지 않는다. 서버 시간대 설정으로 DATETIME 저장 의미를 단정하지 않는다.
- PC API의 SSH 터널 접속·저장·재전송·실제 카메라·Flask 표시는 별도 시험이다.
- 김승환이 2026-10-21 13:57:25 KST에 Pi에서 이 `run.sh`·`check.sql`과 동일한 파일을 실행했고 SQL execution COMPLETE를 확인했다. 이번 Git 공유에서는 재실행하지 않는다.
