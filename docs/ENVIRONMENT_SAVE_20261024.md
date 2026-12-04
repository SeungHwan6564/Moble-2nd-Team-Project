# 온습도 기준 저장 개선 — 2026-10-24

이후 사용자 승인으로 [LIVE 연속 운전 구현·검증](CONTINUOUS_RUN_20261024.md)을 추가했다. 아래 연속 운전 미구현 설명은 온습도 작업 완료 시점의 기록이며, 온습도 단일 저장 변경은 후속 구현에서도 유지한다.

상태: 로컬 코드·MFC Debug/Release·Mega 컴파일·장비 없는 검증 완료. **실제 Mega 업로드와 실물 적용은 하지 않았다.** 현재 main 게시 기준은 2610adc이며 이 문서의 변경은 아직 Git에 게시하지 않았다.

## 사용자 요구와 실제 동작

사용자가 주의·위험 값을 변경하고 `PC 참고 기준 저장`을 눌렀지만, 이 동작은 PC의 임시 입력값만 바꾸고 Mega의 판정·부저 기준을 변경하지 않았다. 실제 적용 버튼은 IDLE·BENCH·회차0·출력 종료 조건을 요구해 LIVE에서는 비활성이었다.

사용자 최신 지시대로 환경 기준 설정을 장비 운전과 분리했다. 환경 모니터링에서 주의 온도·습도와 위험 온도·습도를 입력한 뒤 **환경 기준 저장** 한 번으로 요청한다. 별도 PC 참고 저장·MCU 적용 버튼이나 추가 확인 팝업은 없다. 송신 대기·OS 송신·일치 응답 확인을 구분하며, 정확히 일치하는 `ENV_ACK,SET,...` 수신 후에만 적용 성공과 실제 확인값을 표시한다.

- LIVE/BENCH, 이송·검사·보조 처리·수동·STOP/FAULT·NC 접점/래치 상태는 환경 기준 변경을 막지 않는다.
- 실제 USB 연결과 최신 ENV 수신은 필요하다. 일반 명령의 응답/준비 절차를 처리 중이면 단일 송신 소유 구조에 따라 완료를 기다리도록 안내한다.
- 환경 설정은 SESSION·검사 회차·모터/서보 출력·STOP/NC 래치·복구 승인 상태를 바꾸지 않는다.
- 환경 응답 대기 중에도 LIVE PING, 수동 통신 감시, TOP/SIDE 결과 송신을 유지한다.
- 새 STOP 요청은 대기 중인 설정과 검사 결과보다 우선한다. 이미 STOP 송신이 끝난 상태에서는 환경 설정만 허용하며 START/검사 결과 잠금은 유지한다.
- 입력 형식·범위·주의<위험·소수점 한 자리·정확한 ACK·4.5초 기한·연결 세대 검증을 유지한다. 미확인 요청을 자동 재전송하지 않는다.
- 현재 프로토콜은 RAM 설정이다. **Mega 재부팅 시 기본28°C/65%·35°C/80%로 돌아간다.** MFC는 재연결·부팅·ENV_READY에서 이전 적용 확인을 무효화하며 자동 재적용하지 않는다. ENV 정기 보고에 임계값이 없으므로, 새 저장 응답 전의 현재 적용값은 `미확인`으로 표시한다.
- 온도 또는 습도 초과 판정, 기존 해제 히스테리시스와 음소거 상태는 유지한다. 기준을 바꾼 뒤 현재 측정을 재판정하고 부저 상태를 갱신한다. 실제 부저 무음 문제의 해결을 주장하지 않는다.

## 변경 파일·함수

| 파일 | 변경 내용 |
| --- | --- |
| `mfc/ManufacturingHMI/EnvironmentMonitoring/CEnvironmentDlg.cpp/.h` | `Build`, `Refresh`, `OnSaveEnvironment`: 두 버튼을 저장 하나로 통합, 입력 검증·상태 안내·확인된 적용값 표시 |
| `mfc/ManufacturingHMI/Core/CDataManager.cpp/.h` | `EnvironmentSettingsBlockedReason`, `InvalidateEnvironmentThresholds`, `EnvironmentAppliedThresholdsText`, 연결/부팅/ENV 처리: 공정 조건 분리, 확인값과 연결 세대 관리, 재부팅 후 과거 성공 표시 무효화 |
| `mfc/ManufacturingHMI/Core/CCommandManager.cpp` | `ApplyEnvironmentThresholds`, `FinishEnvironment`, `Tick`, `ObserveReal`: 일치 ACK에서만 확인값 기록, 환경 대기 중 PING/기존 watchdog 유지, 구동 명령과 환경 설정 구분 |
| `mfc/ManufacturingHMI/Communication/CSerialManager.cpp` | `SendLine`: 검증된 ENV_SET만 기존 STOP 잠금 예외로 허용. 실제 STOP 송신 대기 중은 우선 거부하며 래치는 해제하지 않음 |
| `arduino/integration/main_aux_sorting/EnvironmentMonitor.inc` | 환경 전용 `settingsAllowed`/BUSY 제거. `handleCommand`의 형식·범위 검증/일치 ACK 유지 및 재판정·부저 갱신. 일반 기구 설정 제한과 dispatcher는 보존 |
| `tests/environment_mega/test.cpp` | 실제 호스트 공정 진행·출력·회차·정지 잠금이 환경 설정으로 바뀌지 않는 회귀 |
| `tests/estop_mega/test.cpp` | NC OPEN·해제 후 래치에서도 환경 설정만 가능하며 정지·복구 조건은 유지 |
| `tests/integration/environment_control_check.cpp` | 환경 요청/ACK/기한, LIVE PING·TOP/SIDE 결과 병행, STOP 우선, 부팅·재연결·확인값 회귀 |
| `tests/integration/estop_control_check.cpp` | NC에서 환경 저장 허용과 기존 HOME/START/수동 제한을 구분 |
| `tests/integration/mfc_ui_integration_check.cpp` | 저장 단일 버튼·확인값·연결 초기화·작은 화면 스크롤 도달성 검증 |

제품·시험 소스12파일을 수정했다. 실행 중이던 MFC는 사용자가 종료한 뒤 기존 경로에 Debug/Release를 빌드했다. 개인 INI·기존 원본·게시용 Git checkout은 보존했다.

## 이번에 실제 실행한 장비 없는 검증

| 검증 | 결과 |
| --- | --- |
| MFC Debug / Release x64 | 모두 빌드 성공 |
| 환경 MemoryChannel | 177 assertions PASS |
| MFC NC/ESTOP | 125 assertions PASS |
| 기존 FINAL-02 명령 연결 | 113 assertions PASS |
| 기존 준비·회차·복구 절차 | 189 assertions PASS |
| 기존 수동 제어 | 136 assertions PASS |
| 혼합 자동 인식·저장 문맥 | 87 assertions PASS |
| PC Debug / Release 검사 | 각43 checks PASS; 저장 사진·기존 실제 ONNX·합성 SIDE |
| 기존 MFC/Serial/PC 연결 | 111 assertions PASS; 기존 메모리 Serial94개 포함 |
| 네이티브 MFC UI | 112 checks, compatibility_failures=0 |
| MCU 환경 / AVR IRQ / NC | 39 / 7 / 29그룹 PASS |
| 기존 라벨 SIDE / 수동 / 전달 smoke | 23 / 22 / 4그룹 PASS |
| Mega 컴파일·실제 포함 소스트리 대조 | PASS; Flash63,962B, SRAM6,702B/8,192B(81%, 여유1,490B). 기존 저메모리 경고 유지 |

검증 로그와 변경 전 기준은 로컬 `build/verification/environment-save-20261024/`에 보존한다. 첫 환경 시험의 비공개 필드 직접 접근과 미래 시각 fixture를 수정했고, UI 첫 실행에서는 제거된 버튼2761을 스크롤 시험이 계속 참조해 실패했다. 삭제된 ID를 시험 목록에서 제거한 뒤 최종112개가 통과했다. 이 실패들을 실물 오류 또는 미실행 시험 성공으로 기록하지 않는다.

MCU 공정·핀·서보 각도·메인/보조 시간·STOP/NC dispatcher·모델/YOLO 설정은 기준과 동일함을 대조했다. 일부 파일의 CRLF/LF 차이는 정규화하여 확인했다. 기존 사용자 Debug/Release INI는 바이트 동일하다. 서버 코드·운영 API/DB·Pi 배포·COM 연결·실카메라·펌웨어 업로드·실제 구동·Git 게시를 수행하지 않았다.

## 실행과 실제 적용의 경계

MFC 실행 파일은 `mfc/x64/Release/ManufacturingHMI.exe`다. 새 MFC는 만들어졌으나 Mega에는 이전 환경 설정 제한이 남아 있다. 실제 운전 중 저장을 사용하려면 이 영역의 `arduino/integration/main_aux_sorting/main_aux_sorting.ino`를 사용해 새 펌웨어를 적용해야 한다. 이번 작업에서 자동 업로드하지 않았다. 구 펌웨어가 BUSY를 보내면 적용 성공으로 표시하지 않는다.

## 연속 운전: 사용자와 확인한 방향, 아직 미구현

사용자는 수동으로 제품을 한 개씩 투입한다. 별도 투입 차단 장치를 추가하지 않는다.

목표 흐름은 `포트/서버 등 연결 → 운전 준비 → 운전 시작 한 번 → 제품 처리 반복`이다. TOP/SIDE 촬영과 정상 서보 배출 때의 기존 정지는 유지한다. 불량/HOLD를 보조로 넘긴 뒤와 다음 제품을 기다리는 동안에는 빈 메인을 계속 회전시킨다. 보조 처리 중 화면은 `투입 대기`, 정상 종료 후에는 `투입 가능`으로 안내한다. 별도의 비움 확인·다음 검사 준비 버튼을 매 회차 누르지 않는다.

이것은 기존 VERIFYEMPTY/CLEAR/START를 PC에서 자동 클릭하는 구현이 아니다. 현재 MCU는 메인 정지 출력과 사람의 비움 확인을 전제하므로, MCU 내부에서 메인 전달시간 종료·보조 시퀀스 종료·다음 회차 준비를 구분해야 한다. 보조 모터 운전 종료는 실제 상자 배출·비움의 센서 확인과 구분하여 기록하고, 자동 처리에 거짓 운영자 확인 이력을 만들지 않는다. 빈 메인 투입대기에는 현재5초 미투입/10초 총구동 제한을 그대로 적용할 수 없으므로 제품 이송 감시와 분리한다. 기존 PING·검사·이송·STOP·NC 제한과 회차/검사UUID는 유지한다.

오류·STOP·NC 이후에는 자동 재개하지 않는다. 원인·버튼 해제·비움 확인 등 기존 조건을 유지한 운전 준비와 별도 새 운전 시작이 필요하다. 이 절의 흐름만 정리했으며 **현재 실행 파일/펌웨어의 단일 회차 운전 기능은 변경하지 않았다.**
