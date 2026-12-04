# 양승희 전달 초안 — STATUS 분할 수신 중 준비정보 깜빡임 보완

2026-10-22. **미발송 초안.** 최종 로컬 `codex/final-integration`, 기준 `4758be3`. 이전 FINAL-01/02/02.5/카메라 변경 전체가 아닌 이번 STATUS 보완만 설명함.

## 발생한 현상과 원인

실제 MFC에서 외부 SESSION 확인=1/HOME1·2=0·0/준비정보=1까지 사용자 확인함. 이후 주기적으로 준비정보와 세션/HOME/LIVE 버튼이 깜빡임. STATUS는 여러 줄인데 기존 코드는 헤더에서 준비정보를 지우고 마지막 CLEAR_MS에서 복원함. 정상 보고라도 UI 처리 사이에 분할 수신되면 1→0→1이 노출됨. 같은 현상을 MemoryChannel로 재현함. 사용자 추정 약4초 주기 자체를 계측한 것은 아님.

## 실제 수정 파일·함수

| 파일 | 함수·내용 | 변경 전 → 변경 후 |
| --- | --- | --- |
| `mfc/ManufacturingHMI/Core/CDataManager.h` | private PreparationReport, InvalidateMegaPreparation/ApplyPreparationReport 선언 | 공개 준비 상태에 직접 조립 → 내부 임시 보고 조립. 공개 모델/호출 규격 변경 없음 |
| `mfc/ManufacturingHMI/Core/CDataManager.cpp` | ApplyMegaMessage, 신규 ApplyPreparationReport | 실제 v0.3 순서 LINK_STATUS→LINK_AUX→STATUS→본문→CLEAR_MS를 같은 보고로 조립. 완성된 준비 필드만 한 번에 반영. 동일 문맥/동일 값의 유효한 직전 보고는 수신 중 유지함 |
| 같은 파일 | ResetMegaPreparation, ExpectMegaSession, MarkSerialStopRequested, ExpireSerialStatus 및 신규 InvalidateMegaPreparation | STOP/오류/새 세션/재부팅/단절/만료에서 조립 중 보고도 폐기함. 비동기 STATE/INSPECT의 문맥 변경도 이전 suffix 적용 차단함 |
| `tests/integration/final02_control_check.cpp` | ControlFixture::Report/Pump/Prepared | 직전 preparationComplete=true만 보고 조기 반환하지 않도록, 이번 전체 보고 끝줄을 실제 받은 후 검사하도록 시험 보완함 |
| `tests/integration/final03_status_check.cpp` 및 실행 cmd | 새 장비 없는 회귀 | 최초/반복 분할 수신, 값 변경, 오류, 누락, 만료, STOP/재부팅/세션/연결 세대 무효화 검사함 |

UI 파일·SerialManager·CommandManager·프로토콜·Arduino v0.3·비전/카메라 알고리즘·모델·API/DB 계약 변경 없음. MachineStatus 전체 대입으로 STOP/검사 문맥을 덮어쓰지 않음. 제품 소스 수정은 CDataManager 두 파일로 제한함.

## 유지한 제한

- 준비정보의 기존3초 유효기간 유지함. 헤더/부분 보고로 완성 보고 시각을 갱신하지 않음.
- 새 보고는 자체 LINK_AUX와 필수511비트/끝줄을 갖춰야 함. 조립 제한2초는 LINK_STATUS부터 적용하며 이전 보고의 AUX/필수 필드를 빌리지 않음.
- 출력·예약·HOME_READY·센서 CLEAR·시간·보조 상태 등 실제 변화가 관측되면 완성 전에도 준비정보를 무효화함. 새 긍정 값도 부분 수신만으로 공개 READY를 만들지 않음.
- SESSION/MCU 상태·모드·회차/요청 변경, 해석/MCU 오류, STOP/HALT/재부팅/단절에서 차단 유지함.
- 센서·STATE/PONG·STOP 기록은 기존처럼 즉시 처리하며 준비 스냅샷과 별개임. 명령 송신과 물리 동작 완료는 계속 구분함.

## 이번 재검증 결과

- 최종 통합 MFC Debug/Release x64 빌드 성공함.
- 신규 STATUS401, 기존 운전113, 작업 연결46, 카메라 전달44 assertion 통과함.
- 기존 PC Debug/Release 각각43, MFC 통신/비전111(기반94 포함), 숨김 UI41/실패0 통과함. 포함 관계를 합산하지 않음.
- 저장 사진·합성 SIDE·MemoryChannel/숨김 화면 시험임. 실제 COM/카메라 새 개방·HOME/LIVE/START·모터/서보·운영 API/DB 쓰기 없음.
- 실제 깜빡임 해소는 새 실행 파일로 사용자 관측 대기임. 모의 통과를 실물 해결 완료로 기록하지 않음.

## 담당자 확인 요청

1. 기존 화면에서 준비정보와 버튼이 완성 보고 기준으로 표시되는지 확인 필요.
2. 이후 수정 시 공개 준비 필드에 개별 STATUS 줄을 직접 대입하거나 헤더에서 매번 지우는 방식으로 되돌리지 않아야 함.
3. 실제 세션 확인1 상태에서 10초 이상 준비정보/버튼 안정 여부 확인 필요. HOME0/0은 이번 HOME 미실행을 뜻하며 준비정보1이 START 허용/물리 홈 성공을 뜻하지 않음.
4. 재현 시 실제 RX 시각·로그와 표시를 먼저 확보해야 함. 기존3초 만료/안전 차단을 늘려 해결하지 않아야 함.

원본 작업 영역·펌웨어 보존. 최종 로컬 미커밋 통합 방침 유지. 담당자 발송·Git 게시 미실행.


## 후속 실물 확인 — 2026-10-22 15:09 KST

새 Release/COM·세션 등록 뒤 준비정보/버튼 안정성 확인 안내에 사용자 ‘이상 무’ 응답함. 수정 후 깜빡임 문제 없음으로 사용자 실물 확인 기록함. 정확한 관측 시간/원시 RX 계측까지 완료한 것은 아님. HOME/LIVE/START/실제 AI 제품 배출과 운영 저장은 아직 미실행. 이전 본문의 ‘관측 대기’는 작성 당시 상태이며 이 확인을 우선함. 담당자 발송/Git 게시 없음.
