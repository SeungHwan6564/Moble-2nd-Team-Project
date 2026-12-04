# 2026-10-24 — Pi 이전 도구와 결합 코드 구분

이 폴더는 공통 server/api·server/flask_app에서 Pi용 실행본을 생성·설치하는 도구다. 별도의 두 번째 API 소스가 아니다. PC 서버는 보존하며 MFC·카메라·YOLO/OpenCV는 Windows 검사 PC에 남는다. [현재2·3·4 결합 내용](../../docs/COMBINED_234_RELEASE_20261024.md).

이미 이전한 Pi에는 install/configure를 반복하지 않는다. UNKNOWN 기능은 새 API·Flask를 교체해야 적용된다. 기존 appsettings.Local.json·web/.env·.venv·storage/inspection-images·DB는 유지한다. [설치된 Pi 갱신 절차](../../docs/PI_UPDATE_UNKNOWN_20261024.md). 이 환경에서 확인한 DB 앱 계정은 inspection_api이며 SSH 계정 moble과 다르다. 실행본·실제 PNG·개인 설정은 Git 게시 대상이 아니다. 실제 Pi 교체/실물 시험은 아직이다.

> **Pi 전용 이전 자료 / PC 백업 유지**
> 이 문서는 `server/api/`·`server/flask_app/` 공통 소스에서 Pi용 배포 묶음을 생성·설치하는 절차다. 기존 PC 서버를 삭제하거나 Pi 설정으로 덮어쓰지 않는다. MFC/카메라는 Windows 검사 PC에 남는다.
> Git에는 소스·도구·문서만 포함한다. 실행본·의존성·실제 PNG는 PC에서 만든 USB 묶음으로 별도 이동한다. **실제 Pi 설치·운영 전환은 아직 미실행**이며 수동 확인 후 전환한다.

# Pi 서버 이전 도구 — 2026-10-24

PC 서버는 백업용으로 유지하고 Pi에 API·Flask·이미지를 배치하는 도구다. **현재는 준비·PC 검증 단계이며 실제 Pi 설치/실행 완료가 아니다.** 기존 Pi MySQL은 그대로 사용하고 DB 초기화·스키마 변경을 하지 않는다.

GitHub에는 도구·공개 설정·상세 절차만 포함한다. Linux ARM64 실행본·wheel·실제 PNG·DB 비밀번호는 포함하지 않는다. 사용자 PC에는 이 도구로 준비한 별도 USB 묶음이 있다. 새 checkout에서는 아래 명령으로 다시 만든다.

## USB 묶음 생성 — Windows PC

전체 저장소를 내려받고 VS/.NET SDK(global.json 기준)·Python/pip와 인터넷을 준비한다. **기존 이미지 폴더의 실제 경로**를 ImageSource로 지정한다. 예시는 해당 PC에 맞게 바꾼다.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\server\pi_migration\build_usb_bundle.ps1 -ImageSource 'D:\검사자료\inspection-images' -Python python
```

출력은 기본 `build/pi-migration/Pi_서버이전_20261024`다. 이미 있으면 덮어쓰지 않으므로 보관 후 다른 `-OutputDirectory`를 지정한다. 서버 소스는 `server/api`, Flask는 `server/flask_app`을 사용한다.

빌드 도구가 ARM64 자체 포함 API와 Python 3.11/3.13 ARM64 의존성을 준비하고, Flask 운영 31파일·기존 PNG 사본·설치 도구·실제 경로로 치환한 안내서를 묶는다. 원본 사진과 PC 설정을 변경하지 않는다. 실제 이전 전 저장/PC API를 멈추고 생성 폴더의 `PC_이미지최종복사.ps1`을 다시 실행한다.

## Pi에서 진행

생성된 폴더 전체를 USB → Pi 홈으로 복사한다. [처음부터 이전 절차](01_처음부터_서버이전_따라하기.md)에 폴더 복사·OS 항목 준비·기존 실행 종료·설치·DB/IP/경로 설정·MFC 주소 전환·실제 저장 시험·선택적 systemd 자동 시작을 적었다. 상세 경로는 생성된 USB 안내서에서 확인한다.

```bash
cd ~/Pi_서버이전_20261024
python3 pi_setup.py check
python3 pi_setup.py install
python3 pi_setup.py configure
```

그 뒤 별도 Pi 터미널에서 `start-api`, `start-web`, `status`를 순서대로 실행한다. `enable-services`는 수동 실행을 확인한 뒤 선택한다. 기존 프로세스·서비스·설정을 자동 종료/덮어쓰지 않는다. 64비트 Raspberry Pi OS와 Python 3.11/3.13 대상이다.

[오류 해결·PC 복귀](02_오류해결_백업복귀.md) · [검증/미검증](검증결과_20261024.md). PC 백업 복귀 때 Pi에서 새로 저장된 PNG도 PC에 추가해야 한다. DB는 같은 Pi DB를 유지한다.
