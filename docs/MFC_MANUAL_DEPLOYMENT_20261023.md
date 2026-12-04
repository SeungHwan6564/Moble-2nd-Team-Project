# 수동 펌웨어 실제 적용 — 2026-10-23

## 최종 결과

사용자가 기존 프로그램 보존 후 적용을 지시하고 보조 자동 구동시간9.5초를 명시 승인했다. MFC 종료 확인 후 COM4 Mega2560에 **v0.4 MANUAL_V1 LABEL_SIDE_REQUIRED**를 업로드했다. 외부 모터·서보 전원은 사용자 지시로 유지했다. 구동 명령은 보내지 않았다.

- 최종 flash57852bytes 쓰기 및 읽기 검증 성공.
- 실제 STATUS: IDLE / BENCH / SESSION=BENCH_LOCAL / PASSAGE=0 / REQUEST=0.
- 실제 MANUAL_STATUS V=1 / ACTIVE=0 / RESULT=READY / MAX_MS=5000.
- 실제 AUX_RUN_MS=9500, TOP 전달8000/SIDE4500, AUX 시작지연6000/1000.
- 메인 PWM0·보조 PWM0/예약0, S1/S2 SIGNAL0·KNOWN0. 이는 명령/출력 보고이며 물리 정지/위치 계측이 아니다. S3의 물리 위치·유지 토크는 확인하지 않았다.
- 라벨 SIDE 필수·라벨 경로 고정·두 원인 기록 정책 유지.
- 질의는 STATUS / LINK_STATUS뿐. SESSION·HOME·START·RESUME·MANUAL은 송신하지 않았다. COM4를 닫아 MFC에서 다시 연결할 수 있다.

최종 프로그램: `arduino/manual_v03_20261023/build/mega/main_aux_sorting.ino.hex`

SHA256: `c46bb35eadcef95c0517e40c4e9abe5967e1073b4b38c67f3ffade55210cd009`

## 기존 프로그램 보존

후보 폴더와 나란한 **로컬 전용** `../mega-firmware-backup-20261023-044251/`에 보존했다. Git/공유 대상에 포함하지 않는다.

- `installed-flash.hex`: 실제 이전 장비 flash262144bytes(boot 영역 포함), checksum 확인.
- `installed-eeprom.hex`: EEPROM4096bytes 읽기 백업. 이번 업로드는 EEPROM/퓨즈/bootloader를 쓰지 않았다.
- `installed-application-restore.hex`: boot 영역 제외 이전 실제 프로그램 이미지.
- `v03-source.zip`, `v03-source/`: 이전 참조 소스19개 및 해시, 원본 그대로.
- `installed-v03-reconstructed-source/` 및 빌드: 실제 이전 장비가 보조8000ms였음을 반영한 별도 복원 소스. 원본을 바꾸지 않았고 이전 장비의 프로그램54948bytes와 전 바이트 일치함을 확인했다.
- `backup-manifest.json`: 이미지별 SHA256·비교 결과·출처.
- `v04-9500-upload-verify.log`, `v04-9500-boot-status.log`: 최종 적용/조회 원시 기록.

이전 장비 배너는 v0.3 LABEL_SIDE_REQUIRED였다. 이전 참조 소스9500ms와 실제8000ms가 달랐고,8000ms 복원 빌드는54948bytes 모두 일치했다. 사용자 선택으로 새 펌웨어는9500ms를 적용했다. RAM의 이전 SESSION·회차·HOME 확인은 업로드/재시작으로 초기화되며 이전 준비 완료를 새 부팅에 재사용하지 않는다.

## 발견·해결한 빌드 경로 문제

Arduino는 cpp를 build/sketch에 복사한다. 이전 외곽 `build/manual-mega`에서 `../../../sorting/...`가 같은 후보의 과거 보조8000ms 파일을 먼저 선택했다. 코드상 별도 보조 소스는9500ms였지만 첫 업로드 후 실제 응답이8000ms여서 발견했다. 첫 기록/이미지도 백업에 남겼다. 그 상태를 최종 적용 성공으로 취급하지 않는다.

`arduino/manual_v03_20261023/.../compile.ps1`을 최소 보완했다.

1. 기본 빌드를 해당 펌웨어 폴더의 build/mega로 지정.
2. 실제 compiler dependency에서 MAIN·AUX·ManualControl이 해당 폴더 소스인지 검증.
3. 다른 소스가 선택되면 빌드 결과가 있어도 실패 처리하여 업로드 금지.

최종 빌드는 의도한9500ms 소스를 사용한 것을 dependency로 확인하고 다시 업로드했다. **실제 장비에서도9500ms 응답을 확인했다.** 알고리즘/핀/서보각·속도·메인 시간·MFC 제품 소스는 이번에 바꾸지 않았다.

검증: 올바른 source tree Mega 빌드 성공, 잘못된 외곽 빌드 거부 시험 성공, 기존 메인96·smoke9500ms·S1 guard6·센서 guard3·라벨23·수동22그룹 재실행 통과. SRAM6504/8192(79%), 잔여1688bytes 경고 유지. 새 실제 수동 구동/장시간 검증으로 해석하지 않는다.

## 지금 MFC에서 사용할 순서

1. 같은 최신 MFC 실행 → 점검·설정 → COM4 /115200 연결.
2. 상세 MCU 점검 → SESSION 등록. 확인1과 최신 준비 보고를 기다린다.
3. 아래 점검 모드 진입에서 실제 수동 조작 확인 후 수동 패널을 사용한다.

수동에 HOME은 필수가 아니다. 최초 서보 각도는 축 위치 미계측 상태에서 실제로 움직일 수 있으므로 확인 창을 거친다. ±1/±5는 알려진 마지막 명령 목표 기준이다. GUI만 강제 활성화하지 않고 MCU 지원/세션·BENCH·IDLE/회차0·출력·복구 조건을 확인한다. 실제 버튼 활성/구동 관측은 다음 사용자 시험 항목이다.

자동 운전은 별도의 운전 준비와 유효한 서버 작업이 필요하다. 앞서 확인된 서버 DB/current503은 이번 업로드로 해결되지 않았다. 서버 작업 제약을 수동 기능에 추가하지 않으며 START 제한을 우회하지 않는다.

미실행: 수동 모터/서보 동작, HOME/START/복구, 제품 투입, MFC 재실행 후 버튼 실물 확인, ESTOP NC 결합, 서보3/S2 보정, 운영 DB/Pi/Git 변경.
