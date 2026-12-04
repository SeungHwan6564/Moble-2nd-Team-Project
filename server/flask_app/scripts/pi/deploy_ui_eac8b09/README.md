# Pi 실제 조회 웹 UI 배포 도구 — eac8b09 고정본

김승환이 2026-10-21 Pi에 실제 적용한 배포 도구다. [적용 결과·현재 실행 경로](../../../docs/PI_UI_DEPLOYMENT_2026-10-21.md)를 먼저 읽는다. 이미 적용된 Pi에 일상 실행 목적으로 재적용하지 않는다.

## 배포 범위

- 소스는 `eac8b096dacc29ed08106990abb4c539ce163056` 고정이다. 이후 문서 커밋이 최신이어도 실행 소스 버전과 구분한다.
- 실제 API 웹에 필요한 코드·템플릿·정적 파일과 버전 표시 총 15파일만 포함한다. `preview_data.py`, `history_export.py`, DB 모델/관리 도구·시험 자료는 제외한다.
- 기존 `~/flask_web_b2e1037`의 Flask 설정을 비공개로 복사하고 같은 Python 가상환경을 재사용한다. 새 실행 경로는 `~/flask_web_eac8b09`다.
- 새 실행본의 미리보기를 false로 강제하고 실제 화면만 연다. 실제 CSV는 아직 API 연결 전이므로 비활성/501을 유지한다.
- 새 파일·설정 복사본·로그/PID를 만들고 해당 Flask를 전환한다. API 서버·MySQL·DB 구조/데이터/계정/권한은 변경하지 않는다. sudo·패키지 설치·재부팅 자동 실행 설정도 하지 않는다.

## 고정 패키지 만들기

실제 설정·비밀번호·생성 ZIP은 Git에 올리지 않는다. 저장소 루트에서 Python 표준 라이브러리와 Git만 사용해 생성한다. 아래는 **PC PowerShell** 예시이며 `python`은 설치된 Python 3이다. 출력 폴더가 이미 있으면 중단하므로 기존 파일을 덮어쓰지 않는다.

```powershell
python server/flask_app/scripts/pi/deploy_ui_eac8b09/build_package.py .setup-local/pi_flask_ui_eac8b09
python .setup-local/pi_flask_ui_eac8b09/deploy_ui.py --verify-only
```

생성한 `flask-ui.zip`, `package.sha256`, `deploy_ui.py`를 같은 폴더로 유지한다. 패키지에는 각 파일의 SHA-256과 소스 버전이 들어 있다. 이 빌더는 작업 폴더의 미커밋 코드가 아닌 고정 Git 소스를 읽는다.

## 기존 b2e1037 Pi 환경에 전송·적용

**PC PowerShell**, 저장소 루트에서 실행한다. IP·사용자명은 이번 시험 환경 예시이며 다른 내부망에서는 실제 값으로 바꾼다.

```powershell
scp -r .setup-local/pi_flask_ui_eac8b09 moble@192.168.0.204:~/
ssh -t moble@192.168.0.204 "python3 ~/pi_flask_ui_eac8b09/deploy_ui.py"
```

기존 배포 버전·폴더·설정·가상환경과 새 화면을 먼저 검사한다. 5001 포트의 프로세스가 해당 사용자의 기존/새 `run.py`임을 확인할 때만 전환한다. 상대 경로 수동 실행도 지원한다. 다른 프로세스나 확인할 수 없는 소유자는 종료하지 않는다.

전환 후 health·최신 HTML·CSS/JS 일치·미리보기 404·실제 CSV 501을 검사한다. 실패 시 새 프로세스 소유를 확인해 종료하고, 기존 Flask를 중지했던 경우 빈 포트에서 기존 실행본 복구를 시도한다. 복구 성공을 자동 보장하지 않으며 실패 시 로컬 로그로 확인한다. 원시 설정·비밀번호·로그를 공유하지 않는다.

## 현재 실행본 관리

- Pi `~/flask_web_eac8b09/flask.pid`, `flask.log`, `DEPLOYMENT_RESULT.json`이 새 실행 기록이다. 성공 시 실제 PID를 출력하며 과거 PID를 고정해 사용하지 않는다.
- SSH 종료 후 유지하지만 Pi 재부팅 후 자동 시작하지 않는다.
- `.venv`가 기존 폴더의 가상환경을 가리키므로 **`~/flask_web_b2e1037`을 삭제하지 않는다.** 기존 폴더는 현재 서비스 소스가 아닌 복구·런타임 보존용이다.
- 이전 `link_flask_api_b2e1037.py`는 이 새 실행본용 도구가 아니다. 새 설정을 변경할 때 현재 폴더와 실제 실행 프로세스를 먼저 확인한다.
- 같은 고정 버전 재실행은 소스가 동일하고 지정된 새 Flask가 실행 중이면 검증 후 종료한다. 다른 버전·수정된 파일·다른 설치 구조를 강제로 덮어쓰지 않는다.
