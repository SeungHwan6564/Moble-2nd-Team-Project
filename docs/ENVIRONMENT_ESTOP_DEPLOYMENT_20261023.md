# 환경·D26 NC 입력 통합 적용 — 2026-10-23

**최신 결과 — 16:48 KST:** 마지막 보완판64,058B를 COM4에 쓰고 검증했다. 약42초 조회에서 초기 측정 대기1건 뒤 환경20회 연속 정상(24.0~24.9°C/30%RH), NC CLOSED·래치0을 확인했다. COM은 닫혀 있다. 실제 버튼 누름·복구/MFC 환경 화면/부저/분류 동시 동작은 아직 확인하지 않았다. 아래 첫·두 번째 실패와 보완은 보존 이력이다.

현재 작업 영역은 `final-mfc-ui-integration-20261023` 로컬 후보다. 기존 환경 ZIP과 조민경의 `CONVEYOR_ESTOP_TEAM_HANDOFF_CODE__.zip`을 참고했고, 기존 메인·보조 코어/수동 제어/라벨 SIDE 필수 정책은 유지했다. 다른 작업 폴더·팀원 브랜치·운영 API/DB는 변경하지 않았다.

## 배선과 의미

| 장치 | 연결 |
| --- | --- |
| DHT11 DATA/S | Mega D18, 보드의 `18 / TX1` 표시 핀 |
| DHT11 VCC/GND | Mega 5V / GND |
| 수동 피에조 부저 신호 | D8 |
| 비상정지 버튼의 무전압 NC 접점 | D26 ↔ GND, COM/NC 사용 |

D26은 내부 풀업이다. 해제·닫힌 접점 LOW, 누름/접점 열림/단선 HIGH다. 외부 전압을 D26에 연결하지 않는다. 이 입력은 소프트웨어 정지 감시이며 구동 전원을 직접 끊는 배선은 아니다. 실제 배선 변경은 해당 전원 차단 후 수행한다.

## 기존 기능과 새 연결

환경 측정·부저·MFC 탭은 [환경 통합 보고](ENVIRONMENT_MEGA_INTEGRATION_20261023.md)의 계약을 유지한다. 환경 오류를 제품 불량이나 공정 FAULT로 대신 기록하지 않는다. 환경 표시에는 SESSION/HOME/START가 필요 없다.

NC OPEN은 기존 `haltAll`로 메인·보조 출력/예약·추가 서보 이동을 취소하고 정지 잠금을 유지한다. 버튼 해제만으로 잠금이 풀리지 않는다. 기존 오류 복구 절차에서 필요한 BENCH → 사용자 비움 확인/VERIFYEMPTY → RESUME 성공 → CLEAR → IDLE을 확인한다. 복구 후 HOME/LIVE/START는 자동 실행하지 않는다. 비움 확인 뒤 다시 버튼을 누르면 이전 비움 승인을 무효화한다.

기존 조민경 ZIP의 DIRECT 라벨 정책은 가져오지 않았다. 래치 중 정지용 BENCH는 허용하며, RESUME를 전달했다는 이유만으로 래치를 풀지 않고 메인·보조의 실제 복구 성공 조건을 검사한다.

```text
ESTOP_PIN=26 NC_OPEN=0 LATCH=0 RESET=VERIFYEMPTY_THEN_RESUME
```

MFC는 정확한 이 계약을 해석한다. 지원 확인 뒤 잘못된 보고·3초 만료·OPEN·래치는 새 HOME/START/수동/LIVE/환경 설정 등을 제한한다. CLOSED·래치1에서는 명시적 복구만 허용하며, 실제 래치0 보고 전 CLEAR를 허용하지 않는다. ESTOP/ENV 보고로 STATUS·준비·PING 신선도를 연장하지 않는다. 이전 미지원 펌웨어를 정상 ESTOP 지원으로 표시하지 않는다.

## D26 추가에서 변경한 파일

기존 환경 기능 파일은 위 환경 보고서에 따로 기록했다. 이번 D26 추가의 제품 소스·시험 변경은 다음과 같다.

| 경로 | 변경 |
| --- | --- |
| `arduino/integration/main_aux_sorting/EstopInput.inc` 신규 | NC 초기화·폴링·래치·보고·허용 명령 |
| 같은 폴더 `MainAuxController.cpp` | begin/service/update/dispatch/status와 VERIFYEMPTY·RESUME 성공 확인 연결 |
| 같은 폴더 `Settings.h`, `compile.ps1` | D26 예약과 실제 컴파일 의존성 검사 |
| `mfc/ManufacturingHMI/Models/MachineStatus.h` | ESTOP 지원·입력·래치·신선도 |
| `mfc/ManufacturingHMI/Communication/CMegaBenchProtocol.cpp` | 정확한 4필드 보고 해석 |
| `mfc/ManufacturingHMI/Core/CDataManager.cpp/.h` | 연결/부팅 무효화·상태/복구 제한·만료 |
| 같은 폴더 `CCommandManager.cpp`, `COperatorSequence.cpp` | 준비/일반 명령 중 위험 보고 시 기존 STOP 우선·다음 명령 중단 |
| `mfc/ManufacturingHMI/Dialogs/CAdvancedMcuDlg.cpp` | 현재 NC·래치·확인 불가 표시 |
| `tests/estop_mega/test.cpp`, `run.ps1` 신규 | 실제 통합 소스의 NC 호스트 시험 |
| `tests/integration/estop_control_check.cpp`, `run_estop_checks.cmd` 신규 | MFC MemoryChannel 시험 |
| `tests/integration/main_aux_sorting/test.cpp`, `tests/final_handoff/label_side.cpp` | 정상 NC 접점 LOW 시험 초기화 각 1줄 |
| `tests/integration/mfc_ui_integration_check.cpp` | 미지원 ESTOP의 새 안내 문구와 정상 미판정 확인 |

메인·보조 코어와 `ManualControl.inc`는 D26 추가 전 해시와 동일하다. S1 180↔0/S2 0↔180·속도220, S3 중앙5/좌60/우157·속도60, TOP670/SIDE900/MOVE22500, 전달8000/4500·보조 시작6000/1000, 보조9500/PWM192, 메인PWM128/필터5를 유지했다.

## 첫 빌드·모의 검증

Mega 컴파일 Flash64,052B, SRAM6,702/8,192B(81%, 여유1,490B). 실제 MAIN/AUX/ManualControl/EnvironmentMonitor/EstopInput 의존성을 확인했다. 메모리 경고와 장시간 동시 동작의 미검증은 남는다.

- MCU: 환경32, NC ESTOP27, 기존 메인96·smoke·S1guard6·센서guard3·라벨23·수동22 통과.
- MFC Debug/Release x64 빌드 성공. 환경135·ESTOP122·운전/복구172·FINAL02 113·수동136·혼합87·원자STATUS401·작업46 통과.
- PC Debug/Release 각43·MFC111·숨김UI102/실패0 통과. 저장 이미지·메모리 Serial만 사용했고 실제 장비 성공으로 취급하지 않는다.
- UI 첫 실행은 과거 `계약 없음` 문구를 찾는 항목1건 실패였다. 새 `입력 미수신/미지원` 및 `정상이라고 판정하지 않음`을 확인하도록 시험만 갱신한 뒤 전체 해당 회귀를 다시 통과했다.

## 실제 백업·첫 업로드 및 조회 — 16:32 KST

사용자가 MFC/시리얼 모니터 종료·제품 비움·버튼 해제를 확인했다. 외부 전원은 사용자 기존 방침대로 유지했다. COM4 ATmega2560 signature1E9801의 기존 flash262,144B·EEPROM4,096B를 읽어 보존했고, 이전 우157° 프로그램57,852B 전부가 알려진 HEX와 일치했다.

첫 통합 HEX SHA256 `062971bdf0047ed2295aebe36d9b38480d34e88ca5bc8a88d95f46efe2f51e97`의64,052B 쓰기·읽기 검증 성공. EEPROM·퓨즈·부트로더는 쓰지 않았다.

업로드 후 실제 송신은 `STATUS`, `LINK_STATUS`, `ENVSTATUS`뿐이다. IDLE/BENCH·회차0·메인/보조PWM0·예약0·보조9500·수동V1·NC_OPEN0/LATCH0을 확인했다. HOME/START/RESUME/수동 이동·운영 저장은 실행하지 않았고 COM4를 닫았다. 출력0은 물리 정지 계측을 뜻하지 않는다.

**온습도 실측은 실패/미완료:** 새 부팅 뒤 수신한 ENV1~5는 모두 `nan,nan,SENSOR_ERROR,0,0`이었다. NC 버튼 해제 상태의 입력 수신만 확인했으며 실제 버튼 누름·해제·복구 시험, MFC 환경 화면의 실제값·부저·제품과 동시 구동은 아직 미실행이다. 배선과 실제 AVR 수집 경로를 함께 분석하며 실패를 배선 문제로 단정하지 않는다.

근거·실제 이전 flash/EEPROM·첫 통합 HEX·명령 목록·원시 수신은 로컬 `build/verification/environment-estop-20261023/`에 보존한다. `pre-upload-integrity.json`, `upload-verify.log`, `readonly-sent.log`, `boot-status-env.log`가 첫 적용 근거다. Git 공유 대상에 실제 장비 백업/실행 데이터/빌드 산출물을 자동 포함하지 않는다.

## 실제 AVR 수집 경계 보완과 두 번째 조회 — 16:42 KST

설치된 Arduino AVR1.8.8의 `WInterrupts.c`와 Mega 핀 대응을 확인했다. D18은 Arduino interrupt index5/hardware INT3다. 기존 `attachInterrupt`는 이전 대기 플래그를 지우지 않으므로 MCU가 직접 만든 시작 LOW를 센서 응답 첫 LOW로 받아들일 수 있었다. 이 경우 바로 이어지는 MCU의 해제 상승을 잘못된 짧은 응답으로 판정했다.

`EnvironmentMonitor.inc`의 AVR 연결부만 SREG 보존 → 짧은 cli → attach → DATA 해제 → `EIFR = _BV(INTF3)` → SREG 원복으로 보완했다. 20ms 시작 LOW 동안은 인터럽트를 차단하지 않으며 다른 IRQ 대기 플래그/타이머를 바꾸지 않는다. 새 AVR 경계 모형5그룹은 이전 순서의 실제 RX_BAD 재현, 보완 후 콜백을 통한 반복40비트, 다른 대기 플래그·SREG 보존, ESTOP 처리를 검증했다. **초기 환경32그룹은 non-AVR 분기와 직접 에지 주입을 사용해 이 경계를 검증하지 못했다.**

새 Flash64,062B/SRAM6,702B 실제 컴파일 및 환경32·AVR경계5·ESTOP27·smoke·라벨23·수동22가 통과했다. 별도 읽기 전용 검토에서 소스·실제 ELF 명령 순서도 확인했다. SHA256 `1f25410df5bd300941665461d330321a6da673aac68339436dd3c2b01ab110c1`의64,062B 쓰기·읽기 검증 뒤 조회 명령3개만 다시 보냈다.

새 부팅 후 4,034/6,034/8,034/9,657ms에24.4/24.0/24.3/24.6°C·습도30%·NORMAL·valid1을 수신했다. 다만11,657ms에는 다시SENSOR_ERROR였다. 실제값 수신 성공과 안정성 완료를 구분한다.

추가 분석에서 `update`가 먼저 고정한 now보다 `acceptFrame`의 재조회 lastGoodAt가1ms 앞서면 unsigned 차이가 큰 값으로 바뀌어 새 측정값을 즉시7초 만료로 처리하는 별도 경계를 확인했다. 같은 완료 기준시각을 전달하도록 최소 보완·시간 진행 경계 시험 후 실제 수신을 다시 확인한다. 현 단계에서 간헐 오류를 배선/부품 문제로 단정하지 않는다.

이 단계의 새 시험은 `tests/environment_mega/avr_irq_test.cpp` 및 기존 `run.ps1`에 추가했다. 이전 이미지/원시 로그를 덮지 않고 로컬 근거의 `dht-irq-fix/` 아래 별도로 보존했다. 코드·모의·실제 환경 수신·MFC 화면·부저·물리 정지 확인은 서로 다른 검증이다.

## 완료 시각 통일과 최종 실제 조회 — 16:48 KST

`acceptFrame(completedAtMs)`에 현재 루프의 동일한 now를 전달해 lastGoodAt를 고정했다. 기존 IRQ 보완은 유지했다. 제품 변경은 `EnvironmentMonitor.inc`뿐이며 `avr_irq_test.cpp`에 두 경계 그룹을 더했다. 매 millis 읽기마다1ms가 진행되는 모형에서 이전 식의 즉시 만료를 재현하고, 실제 AVR 분기의 새 측정 유지·6,999ms 유지/7,000ms 만료를 확인했다. 초기 고정 hostNow·직접 에지 주입 시험은 이 경계도 놓쳤다.

최종 환경32·AVR경계7·ESTOP27·smoke4·라벨23·수동22 통과. 실제 Mega 컴파일64,058B/SRAM6,702B와 정확한 소스트리 검증 성공. 최종 HEX SHA256은 `a4697fd7e5f6d2719dbc2182ce7724919e3ee6e465a3c4ea78a56ea922d8f279`다. 최종64,058B 쓰기/읽기 검증도 성공했다. 이 두 센서 수집 보완 뒤 MFC 제품 코드·프로토콜은 바뀌지 않았으므로 앞의 MFC 빌드·회귀 결과를 유지한다.

최종 약42초 실제 조회에서는 새 ENV_READY 뒤21개 ENV를 수신했다. 첫2,034ms의 미측정 대기1건 뒤4,034~41,575ms의20개가 연속 valid1/NORMAL이었다. 온도24.0~24.9°C·습도30%, 마지막24.6°C/30%다. 첫 실제 측정 완료 전 초기 센서 오류 표시는 잠깐 나타날 수 있다. 해당 관측 구간에서는 이후 오류가 재발하지 않았으며 장시간 안정성을 보장한다는 뜻은 아니다.

네 번의 NC 보고는 모두 `NC_OPEN=0 LATCH=0`이었고 IDLE/BENCH·회차0·메인/보조PWM0·예약0을 유지했다. 송신은 STATUS3회/LINK_STATUS1회/ENVSTATUS1회뿐이다. 포트는 닫았다. 환경 측정 성공을 실제 버튼 누름 정지·서보/벨트 동작 성공으로 대신 기록하지 않는다.

최종 원시 로그·불변 HEX·명령 목록·요약은 로컬 근거의 `dht-time-fix/`에 있다. `deployment-manifest.json`이 세 적용 이미지와 실제 결과의 전체 대응표이며 `source-snapshot.json`은 실제 제품/시험30파일의 해시와 변경하지 않은 메인·보조·수동 코어3개의 해시 대조다.

## 사용자가 다음에 확인할 것

1. 현재 후보의 `mfc/x64/Release/ManufacturingHMI.exe`를 실행한다.
2. 점검·설정에서 COM4/115200을 직접 선택하고 연결한다. 환경 확인에는 운전 준비/HOME/START가 필요 없다.
3. 왼쪽 환경 모니터링에서 약4초 뒤 실제 온습도·정상 상태·순번/그래프 갱신을 확인한다. 위 수치는 이번 관측값이므로 현재 환경에 따라 달라질 수 있다.
4. 후속 버튼 시험은 벨트가 정지한 상태에서 사용자가 직접 누름/해제하고 상세 MCU의 NC OPEN/LATCH1 → CLOSED/LATCH1을 확인한다. 버튼을 해제해도 자동 복구되지 않아야 한다. 실제 비움 확인·기존 오류 복구는 별도 명시 조작으로 진행한다.
5. 환경 임계값 적용·부저 실제음·CSV/UI·분류와 동시 동작/장시간은 아직 확인하지 않았으므로 실제 결과를 추가 기록한다. 이번에 환경 DB 저장이나 운영 데이터 변경은 하지 않았다.
