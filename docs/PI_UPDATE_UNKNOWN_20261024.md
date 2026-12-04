# 설치된 Pi의 UNKNOWN 보류 저장 업데이트

이미 Pi 설치·설정을 마친 환경용이다. 기존 DB를 초기화하거나 `install`·`configure`를 다시 실행하지 않는다. 이 문서 작성만으로 실제 Pi에 적용된 것은 아니다.

## 포함 내용

`pi_update34_20261024.zip`에는 Linux ARM64 API 실행본과 변경된 Flask 운영 파일이 들어 있다. 사진·DB·개인 설정·Python 의존성은 포함하지 않는다. 기존 Pi의 `.venv`와 설정·이미지를 유지한다. 폴더·파일 이름은 영문이다.

## Pi에서 수동 적용

1. 진행 중인 검사를 끝내고 저장 상태를 확인한다. MFC를 종료하고 Pi의 API·Flask 실행 창에서 각각 Ctrl+C로 종료한다.
2. ZIP을 Pi 홈 폴더로 옮긴다. 아래 압축 해제는 새 `pi_update34` 폴더가 없는 상태에서 한 번만 수행한다. 이미 있으면 이전 사본과 섞지 않고 별도 보관 후 진행한다.

```bash
cd ~
python3 -m zipfile -e pi_update34_20261024.zip .
cd ~/pi_update34
```

3. 파일 무결성을 확인한다. 실패하면 복사를 진행하지 않는다.

```bash
python3 - <<'PY'
import hashlib, json
from pathlib import Path
root = Path.cwd()
files = json.loads((root / 'manifest.json').read_text())['files']
for name, expected in files.items():
    path = Path(name)
    assert not path.is_absolute() and '..' not in path.parts
    assert hashlib.sha256((root / path).read_bytes()).hexdigest() == expected, name
print('Verified:', len(files))
PY
```

4. 기존 실행 코드·설정을 백업한 후 새 API·웹 파일만 복사한다. 아래 백업 폴더에는 기존 비밀번호 설정도 포함되므로 사용자 전용 폴더로 만든다.

```bash
umask 077
update_backup="$HOME/moble-server-backup-$(date +%Y%m%d_%H%M%S)"
mkdir "$update_backup"
cp -a ~/moble-server-pi/api "$update_backup/"
cp -a ~/moble-server-pi/web "$update_backup/"
cp -a ~/pi_update34/payload/api/. ~/moble-server-pi/api/
cp -a ~/pi_update34/payload/web/. ~/moble-server-pi/web/
chmod u+x ~/moble-server-pi/api/Manufacturing.Server
printf 'Backup: %s\n' "$update_backup"
```

묶음에는 `appsettings.Local.json`과 `.env`가 없으므로 기존 DB 계정·비밀번호·경로·IP는 유지된다. `storage/inspection-images`와 `.venv`도 교체하지 않는다.

5. Pi 터미널 또는 SSH 창 두 개에서 기존 실행 방법으로 재시작한다.

첫 번째 창:

```bash
cd ~/pi_server_ascii
python3 pi_setup.py start-api
```

두 번째 창:

```bash
cd ~/pi_server_ascii
python3 pi_setup.py start-web
```

6. PC 브라우저에서 DB 연결 `http://192.168.0.204:5000/api/v1/database/health`, 웹 `http://192.168.0.204:5001`을 확인한다. 웹은 강력 새로고침(Ctrl+F5)으로 새 스크립트를 받는다.
7. 3·4번이 수정된 MFC를 연결한다. 새 검사 자동 전환과 미인식 보류 1건의 회차·TOP 사진 저장/조회를 확인한다. 기존에 전송하지 않았던 UNKNOWN은 이번 업데이트만으로 소급 저장되지 않는다.

문제가 있으면 API·Flask를 종료하고 표시된 백업 경로를 확인한 뒤 기존 api/web을 별도로 복원한다. 업데이트 이후 저장된 사진·DB 기록은 임의 삭제하지 않는다.

실제 Pi 설치·카메라·장비 시험은 이 묶음의 PC 교차 빌드·격리 DB 시험과 별개다. 2번의 확대·핀 검출 이미지 병합은 별도 인계 사항이다.
