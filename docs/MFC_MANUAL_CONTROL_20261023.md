# 실제 수동 제어 연결 보고 — 2026-10-23

**최신 적용(04:55 KST): 사용자 승인 후 기존 flash/EEPROM을 보존하고 v0.4를 COM4에 업로드·검증했다. 실제 MANUAL_STATUS V=1 / AUX_RUN_MS=9500 / IDLE·초기 출력0을 조회했다.** [적용 보고·백업 위치](MFC_MANUAL_DEPLOYMENT_20261023.md). 아래 장비 없는 검증/미업로드 문구는 최초 구현 단계 이력이다. 수동 구동 자체는 아직 미시험이다.

사용자 ‘수동 버튼도 활성화’ 요구와 **MFC·Mega 수동 명령 추가/장비 없는 검증 승인**을 반영했다. 이전 Arduino 소스 수정 금지 조건은 이 수동 후보에 한해 변경됐다. 업로드·실제 COM·모터/서보·운영 API/DB·Git 변경은 승인되지 않았고 실행하지 않았다.

## 1. 결과와 현재 적용 범위

- 최신 MFC 후보: `mfc/x64/Release/ManufacturingHMI.exe` 및 Debug. 최신 UI·카메라 자동 설정·기존 자동 검사/저장·단일 Serial을 유지한다.
- 새 Mega 후보: `arduino/manual_v03_20261023/arduino/integration/main_aux_sorting/main_aux_sorting.ino`. **전체 `manual_v03_20261023` 폴더의 상대 경로가 필요하다.**
- 원본 v0.3은 이전 별도 영역에 보존했다. 원본19개 소스/시험 해시를 기록했고 기존 후보의 과거 Arduino 폴더도 덮어쓰지 않았다.
- 펌웨어 표기는 `v0.4 MANUAL_V1 LABEL_SIDE_REQUIRED`. 새 수동 명령만 추가한 v0.3 기반 후보이며 별도 ESTOP 시험 ZIP을 대체했다고 주장하지 않는다.
- 최신 적용에서 COM4의 `MANUAL_STATUS V=1`을 확인했다. MFC는 현재 연결에서도 해당 지원 보고와 세션·상태를 확인한 후 수동 버튼을 허용한다. GUI만 강제로 켜지 않는다.

## 2. 조작 위치와 기능

**점검·설정 → 상세 MCU 점검 → 아래 수동 패널.**

| 기능 | 조작 | 현재 소프트웨어 조건 |
| --- | --- | --- |
| 점검 모드 진입 | 명시적 실제 수동 조작 확인 후 MODE BENCH 요청 | 최신 MCU 상태·출력 종료, 기존 모드 조건. 이 버튼만으로 이동 없음 |
| 메인 벨트 | PWM·ms 입력 → 짧게 이동 | PWM1..192, 시간1..5000ms, 기본128/300ms. 정방향만 |
| 보조 벨트 | PWM·ms 입력 → 정회전 또는 역회전 | 같은 범위. 기존 방향 전환/재출발 OFF 간격 유지 |
| 서보1·2·3 | 각도 입력 → S1/S2/S3 이동 | 0..180도 및 MCU의 실제 개별 허용 범위. 자동 HOME/EJECT·가이드 preset·속도 유지 |
| 미세 조정 | -5 / +5 / -1 / +1 | 마지막 MCU 보고 명령 목표가 알려진 서보에만 허용. 물리 축 위치 기반 아님 |
| 정지 | 어느 벨트의 전체 정지 또는 상단 운전 정지 | 기존 우선 STOP으로 두 벨트·예약·진행 서보 명령 취소. 실제 전원 차단과 별개 |
| LIVE 복귀 | 기존 MODE LIVE 요청 | 자동 HOME/START 없음. HOME 등이 미준비이면 시작은 계속 차단 |

수동 진입의 일반 순서: COM/최신 STATUS 확인 → 상세 창 상단 SESSION 등록(필요한 경우) → 점검 모드 진입 → 수동 지원/외부 세션/IDLE·출력 종료 확인 → 개별 조작. STOP/FAULT이면 먼저 기존 오류 복구를 마친다. 검사 종료 회차는 비움 확인·CLEAR 전에는 수동 조작하지 않는다. 수동 조작 자체에 HOME이 필수는 아니며 첫 서보 각도는 사용자가 명시적으로 확인한다.

한 번에 한 장치만 움직인다. 현재 수동 명령이 끝나기 전 새 이동을 막으며 STOP은 가능하다. 명령 목표/출력 종료 보고는 물리 위치·배출 성공의 증명이 아니다.

기존 v0.3의 `MOVE2 ms`는 자동 추가 이송시간을 변경하므로 버튼에 그대로 연결하지 않았다. 새 메인 수동 명령은 원래 timed-calibration 출력 함수를 사용하면서 자동 PWM/SET_MOVE2/센서 지연 등을 쓰지 않는다.

## 3. MCU 명령과 응답

| 요청 | 의미 |
| --- | --- |
| `MANUAL session token MAIN pwm ms` | 별도 시간 제한 메인 수동 이동 |
| `MANUAL session token AUX signed_pwm ms` | 별도 시간 제한 보조 정·역 수동 이동 |
| `MANUAL session token SERVO index deg` | 서보1·2·3 명령 목표 이동 |
| `PING session` | 기존 PING 재사용. 동작 직전과 약1초마다 송신 |
| `!` | 기존 우선 STOP 재사용 |

MCU는 실제 BENCH·IDLE·회차0·자동/검사/이송 예약 없음·출력 종료·보조 준비 및 복구 조건·세션·token·입력 범위를 재검사한다. MFC의 GUI 제한만 믿지 않는다.

`MANUAL_ACK`는 접수, `MANUAL_DONE ... PHYSICAL=UNMEASURED`는 명령 진행/출력 종료다. `MANUAL_STATUS V=1`은 지원 버전·세션·token·ACTIVE·각 서보의 명령 목표를 보고한다. MFC는 송신 기록만으로 완료 표시하지 않고 세션/token/종류·서보 목표·후속 완전한 STATUS/출력 종료를 확인한다.

- 잘못된/이전/중복 token·다른 세션은 재실행하지 않는다.
- 수동 중 START·다른 수동/설정 명령은 제한한다. STOP·조회·PING은 계속 처리한다.
- 구동시간은 실제 PWM ON에서 계산하며 재출발 대기를 포함해 부풀리지 않는다.
- MCU는 수동 중2500ms PING 만료 시 FAULT/전체 취소한다. MFC도 PONG·전체 STATUS·수동 상태 보고 소실을 감지하면 우선 STOP한다.
- 오류·STOP·재부팅·단절 후 늦은 결과는 기존 회차를 되살리거나 자동 재출발시키지 않는다.
- STOP 후 잠금 해제는 기존 비움/복구/CLEAR 응답을 그대로 요구한다. 사용자 비움 확인을 생략하지 않는다.

## 4. 실제 변경 파일·접점

| 파일 | 변경 |
| --- | --- |
| `Models/ManualControlProtocol.h` | 새 엄격한 수동 payload/wire 숫자·범위·토큰 파서 |
| `Models/MachineStatus.h` | 지원 확인·수동 세션/token/ACTIVE/목표/수신 시각 추가 |
| `Core/CDataManager.h/.cpp` | ManualBlockedReason, 검증된 MANUAL_STATUS 해석·부팅/단절 무효화. 보조 PWM/예약 부호를 진단 표시로 보존하며 준비는 여전히 출력0 필요 |
| `Core/CCommandManager.h/.cpp` | typed MANUAL 송신·PING·ACK/DONE/목표/STATUS 확인·기한/STOP/오류 처리 |
| `Communication/CSerialManager.cpp/.h` | 기존 단일 송신 큐에서 엄격한 MANUAL만 추가 허용. 세션·STOP 잠금·결과 송신 우선순위 유지. 임의 원시 명령 허용 아님 |
| `Dialogs/CManualDlg.h/.cpp` | 기존 패널에 실제 BENCH/LIVE 접점, PWM/ms, 3서보 각도·미세 조정·전체 STOP. 시연 출력으로 실제 상태를 대체하지 않음 |
| `ManufacturingHMI.vcxproj` | 새 프로토콜 헤더 등록 |
| 새 펌웨어 폴더의 `MainAuxController.cpp`, `ManualControl.inc` | 수동 분기·제한 시간/heartbeat/보고. 원본 메인·보조 함수 재사용 |
| `tests/integration/manual_control_check.cpp`, `run_manual_control_checks.cmd` | MemoryChannel 수동/세션/STOP/실패·지원 확인 검증 |
| `tests/integration/mfc_ui_integration_check.cpp` | 구형 펌웨어 차단·확인 후 버튼 활성·실제 typed payload·잘못된 입력·STOP UI 시험 추가 |
| `tests/integration/final03_status_check.cpp` | 기존 가상 미래 시각 검증 뒤 실제 MemoryChannel 시계로 전환할 때 시계가 따라올 때까지 대기. 제품의 역행 시각 차단은 그대로 유지 |
| 새 펌웨어의 `tests/final_handoff/manual.cpp`, `run_checks.cmd` | 실제 통합 소스에 대한 새22그룹, 기존 회귀 실행 |
| `tests/integration/verify_ui_mcu_sources.py` | 승인된 Serial2파일만 기존 보호 예외로 명시. 원본 전체/다른 보호 파일과 별도 v0.3 원본/보조·설정 해시 계속 대조 |

위 MFC 경로의 기준은 `mfc/ManufacturingHMI/`다. 기능별 전체 변경 파일·해시는 기존 `UI_MCU_SOURCES_20261023.json`에 누적하고 수동 작업 시작 원본은 `MANUAL_CONTROL_BASELINE_20261023.json`에 별도 보존했다. 새 기록·설명서·README/AGENTS 등 문서 변경은 코드 변경과 구분한다.

## 5. 검증

실제 실행 기록은 `build/verification/manual-*`에 있다. 모의/소프트웨어 결과이며 물리 구동 성공으로 기록하지 않는다. 포함 관계가 있는 assertion 수는 합산하지 않는다.

- Mega 컴파일 성공: 프로그램57,852bytes, SRAM6,504/8,192(79%), 잔여1,688bytes. 원본 대비 SRAM196bytes 증가·메모리 경고 유지.
- 기존 메인96그룹, 최종 smoke, S1 guard6, 센서 guard3, 라벨 SIDE23, 새 수동 MCU22그룹 통과.
- MFC Debug/Release x64 빌드 성공.
- 새 MemoryChannel 수동136검사: 입력 범위/주입·구형 지원 미확인 차단·세션/token·응답/물리 구분·타입/각도 불일치·동시 요청 차단·STOP 우선·PONG/STATUS/수동보고 소실·재부팅/단절·보조 역방향 출력 표시.
- 기존 PC Release/Debug 각43, MFC111(기존94 포함), 최신 UI102/실패0, FINAL-02 113·일반 준비/복구172·혼합 자동87·시작 설정48 회귀 통과.
- 기존 원자 STATUS401 검증 최종 재실행 통과. 역행 시각·부분 보고·만료·실제 변경 차단 유지.

초기 발견·해결: Release 실행 파일 잠금은 사용자 종료 후 빌드, 최초 수동 PING 응답 대기 시작 누락은 코드 보완 후 검증, UI 모의 송신 개수는 자동 STATUS 조회를 포함하도록 시험 기대 보완. 기존 STATUS 시험의 미래 가상시각/실제시각 혼용은 시험에서 전환 시각을 맞췄으며 제품 차단 조건을 완화하지 않았다.

API·DB·Flask·YOLO/OpenCV·실제 저장 대상/기준·자동 센서 시간·서보 기준 각도는 변경하지 않았다. 이전 저장 검증을 새로 실행했다고 기록하지 않는다.

## 6. 아직 하지 않은 것

- 새 펌웨어 업로드·실제 COM/모터/서보·전원 조작.
- 실제 수동 PWM/방향/시간/서보 이동·서보3 고장 진단·S2 배출 조정.
- 실제 ESTOP NC 지원 결합. 이 후보는 v0.3 기반이며 별도 NC 시험 ZIP과 차이를 유지한다.
- 메모리/장시간/기구 충돌·물리 정지 성능 검증.
- 운영 데이터 변경·Pi 배포·Git 커밋/푸시/PR/병합.

다음 실물 단계는 사용자 별도 승인 후 현재 펌웨어/ESTOP 조건 대조·업로드·지원 보고·수동 기능을 확인하는 것이다. 이미 완료한 전체 Arduino/카메라 개별 시험을 처음부터 반복하는 계획은 아니다.
