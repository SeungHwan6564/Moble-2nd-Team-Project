# FINAL-02 파일별 변경 내역

기준은 FINAL-01 완료 시점이다. MFC 최신 기준 커밋은 `4758be3`. 아래12개 제품 소스와 기존 시험3개를 수정했다. 전체 경로·전후 SHA-256은 [FINAL02_SOURCES.json](FINAL02_SOURCES.json)에 기록한다.

| 기존 파일 | 실제 변경 함수·항목 | 변경 이유·영향 |
| --- | --- | --- |
| `mfc/ManufacturingHMI/Models/MachineStatus.h` | 준비/세션/보조/복구 보고 필드 | MCU 관측값과 송신/확인 근거 보관. 별도 공정 FSM 없음 |
| `mfc/ManufacturingHMI/Core/CDataManager.h` | 아래 준비/복구 메서드 선언 | 기존 상태 관리자 재사용 |
| `mfc/ManufacturingHMI/Core/CDataManager.cpp` | `ResetMegaPreparation`, `ExpectMegaSession`, `MegaOutputsOff`, `MegaPreparationBlockedReason`, `ReleaseAfterMegaClear` 추가. `StartBlockedReason`, `SetSerialLink`, `MarkSerialStopRequested`, `ExpireSerialStatus`, `ApplyMegaMessage` 보완 | 세션 확인·전체 STATUS·HOME/시간/센서/보조 조건, STOP/단절/재부팅 무효화. 작업/레시피/카메라 기존 제한 유지 |
| `mfc/ManufacturingHMI/Communication/CMegaBenchProtocol.h` | `ValidMegaSession` 선언 | 실제 v0.3 문자열 규칙 공유 |
| 같은 경로 `.cpp` | `ValidMegaSession`, `ParseMegaBenchLine`의 SESSION echo 해석 | 1~16자 대문자·숫자·_/-·예약값 제한, 실제 colon 뒤 안내문 처리. MCU wire 변경 없음 |
| `mfc/ManufacturingHMI/Communication/CSerialManager.h` | `AcknowledgeRecovered`와 세션/명시 CLEAR 확인 필드 | 연결 세대와 복구 증거를 writer에 유지 |
| 같은 경로 `.cpp` | `SendLine`, `Disconnect`, `SendPriorityStop`, `Run`, `SendInspectionResult`, `AcknowledgeRecovered` | 기존 단일 writer에서 whitelist 확장. STOP 이후 대기 명령/검사 폐기·재연결 잠금 유지·실제 CLEAR 증거가 있을 때만 해제 |
| `mfc/ManufacturingHMI/Core/CCommandManager.h` | `CanSubmit`, recovery handler, 선택 Clock, real 요청/보고 메서드 선언 | 기존 명령 요청 관리자 확장. 제품 순서 결정권은 MCU |
| 같은 경로 `.cpp` | `RealBlockedReason`, `SubmitReal`, `ObserveReal`, `CanSubmit` 추가/연결. `CheckRequest`, `Submit`, `Tick`, `ObserveSerialEvent`, `Reject` 보완 | wire 요청·후속 보고 추적, LIVE PING, STOP 선점/복구 순서. 실제 경로에서 가상 ACK/출력 생성 금지. 기존 시뮬레이션 유지 |
| `mfc/ManufacturingHMI/Dialogs/CConfigDlg.h` | 준비 버튼 ID/`OnPrepare` 선언 | 기존 Serial 카드 내 접점 |
| 같은 경로 `.cpp` | 생성/소멸 시 callback 연결·해제, `Build`, `Refresh`, `OnPrepare`, `PumpSerial` | 기존 카드8버튼·상태 요약. 명시 확인. 준비 대기 중에도 STATUS 조회, 주기 조회가 STOP 이력을 덮어쓰지 않음 |
| `mfc/ManufacturingHMI/Dialogs/CManualDlg.cpp` | `Refresh`의 REPORT_RECEIVED 표시 | 기존 조회 전용 표현을 MCU 보고 수신으로 변경. 실제 조그 기능 추가 없음 |
| `tests/integration/mfc_mega_serial_check.cpp` | `BindFixtureSession`, 기존 요청/연결 fixture 준비 | 새 외부 세션 전제를 제공. 기반94개 조건 보존 |
| `integration/pc/tests/mfc_pipeline_checks.cpp` | PC 검사 fixture 세션 준비 | 기존 TOP/SIDE·저장/조회 시험이 새 세션 제한을 통과한 요청으로 실행되게 함 |
| `tests/integration/mfc_ui_integration_check.cpp` | fixture 세션 준비·STOP fixture 분리, 준비 버튼4검증 추가 | 재연결로 STOP을 풀던 시험 가정 제거. 기존 화면 회귀+버튼 미연결 제한 확인 |

## 추가 파일

- `tests/integration/final02_control_check.cpp`: MemoryChannel 운전 명령·상태·기한·복구 회귀113 assertion.
- `tests/integration/run_final02_checks.cmd`: 기존 VS/MFC 환경으로 새 시험 빌드/실행.
- `tests/integration/final02_preservation.py`: FINAL-01 기준과 원본 영역/펌웨어의 해시·Git 상태 보존 대조.
- `docs/FINAL02_PROTOCOL_V03.md`: 실제 MCU 소스의 명령/조건·응답·복구 경로 대조.
- `docs/FINAL02_REPORT_20261022.md`: 구현·검증·한계·후속 준비 전체 보고.
- `docs/FINAL02_REVIEW_DRAFT.md`: 양승희 전달 초안. 발송하지 않음.
- `docs/FINAL02_CHANGE_INDEX.md`, `docs/FINAL02_SOURCES.json`: 이번 변경 인덱스·전후 해시.

## 진행 문서 갱신

`AGENTS.md`, `README.md`, `PROJECT_STATUS.md`, `docs/HANDOFF.md`, `docs/PROJECT_PLAN.md`, `docs/PROJECT_CONTEXT.md`, `docs/DECISIONS.md`, `docs/INTEGRATION_CHANGELOG.md`, `integration/pc/README.md`에 FINAL-02 완료·실물 미실행·Mega 타인 사용·실제 작업/레시피 연결 미완료를 반영했다. 과거 이력·FINAL-01 보고·해시 원장을 보존했다.

검증 로그/DB fixture·실행 파일은 `build/` 등 기존 제외 영역에만 존재하며 소스로 취급하지 않는다. [결과](FINAL02_REPORT_20261022.md)의 검증 표와 실행 명령 참조.
