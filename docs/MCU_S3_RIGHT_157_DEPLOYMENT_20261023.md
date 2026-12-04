# S3 오른쪽 157° 적용 — 2026-10-23 14:07 KST

사용자가 오른쪽 배출 각도를 157°로 조정했고 해당 소스를 확인한 뒤 업로드하도록 지시했다. 현재 로컬 실행 후보만 수정·적용했으며 Git 커밋·푸시·브랜치 변경은 하지 않았다.

## 실제 변경

- `sorting/bench/aux_sensorless_main_bridge_D11/aux_sensorless_main_bridge_D11.ino`: 사용자가 변경한 RIGHT_SLOT=157000L을 유지했다. 과거 160° 주석과 설정 안내 R=160만 157°로 맞췄다.
- `tests/final_handoff/smoke.cpp`: 중앙5°·좌60°·우157° 설정과 렌즈 불량의 실제 RIGHT 명령 목표157000을 검증한다.
- 메인 통합 및 보조 README의 현재 설정을 우157°로 갱신했다.
- 메인 소스·Settings·ManualControl·핀·센서 지연670/900ms·정상 MCP 추가이송2500ms·전달8000/4500ms·보조 시작지연6000/1000ms·중앙5°·좌60°·PWM192·보조9500ms·명령 변화율60°/s는 그대로다.

## 백업·실제 업로드

MFC·시리얼 모니터 종료를 사용자에게 확인했다. 외부 전원은 사용자 기존 방침대로 유지했다. COM4의 ATmega2560(signature 1E9801)을 확인하고 기존 flash262144bytes·EEPROM4096bytes를 읽어 보존했다. 기존 프로그램 영역은 이전 v0.4/우160°/보조9500ms 빌드와 모든 바이트가 일치했다. EEPROM을 쓰거나 퓨즈/bootloader를 변경하지 않았다.

같은 후보의 공식 `arduino/integration/main_aux_sorting/compile.ps1`로 MAIN/AUX/ManualControl 실제 dependency를 확인한 빌드를 사용했다. 새 flash57852bytes 쓰기 및 읽기 검증 성공. 새 HEX SHA256: `39d2a0bed0f9659fb6390699acf36f74cf0ccbf8bb17d9b214a03546dd039485`.

백업·새 HEX·소스 해시·원시 로그는 로컬 전용 `build/verification/s3-right-157-20261023/`에 보존했다. `deployment-manifest.json`이 아티팩트 대응표다. 이는 실행 데이터이며 Git 공유 대상이 아니다.

## 실제 확인·미검증

- 컴파일: flash57852bytes, SRAM6504/8192bytes(79%, 기존 경고 유지).
- 장비 없는 시험: 기존 메인96, 최신 smoke(우157° 목표 포함), S1 guard6, sensor guard3, label SIDE23, manual22 모두 통과.
- 업로드 뒤 실제 질의는 STATUS/LINK_STATUS만 송신했다. v0.4 MANUAL_V1 LABEL_SIDE_REQUIRED, IDLE/BENCH·PASSAGE0·MAIN/AUX PWM0·예약0·STOP_LATCH0·AUX9500ms·HOME1/2 준비0을 확인하고 COM4를 닫았다.
- HOME/START/RESUME/수동 이동·자동 분류 명령은 보내지 않았다. 새157°의 실제 축 위치·분류 성공 여부는 이번에 시험하지 않았다.
- 재부팅으로 RAM SESSION/HOME 준비가 초기화됐다. 사용자가 MFC에서 다시 연결하고 명시적으로 운전 준비를 요청한 뒤 사용한다. 자동 HOME/START는 실행하지 않는다.
