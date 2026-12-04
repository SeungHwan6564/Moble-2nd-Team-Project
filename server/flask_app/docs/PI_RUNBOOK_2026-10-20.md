# Pi Flask 실행 상태와 API 담당자 인계

2026-10-20 / 김승환 → 우지훈 담당자 참고

**최신 실행본 안내 — 2026-10-21:** eac8b09 최신 UI를 `~/flask_web_eac8b09`에 실제 적용했다. [현재 배포·관리 안내](PI_UI_DEPLOYMENT_2026-10-21.md)를 우선한다. 이 문서 아래 b2e1037 경로·수동 실행·전용 API 주소 변경 도구는 이전 배포 이력이다. 새 실행본에 해당 전용 도구를 사용하지 않는다. 기존 폴더는 공유 가상환경과 복구용이므로 삭제하지 않는다.

## 2026-10-21 구 배포본 재실행 확인 — 최신 UI 적용 전

Pi SSH(22)는 연결되나 Flask(5001)는 연결 거부인 상태를 PC에서 확인했다.
사용자가 기존 배포 폴더에서 `.venv/bin/python run.py`로 수동 실행한 뒤 웹 화면 표시를 확인했다.
이 수동 실행은 터미널을 유지해야 하며 기존 PID 파일을 갱신하지 않는다. 10/20 백그라운드 실행 기록과 구분한다.
당시 재부팅 자동 실행과 최신 UI·CSV의 Pi 적용은 하지 않았다. 이후 최신 UI는 새 폴더에 적용했으며 [현재 배포 결과](PI_UI_DEPLOYMENT_2026-10-21.md)를 우선한다. 실제 이력 CSV는 여전히 API 연결 전이다.

## 10/20 실행 위치 — 이전 배포 이력

| 구성 | 위치·상태 |
| --- | --- |
| SSH 관리 | moble@192.168.0.204, 포트 22 |
| Flask | Pi ~/flask_web_b2e1037, 소스 b2e1037, 웹 포트 5001 |
| API | 우지훈 PC http://192.168.0.101:5000 |
| DB | Pi Docker component-mysql, Pi OS 127.0.0.1:3306, component_inspection |
| API 주소 설정 | Pi Flask .env의 API_BASE_URL |
| 실행 기록 | Pi 배포 폴더의 flask.pid / flask.log |
| 자동 실행 | 현재 백그라운드 실행은 SSH 로그아웃 후 유지. 재부팅 자동 실행은 미설정 |

PC 브라우저에서 [Pi 웹](http://192.168.0.204:5001/inspections/1)을 연다.
같은 내부망이면 담당자 PC에서도 볼 수 있다. 브라우저 PC에 Flask를 따로 설치할 필요는 없다.
MySQL의 루프백 포트를 LAN에 추가 공개할 필요도 없다.

## 확인할 순서

1. Pi·API PC를 켜고 API와 기존 DB 접속 경로를 유지한다.
2. Pi 터미널에서 아래 읽기 요청으로 API에 도달하는지 확인한다.
3. Pi 웹을 새로고침해 API 서버·DB 읽기 연결이 각각 연결됨인지 본다.
4. 회차 1에서 MCP3008 / TOP PASS / LEFT DEFECT(핀 3,6) / RIGHT PASS / 최종 DEFECT를 확인한다.

~~~bash
curl --fail --silent --show-error http://192.168.0.101:5000/api/v1/health
curl --fail --silent --show-error http://192.168.0.101:5000/api/v1/database/health
~~~

API의 HTTP 200만으로 전체 검사 준비 완료로 보지 않는다.
DB health의 CONNECTED는 읽기 연결이며 schema_verified/ready_for_inspections=false는 그대로 해석한다.
현재 이미지는 NULL이고 자료는 SIMULATOR다.
원문 결과는 NG, 화면용 판정은 DEFECT다.
[실제 성공 기록](PI_PC_API_READ_TEST_2026-10-20.md)

## 이전 b2e1037 배포본의 API 주소를 바꿀 때 — 새 실행본에 적용 금지

지금 연결은 이미 완료돼 있다. 일상적인 화면 확인을 위해 다시 적용할 필요는 없다.
API PC IP가 바뀌거나 API를 같은 Pi OS로 옮겼을 때만 사용한다.
아래 도구는 **현재 b2e1037 배포 전용**이다. 새 clone/다른 PID 관리 방식에는 적용하지 않는다.

PC PowerShell에서 저장소 루트로 이동한 상태에서 도구를 전송한다.

~~~powershell
scp server/flask_app/scripts/pi/link_flask_api_b2e1037.py moble@192.168.0.204:~/link_flask_api_b2e1037.py
~~~

Pi의 SSH 터미널에서 실행한다. 아래 주소는 현재 PC API 예시다.

~~~bash
~/flask_web_b2e1037/.venv/bin/python ~/link_flask_api_b2e1037.py --api-url http://192.168.0.101:5000
~~~

도구는 API/DB health와 회차 1을 먼저 읽어 검증한다.
배포 커밋·가상환경·설정·해당 프로세스 소유를 확인한 뒤 .env 백업을 만들고
API_BASE_URL만 변경해 해당 Flask를 재시작한다.
다른 프로세스나 API·DB를 재시작하지 않으며 SQL을 실행하지 않는다.
PID는 매번 달라지므로 예전 숫자를 복사해서 kill하지 않는다.

변경 후 시작/검증에 실패하면 자동 복구를 보장하지 않는다.
출력한 STOP 안내와 배포 폴더의 flask.log, 원래 .env 백업을 로컬에서 확인한다.
.env·백업 내용이나 비밀번호를 로그/채팅/Git에 붙이지 않는다.
경로·커밋·PID가 맞지 않으면 강제로 우회하지 말고 현재 실행 방법부터 확인한다.

## 재부팅 후 또는 새 환경에서

이번에 실행 서비스의 재부팅 자동 시작은 설정하지 않았다.
현재 배포 폴더가 유지돼 있고 5001에 기존 프로세스가 없는지 확인한 후,
Pi 터미널에서 아래처럼 실행하면 터미널을 열어 둔 동안 웹을 제공한다.

~~~bash
cd ~/flask_web_b2e1037
.venv/bin/python run.py
~~~

이 수동 실행은 기존 PID 파일을 갱신하지 않는다. 따라서 주소 변경 도구와 섞어 사용하지 않는다.
다시 상시 서비스로 운영할 방법은 담당자와 준비할 다음 작업이다.
새 clone에 설치할 때는 [README의 새 개발 환경 절차](../README.md)를 따른다.
기존 Pi에 schema.sql·초기화/가상 로더·설정 덮어쓰기를 실행하는 과정이 아니다.

## 최종 API Pi 배포 시 합의할 것

- 실제 API 소스 커밋·ARM64 실행 방법·DB 읽기/저장 계정과 이미지 경로를 담당자가 기록한다.
- API도 같은 Pi OS에서 실행하면 Flask API_BASE_URL을 http://127.0.0.1:5000으로 변경한다.
- API를 Docker에 넣으면 OS·컨테이너 간 주소를 별도로 맞춘다.
- 포트는 Flask 5001 / API 5000으로 분리하고 같은 회차 조회를 다시 확인한다.
- 이후 저장·전체 목록·이미지·MFC/실물 통합을 각각 시험한다.

API DB 연결 문자열은 API 담당자의 로컬 비밀 설정에만 둔다.
Flask에는 DB 비밀번호를 전달하지 않는다.
API의 Pi 배포·최종 통합 완료는 이번 조회 성공과 구분한다.
