# DHT11 환경 모니터링 Mega 통합 — 2026-10-23

**최신 실제 적용 결과는 [환경·D26 NC 적용 기록](ENVIRONMENT_ESTOP_DEPLOYMENT_20261023.md)을 먼저 읽는다.** 아래 15:39의 미배선·미업로드 표기는 당시 소프트웨어 완료 이력이다. 이후 사용자 배선 완료와 COM4 업로드·NC 입력 수신을 진행했으며 환경 실측의 실제 성공/실패는 새 적용 기록에서 구분한다.

## 출처와 확인된 범위

사용자 제공 `MFC_EnvironmentMonitoring_Module.zip`은 DHT11 온·습도 측정, 수동 피에조 부저, 상태·그래프·CSV, MCU 임계값 적용/ACK를 위한 환경 모듈이다. 사용자가 Uno에서 센서·부저 및 모듈의 실물 시험을 이미 진행했다고 확인했다. 이를 사용자 확인 실물 이력으로 반영하고 Uno 시험을 처음부터 반복하지 않는다. 에이전트가 이번에 그 Uno 실험을 직접 재현한 것은 아니다.

현재 MFC 환경 전용6파일 중4개는 ZIP 원문과 바이트 동일하다. CEnvironmentData.cpp는 빈 숫자 거부1줄이 추가돼 있고, CEnvironmentDlg.cpp는 이전 Mega 환경 미지원에 맞춰 MCU 설정을 비활성화한 상태였다. ZIP의 참고 변경10파일은 현재 통합 MFC보다 오래된 기준이므로 전체 덮어쓰지 않는다. 기존 SESSION·STOP·혼합 비전·작업·저장 책임을 유지하면서 환경 접점만 연결한다.

기존 Mega에 환경 측정 코드가 없었으므로 배선만 옮기는 것으로 지원이 생기지는 않는다. 기존 통합 펌웨어 안에 환경 측정/송수신을 추가한 뒤, 아래 배선으로 MFC의 기존 환경 탭과 연결하는 구조다. 현재 단계는 소스 구현·장비 없는 검증이며 실제 배선·업로드·Mega 수신은 완료 뒤 별도 결과로 기록한다.

## 배선 기준

사용자는 아직 배선 전이라고 확인했다. 현재 코드에서 쓰지 않는 다음 핀을 환경 기능에 예약한다.

| 장치 | Mega 연결 |
| --- | --- |
| DHT11 모듈 DATA / S | D18 |
| DHT11 모듈 VCC / + | Mega 5V |
| DHT11 모듈 GND / - | 공통 GND |
| 수동 피에조 부저 모듈 신호 / S | D8 |
| 부저 모듈 전원 | 기존 Uno 시험 때와 같은 모듈 VCC/GND 표기에 맞춰 연결 |

Uno 예제의 센서 신호D7을 Mega에서는D18로 바꾼다. D18은 짧은 외부 인터럽트로 센서 응답을 수집하기 위한 선택이며 이 구성에서 Serial1과 공유하지 않는다. 물리 핀 순서는 모듈의 S/VCC/GND 표기를 따른다. 센서 전원과 신호를 서보 신호핀에 연결하지 않는다.

현재 메인D2/D3·보조D5/D6·TOPD22·SIDED24·S1D12·S2D13·S3D11은 그대로다. 사용자가 직전에 적용한 S3 RIGHT157°, 중앙5°·LEFT60°, 보조9500ms·PWM192와 메인670/900/2500ms도 유지한다.

## 동작과 통신

- 환경 정보는 기존 USB Serial115200과 기존 한 송수신 소유자를 사용한다. 별도COM/별도Serial.read 루프를 만들지 않는다.
- 측정·보고 주기2초. DHT11 시작 LOW를 기다리는 동안에도 기존 장비 서비스가 계속 실행되고 센서 응답은 짧은 에지 캡처로 수집한다. 일반 동기 DHT.read의20ms 지연/전체 데이터 폴링 중 인터럽트 차단을 그대로 추가하지 않는다.
- 환경 CSV는 기존 로그 큐로 전송해 STATUS/INSPECT와 줄이 섞이지 않도록 한다.
- 환경 NORMAL/WARNING/CRITICAL/SENSOR_ERROR는 환경 상태다. 제품 PASS/DEFECT/HOLD나 장비 FAULT/STOP을 자동 발생시키는 조건으로 사용하지 않는다.
- 원격 기준은 RAM 값이며 재부팅하면 기본값으로 돌아간다. 공정 규격 확정값이 아니라 기존 ZIP의 시연용 환경 경고 기준이다.

```text
ENV,1,sequence,millis,temperature,humidity,state,muted,valid
ENV,1,1,2000,26.7,42.0,NORMAL,0,1
ENV,1,2,4000,nan,nan,SENSOR_ERROR,0,0
ENV_SET,28.0,65.0,35.0,80.0
ENV_ACK,SET,28.0,65.0,35.0,80.0
ENV_ERR,BAD_THRESHOLDS
ENV_ERR,BUSY
```

기본 주의 기준은28°C 또는65%RH, 위험 기준은35°C 또는80%RH다. 해제는 주의27°C/62%RH, 위험33°C/76%RH의 히스테리시스를 사용한다. 실측 실패를0°C/0%RH 정상 데이터로 보내지 않는다. 환경 센서 오류는 SENSOR_ERROR로 표시한다.

현재 MFC의 온도·습도 카드, 최근300개 그래프, 최대500건 이벤트와 측정/이벤트CSV를 재사용한다. 기존PC 참고기준 저장은 MCU 기준 적용과 구분한다. MCU 적용은 실제 지원 보고와 안전한 정지 상태 확인 후 명시 요청하고, 일치하는 실제 ACK 전에는 성공으로 표시하지 않는다. STOP·단절·재부팅·기한 초과 때 성공으로 바꾸거나 자동 재시도하지 않는다.

## 기술 근거

공식 [Adafruit DHT 구현](https://raw.githubusercontent.com/adafruit/DHT-sensor-library/master/DHT.cpp)은 DHT11 시작20ms 지연과 40비트 수집 중 인터럽트 잠금 구간을 사용한다. 기존 분류·서보와 병행할 때 그 방식을 그대로 호출하지 않는 근거로 확인했다. 새 외부 라이브러리는 설치하지 않는다.

로컬 Arduino AVR1.8.8 코어와 Servo 구현에서 기존 PWM은Timer3/4, 세 서보는Timer5, 수동 부저tone은Timer2를 쓰는 것을 확인했다. 실제 시간 오차·센서/부저 동시 구동은 장비 연결 후 별도 확인 대상이며 장비 없는 시험으로 실물 성공을 주장하지 않는다.

## 검증·적용 결과

2026-10-23 15:37 KST 소프트웨어 통합·장비 없는 검증 완료. 새 환경 펌웨어의 실제 업로드·배선·센서값 수신·부저 구동은 아직 하지 않았다. 현재 장비에는 앞서 적용한 우157° v0.4가 유지돼 있다. Uno 실물 성공은 사용자 확인 결과이며 Mega 환경 통합의 실물 성공으로 대신하지 않는다.

| 실행 검증 | 실제 결과 |
| --- | --- |
| Mega 실제 AVR 컴파일 | 성공, MAIN/AUX/ManualControl/EnvironmentMonitor 실제 dependency 확인 |
| Mega 환경 신규 시험 | 32그룹 PASS: 프레임/체크섬/기한/센서 오류/히스테리시스/설정 ACK·거부/부저/STOP/PING/줄 보존/시간 롤오버 |
| Mega 기존 회귀 | 메인96·smoke·S1guard6·sensorguard3·라벨23·수동22 PASS |
| MFC Debug/Release x64 | 모두 성공 |
| MFC 환경 신규 MemoryChannel | 135검사 PASS: 지원·신선도/엄격한 송신/실제 Written/일치 ACK/거부·시간초과·STOP/단절·재부팅/대기큐 취소 |
| MFC 기존 회귀 | FINAL02 113·준비/복구172·수동136·혼합87·원자STATUS401·작업46 PASS |
| PC·MFC·UI 회귀 | PC Debug/Release 각43·MFC111·UI102(실패0) PASS. 저장 사진·가상 Serial·숨김 UI만 사용 |

Flash63002bytes(24%), SRAM6683/8192bytes(81%, 여유1509)다. 환경 추가 전6504bytes 대비 정적RAM179bytes가 추가됐고 기존 메모리 경고는 남는다. ISR·부저와 실제 분류 동시 동작의 시간 오차/장시간 안정성은 실물에서 미검증이다.

새 HEX SHA256: `0967fef9e13c44d2c816df8aabb92df202af632797a6c12e1e4e2f7b15b8947d`. 실제 기본 컴파일 결과는 `build/mega/main_aux_sorting.ino.hex`이며 같은 HEX를 작업 근거 폴더에도 보존했다. 이전157° 실제 flash/EEPROM 백업은 `build/verification/s3-right-157-20261023/`에 유지했다.

원본ZIP 지문·변경 전15파일·최종 변경 목록/해시·원시 로그는 로컬 `build/verification/environment-20261023/`의 `baseline.json`, `integration-manifest.json`과 하위 파일에 보존한다. Git 게시·운영 API/DB 변경·COM 개방·장비 명령은 하지 않았다. 기존 메인/보조 원본과 우157° 설정은 바이트 동일하다.

## 실제 변경 파일과 접점

| 파일 | 변경 내용 |
| --- | --- |
| `arduino/integration/main_aux_sorting/EnvironmentMonitor.inc` 신규 | DHT11 비차단 시작/에지 수집·체크섬·주기/기한·상태/부저·ENV/ACK 처리 |
| 같은 폴더 `Settings.h` | 환경핀18/8·2초 측정/보고·7초 유효기한 상수 추가, 기존 공정 상수 유지 |
| 같은 폴더 `MainAuxController.cpp` | 기존 dispatch의 STOP 뒤 ENV 분기, begin 초기화, update의 비차단 서비스 호출만 추가 |
| 같은 폴더 `compile.ps1` | 실제 EnvironmentMonitor 의존성도 검증 |
| `mfc/ManufacturingHMI/EnvironmentMonitoring/CEnvironmentDlg.cpp/.h` | 기존 미연동 버튼을 실제 MCU 기준 적용에 연결, 상태 문구 정정, PC 참고/CSV/레이아웃 유지 |
| `mfc/ManufacturingHMI/Core/CDataManager.cpp/.h` | 실제 환경 지원·최신 ENV·정지조건 확인, 연결/부팅 무효화. ENV로 공정/PONG 신선도 연장 안 함 |
| 같은 폴더 `CCommandManager.cpp/.h` | 기존 단일 명령 대기 슬롯에서 ENV 설정, 실제 Written 이후4.5초·일치ACK·거부/취소·불확실 상태 처리 |
| `mfc/ManufacturingHMI/Communication/CSerialManager.cpp/.h` | 엄격한 소수1자리 ENV_SET 허용·취소, 기존 STOP/검사결과 우선순위 유지 |
| `mfc/ManufacturingHMI/Dialogs/CConfigDlg.cpp` | ENV 응답을 공정 명령 ACK/거부와 분리, 기존 송신 소유자에 환경 취소 콜백 연결 |
| `tests/environment_mega/test.cpp`, `run.ps1` 신규 | MCU 환경 모의 시험 |
| `tests/integration/environment_control_check.cpp`, `run_environment_checks.cmd` 신규 | MFC 환경 MemoryChannel 시험 |

문서 변경은 본 보고서, MCU README, 쉬운 사용 설명서, PROJECT_STATUS·INTEGRATION_CHANGELOG·DECISIONS와 현재 환경 작업 안내다. 기존 다른 통합 폴더·게시 작업 폴더·원본ZIP·팀원 브랜치는 변경하지 않았다.

## 실제 연결할 때 확인할 것

1. 모듈 표기에 맞춰 센서 신호D18·5V·GND, 수동 부저 신호D8과 기존 시험 전원을 연결한다. 배선을 바꿀 때는 해당 전원을 차단한다.
2. MFC/시리얼 도구가 포트를 점유하지 않는 상태에서 이 환경 추가판을 올린다. 이번 작업에서는 아직 업로드하지 않았다.
3. 새 MFC를 실행하고 기존 COM 연결을 하면 환경 탭에서 약2초 주기로 실제값·순번·그래프가 갱신되는지 확인한다. 표시만 보려면 SESSION/HOME/START가 필요 없다.
4. MCU 기준 적용은 IDLE/BENCH·회차0·모든 출력 종료 때 네 기준값을 입력하고 명시적으로 요청한다. 일치 ACK 성공/거부를 구분한다. 측정 CSV·이벤트CSV도 기존 기능으로 확인할 수 있다.
5. 환경 데이터 자체의 영속 DB 저장은 이번에 추가하지 않았다. 현재 MFC 세션 이력/CSV 범위다. 기존 제품 검사·이미지 저장 계약은 그대로다.

ENV_SET에는 명령ID가 없어 이미 송신한 요청이 시간초과/취소되면 적용 여부가 불확실하다. 이를 성공으로 추정하지 않고 같은 연결의 재설정을 제한하며, COM 재연결 후 사용자의 명시 요청으로 다시 진행한다. MCU나 장비 운전은 자동 재개하지 않는다.
