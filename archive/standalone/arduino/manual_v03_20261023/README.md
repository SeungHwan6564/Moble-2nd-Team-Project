# 수동 제어 확장 v0.4 — COM4 적용·실제 수동 구동 미시험

2026-10-23 사용자 승인: 기존 v0.3 자동 공정을 유지하고 MFC·Mega 수동 명령을 연결, 장비 없는 검증까지. 원본은 `conveyor-label-side-fix-20261022`에 보존했다. 이 폴더는 별도 복제본이며 원본/기존 다른 Arduino 폴더를 바꾸지 않았다.

**2026-10-23 04:55 KST 사용자 승인으로 COM4에 업로드·플래시 검증했다.** 기존 실제 v0.3 flash/EEPROM·소스/복원 빌드는 별도 로컬 백업에 보존했다. `MANUAL_STATUS V=1`, `AUX_RUN_MS=9500`, IDLE/초기 정지 출력 보고를 실제 조회했다. 수동 이동·HOME/START/RESUME은 보내지 않았다. 자세한 기록은 후보 루트 `docs/MFC_MANUAL_DEPLOYMENT_20261023.md`다. 이후 추가 업로드·구동은 별도 지시에 따른다.

## 구성

- `arduino/integration/main_aux_sorting/main_aux_sorting.ino`: 확장 후보 진입점.
- 같은 폴더 `MainAuxController.cpp` + 새 `ManualControl.inc`: 기존 통합 입구에 명시 수동 명령·타이머·상태 보고 추가.
- `Settings.h`, `arduino/bench/main_sorting_test/`, `sorting/bench/aux_sensorless_main_bridge_D11/`: 원본 v0.3과 동일. 일반 정상/불량/HOLD 알고리즘·핀·자동 시간/각도·속도·라벨 SIDE 정책 유지.
- `tests/final_handoff/manual.cpp`: 실제 통합 코드를 호출하는 호스트 모의22그룹.

이 폴더의 전체 상대 경로 구조가 필요하다. INO만 분리하지 않는다. 보존용 기존 최종 후보의 다른 Arduino 스케치를 이번 수동 확장본으로 혼동하지 않는다.

## 명령 계약

`MANUAL <external_session> <new_token> MAIN <pwm> <ms>`

`MANUAL <external_session> <new_token> AUX <signed_pwm> <ms>`

`MANUAL <external_session> <new_token> SERVO <1|2|3> <0..180>`

- MFC가 새 token을 발급한다. 세션 일치·미사용 증가 token만 접수한다. 중복/이전 token은 구동을 반복하지 않는다.
- MAIN은 정방향, AUX는 전기적 +/- 방향이다. PWM1..192, 구동1..5000ms, 기본 UI128/300ms. 시간은 실제 PWM ON 이후이며 기존 OFF 대기를 제외한다.
- SERVO는 명령 목표 각도만 변경한다. HOME/EJECT·자동 가이드 preset·속도를 덮어쓰지 않는다. 첫 attach 위치는 미계측이며 소프트웨어 속도 보장을 하지 않는다.
- 수동은 실제 BENCH·IDLE·회차0·자동 이송/검사/예약 없음·출력 종료·보조 준비 및 복구 조건을 요구한다. MFC는 물리 확인을 요구한다.
- 메인은 기존 timed-calibration 출력 함수를 사용하되 자동 `SET_MOVE2=2500`, PWM 설정 등을 쓰지 않는다. 외부 `MOVE2 ms`를 수동 버튼에 그대로 연결하지 않는다.
- 조작 중 다른 수동/START/설정 명령을 제한한다. STOP/!·DETACH·상태 조회·PING을 우선/허용한다. 현재 구현은 한 번에 한 장치만 이동한다.
- `PING <external_session>`을 동작 전·약1초마다 송신한다. MCU는 수동 중2500ms heartbeat 만료 시 두 벨트·서보 명령 진행을 취소하고 FAULT/기존 비움·복구 절차를 요구한다.
- `MANUAL_ACK`는 명령 접수, `MANUAL_DONE ... PHYSICAL=UNMEASURED`는 명령 출력/램프 종료다. 물리 배출·정지·축 위치 확인과 다르다.
- `MANUAL_STATUS V=1`이 기능 지원·마지막 token·ACTIVE·목표 각도를 보고한다. 원래 v0.3에는 이 계약이 없으므로 MFC의 실제 수동 버튼은 비활성으로 유지된다.
- 정상 종료 후 자동 START 없음. STOP 이후 자동 재전송/재출발/잠금 해제 없음. 기존 BENCH→VERIFYEMPTY→RESUME→CLEAR의 실제 보고가 필요하다.

## 컴파일만 수행

이 폴더에서:

```powershell
& .\arduino\integration\main_aux_sorting\compile.ps1 -BuildPath "$PWD\build\mega"
```

기존 설치 Arduino CLI/Servo 라이브러리를 사용하며 포트/업로드 명령은 포함하지 않는다. **이 펌웨어 폴더의 `build/mega`를 사용한다.** 과거 최종 후보 루트 `build/manual-mega`는 Arduino가 복사한 cpp의 상대 include가 외곽 보조 원본8000ms를 선택하는 문제가 확인됐다. 해당 과거 산출물은 업로드하지 않는다. helper는 실제 compiler dependency에서 이 폴더의 MAIN/AUX/ManualControl 소스가 선택됐는지 확인하며 다른 소스를 사용하면 실패한다. 최종 적용 빌드는 이 검사를 통과한9500ms 산출물이다.

호스트 시험은 이 폴더에서 `tests/final_handoff/run_checks.cmd` 실행. 기존 메인96·S1 guard6·센서 guard3·라벨23·최종 smoke와 새 수동22그룹을 검사한다. 구형47그룹을 현재 통과 결과로 인용하지 않는다.

메가 컴파일: 프로그램57,852bytes, SRAM6,504/8,192(79%), 잔여1,688bytes로 메모리 경고가 남아 있다. 원본 v0.3의 SRAM6,308 대비196bytes 증가했다. 장비 없는 시험은 실물 장시간 안정성/안전을 보장하지 않는다.

## ESTOP 범위

이 후보는 v0.3 기반이며 별도 팀원 NC ESTOP 실험 ZIP을 덮어쓰거나 병합하지 않았다. v0.3에 없는 D26 NC 입력/ENV 계약을 구현했다고 주장하지 않는다. 실제 NC 버튼이 있는 최신 펌웨어를 사용하는 장비라면 업로드 전 그 조건을 별도 대조해야 한다. 우회 명령이나 강제 복구는 추가하지 않았다.
