# 이성민 Arduino 작업 보고

- 담당: 이성민 / `feature/arduino`.
- 정리 기준: 2026-10-20 17:33 KST. 소스 `MAIN_SORTING_TEST v1.4`.
- 현재 결과: **메인 정상품 두 경로의 벤치 연동 동작을 사용자 실물 확인**. 실제 AI 대신 `TEST`로 판정 입력.
- 병합 검토 범위: 이 보고서와 메인 시험 코드·회귀 시험·관련 공통 문서. 팀원 기능 소스와 보조 ZIP은 포함하지 않음.
- Git 공유: feature/arduino 제출은 [PR #4](https://github.com/smlee11-hash/Moble-2nd-Team-Project/pull/4)로 관리한다. 실제 main 반영 여부와 최종 병합 커밋은 PR 상태를 확인해야 함. 과거 로컬전용/미푸시 기록은 당시 시점이다.

## 1. 이번에 구현한 것과 확인한 것

| 항목 | 구현/검증 상태 |
| --- | --- |
| TOP·SIDE 독립 감지/지연 정지 | 코드 구현, 정상2종 메인 경로에서 사용자 동작 확인 |
| 카메라 정상 | TOP 정지→정상 입력→S1 배출/복귀 시퀀스 구현, 해당 정상 경로 사용자 확인 |
| MCP 정상 | TOP→SIDE 정지→좌우 정상 입력→추가2500ms→S2 배출/복귀 시퀀스 구현, 해당 정상 경로 사용자 확인 |
| 센서 필터/CLEAR | 같은 필터로 감지·빈 상태 판정, 5ms 미만 LOW 제외, HIGH100ms 빈 상태 확인 |
| 수동 위치 교정 | TOP/SIDE 정지, S1/S2 각도·상대각, MOVE2 추가 이송. HOME/AI 없이 별도 조작 가능 |
| 검사 응답 보호 | SESSION/PASSAGE/REQUEST 대조, 이전·중복·다른 단계 결과 거부, 기한 초과 FAULT. 모의 검증 |
| 불량/HOLD | 정상 서보 생략·보조 준비 대기·준비 확인 후 메인 전달 접점만 구현. 실제 보조 연동은 남음 |
| 소프트웨어 검증 | Mega 컴파일, 호스트96그룹 통과. 실제 스케치/검증본 일치 확인 |
| 전체 제조 시스템 | 실제 YOLO/OpenCV·MFC·보조·API/DB까지 연결한 전체 통합은 남음 |

사용자 근거는 [현장 로그](../docs/HARDWARE_TEST_LOG.md) 최신 절의 “두 정상품 모두 확인했다. 다 잘 됨”이다. 반복 횟수·성공률·정지 오차·장시간 내구성은 미계측이다. 실제 상자 수거 관찰과 펌웨어의 자동 배출 센서 확인을 구분한다.

## 2. 사용할 파일

| 목적 | 파일 |
| --- | --- |
| 현재 메인 연동 시험 업로드 | [main_sorting_test.ino](bench/main_sorting_test/main_sorting_test.ino) |
| 현장 명령·예외 처리 | [메인 시험 README](bench/main_sorting_test/README.md) |
| 실제 소스 회귀 시험 | [tests/bench/main_sorting](../tests/bench/main_sorting/README.md) |
| 설정·실물 이력 | [HARDWARE_LAYOUT](../docs/HARDWARE_LAYOUT.md) / [HARDWARE_TEST_LOG](../docs/HARDWARE_TEST_LOG.md) |
| 프로젝트 전체 현황 | [PROJECT_STATUS](../PROJECT_STATUS.md) / [HANDOFF](../docs/HANDOFF.md) |

기존 `sensor_stop_timing_test`는 센서 정지 전용, `guide_belt_test`는 과거 수동 장치 시험이다. 기존 파일은 보존했으며 현재 메인 연동 시험은 위 `main_sorting_test`를 사용해야 함.

검증한 소스 SHA-256:

~~~text
9552f2fefa6a64f246dbaa68d514fcad65d64f39225f75834293fdcde05d8491
~~~

이는 로컬 검증본 해시다. 사용자 업로드 바이너리의 해시를 직접 추출한 것은 아니다.

## 3. 현재 핀과 설정

| 항목 | 현재 값 |
| --- | --- |
| 보드 / 시리얼 | Mega2560 / 115200bps / Newline |
| 메인 드라이버 A-1A / A-1B | D2 / D3, 정방향 |
| TOP / SIDE 센서 | D22 / D24, 감지 LOW |
| S1 / S2 신호 | D12 / D13 |
| 메인 PWM | 128, 실측 속도와 구분 |
| TOP 감지→출력 OFF | 670ms |
| SIDE 감지→출력 OFF | 900ms |
| 측면 정상 후 S2까지 추가 이동 | 2500ms, 실제 PWM 재출력 시점부터 계산 |
| S1 HOME / EJECT | 180° / 0° |
| S2 HOME / EJECT | 0° / 180° |
| V1 / V2 | 220도/초, 소프트웨어 명령 변화율 |
| FILTER / CLEAR | 5ms / 100ms |
| 정지 후 안정화 / 배출 유지 / 서보 안정화 | 각각300ms, 실측 센서 피드백과 구분 |
| 센서 대기 / 검사 입력 대기 | 5000ms / 120000ms |
| 보조 전달 시간 SET_TRANSFER | 미측정·UNSET |

초기 설정은 스케치 맨 위 `USER SETTINGS`에서 관리한다. 시리얼 SET은 RAM 임시 변경이며 리셋하면 상수값으로 돌아간다. 과거 FILTER1ms 수거 교정 기록은 보존하고 현재5ms 기준과 구분한다.

본 스케치는 보조 D5/D6/D10을 LOW 초기화하고 보조 장치를 구동하지 않는다. 메인과 보조를 한 Mega로 합칠 때 전체 출력 초기화·중복 pinMode/타이머/시리얼 파서를 함께 정리해야 함.

## 4. 현장 재현 순서

전원을 넣거나 리셋한 직후에는 벨트 OFF·서보 미attach다. 초기값 로드만으로 장비는 움직이지 않는다.

1. 제품을 비운 상태에서 `HOME1` 입력. S1이180도로 이동하고 실제로 멈추는 것을 확인해야 함.
2. `HOME2` 입력. S2가0도로 이동하고 실제로 멈춘 뒤1초 기다려야 함.
3. `STATUS`에서 두 HOME_READY=1·TOP_CLEAR=1·SIDE_CLEAR=1을 확인해야 함.
4. `START` 입력. **메인 벨트가 PWM128로 움직이고 INPUT_ALLOWED=1을 표시함.**
5. 작업자가 제품1개를 올려야 함. TOP 센서 대기는 벨트 출력 시작부터5초이므로 제품은 바로 투입해야 함.

### 카메라 정상품

~~~text
START
~~~

투입→TOP 감지→670ms 이송→정지/안정화→`WAIT_TOP_RESULT`가 되면:

~~~text
TEST CAM_PASS
~~~

S1이180→0으로 배출하고180으로 복귀하는 메인 시퀀스를 수행한다. `WAIT_CLEAR` 후 실제 수거/빈 경로를 확인하고 `CLEAR`를 입력한다. 다음 제품은 새 `START`로 진행한다.

### MCP 정상품

새 `START` 후 MCP를 투입한다. `WAIT_TOP_RESULT`에서:

~~~text
TEST MCP_PASS
~~~

메인이 재출발→SIDE 감지→900ms 이송→정지/안정화→`WAIT_SIDE_RESULT`가 되면:

~~~text
TEST SIDE_PASS
~~~

실제 PWM 재출력부터2500ms 추가 이동→정지→S2 0→180 배출→0 복귀 시퀀스를 수행한다. `WAIT_CLEAR`에서 수거/빈 경로 확인 후 `CLEAR`한다. 회차 사이에 리셋/DETACH/수동 각도 변경을 하지 않았다면 HOME을 매번 반복할 필요는 없다.

`TEST`는 판정만 주입한다. TOP·SIDE 감지와 벨트·서보 동작은 실물이며, 카메라 촬영/AI가 검사했다는 뜻은 아니다.

## 5. 수동 교정과 중단/복구

| 명령 | 동작 |
| --- | --- |
| TOP / SIDE | 해당 센서 감지 후 설정시간 이동·정지. AI/서보 자동 실행 없음 |
| MOVE2 2500 | 현재 위치에서2500ms 추가 이송·정지. 매번 현재 위치에서 더 이동함 |
| S1 180 / S1 0 / S2 0 / S2 180 | 개별 절대각 조절 |
| S1 +1 / S1 -5 | 현재 목표 기준 미세 조정, S2도 동일 |
| V1 220 / V2 220 | 명령 각도 변화율 조절, 0이면 목표 명령 즉시 적용 |
| STOP / ! | 메인 동작·예약·검사 요청 취소. 취소한 AUTO를 자동 재개하지 않음 |
| BENCH | AUTO를 중단하고 BENCH 수동 교정으로 전환. 새 이동 없음 |
| RESUME | BENCH 오류 확인 후 재시험 허용. 새 이동/옛 AUTO 재개 없음 |
| CLEAR | 두 센서 clear·장치 정지 상태에서 작업자의 빈 경로 확인. 새 이동 없음 |
| DETACH | 중단 및 서보 신호 해제. 가이드/서보의 유지 토크가 사라질 수 있음 |

제품을 놓은 채 위치 교정할 때는 BENCH에서 S1/S2·MOVE2를 사용한다. 단순 위치 조절을 위해 제품 제거/CLEAR를 강요하지 않는다. 새 TOP/SIDE 감지 시험에는 대상 센서를 해제해야 한다. 전체 AUTO 재시작은 중단된 제품/경로를 확인한 뒤 CLEAR와 필요한 HOME을 거쳐 새 START로 진행해야 함.

START 거부 메시지의 READY 항목은0인 것이 부족한 조건이다. TOP_LOW/SIDE_LOW는 원시 입력, FILTERED_LOW는 필터를 통과한 상태다. 희미한 센서 LED 자체는 읽지 않는다.

## 6. MFC·검사 담당에게 넘길 접점

현재 명령은 **벤치용 연결 접점**이다. 최종 공통 통신 규격을 확정한 문서가 아니며 ACK/command_id·작업/레시피 ID·저장 계약은 따로 맞춰야 함.

| MCU 출력/PC 입력 | 현재 동작 |
| --- | --- |
| INSPECT ... VIEW=TOP | MCU가 TOP 정지/안정화 후 발행하는 검사 요청 |
| INSPECT ... VIEW=SIDE_LEFT_RIGHT | MCU가 MCP SIDE 정지/안정화 후 발행하는 좌우 검사 요청 |
| TOP_RESULT session passage request product verdict | 현재 TOP 요청에 대한 품종·판정 입력 |
| SIDE_RESULT session passage request left right | 현재 SIDE 요청에 대한 좌/우 판정 입력 |
| INSPECT_ERROR session passage request | 실행 오류 전달, FAULT 처리. 제품 불량으로 대체하지 않음 |
| AUX_PREPARE ... ROUTE=... | 메인에서 보조 경로 준비 요청. 보조 출력은 본 코드에 없음 |
| AUX_READY session passage route | 같은 회차/경로의 보조 준비 응답. SET_TRANSFER 설정 후 메인 전달만 진행 |

검사 요청 출력 예시:

~~~text
INSPECT SESSION=FIELD_01 PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN
~~~

외부 검사 결과를 받으려면 BENCH_LOCAL 기본 이름 대신 PC가 매 부팅 새 `SESSION` 이름을 명시 등록해야 함. 해당 요청의 SESSION/PASSAGE/REQUEST 값을 그대로 반환해야 하고 이전 제품·이전 요청·다른 단계 응답을 적용하면 안 됨. LIVE는5초 이내 주기의 PING이 필요하며 TEST 주입을 허용하지 않는다. 이 LIVE 접점은 모의 검증 단계다.

MFC가 COM을 단독 소유하는 현재 통합 방향에 맞춰 MCU 요청 수신→PC 검사 호출→동일 요청 결과 반환을 연결해야 함. 검사/DB/UI의 느린 작업 때문에 MCU 기한 처리가 멈추면 안 됨. 실제 다음 이송·서보 동작 허용은 MCU가 결정해야 함.

## 7. 남은 작업

1. 조민경 최신 보조 코드의 준비/경로 설정→메인 전달→보조 운전/완료를 같은 Mega 전체 FSM과 연결해야 함. 독립 스케치 setup/loop를 그대로 합치면 안 됨.
2. TOP 정지 위치·SIDE 정지 위치 각각에서 슈트까지의 전달 시간을 확인해야 함. 현재 하나의 SET_TRANSFER를 두 위치에 공통 적용할 수 있다고 확정하면 안 됨.
3. 양승희·우지훈과 위 검사 요청/결과·STOP 우선 처리·상태 수신을 연결해야 함. 실제 YOLO/OpenCV 촬영/판정 결과로 TEST를 대체해야 함.
4. MCP 상부 라벨 불량 후 측면 생략·복수 불량 대표 경로·HOLD/DEFECT 혼합 우선순위는 결정 후 적용해야 함. LABEL_POLICY/CHOOSE는 벤치의 명시 선택이며 최종 정책이 아님.
5. 실제 처리·배출 근거·검사 결과를 API/DB에 연결해야 함. 현재 펌웨어의 PHYSICAL_EXIT=UNVERIFIED/DB_SAVED=NOT_CONNECTED를 자동 확인 수량/저장 성공으로 바꾸면 안 됨.

## 8. 검증 근거와 병합 경계

- Mega2560 / arduino:avr1.8.8 / Servo1.3.0 컴파일 통과: Flash30,194 / SRAM4,756 bytes.
- MSVC14.44 / C++17 / W4 호스트96그룹 통과. 본 .ino를 포함해 센서·시간·GPIO·Servo·Serial만 모의 처리한다. [회귀 시험](../tests/bench/main_sorting/README.md) 참고.
- 실제 두 정상품 메인 경로는 사용자 확인. 소프트웨어 모의 시험과 사용자 실물 관찰을 별도로 기록했다.
- 이번 정리에서는 검증된 .ino를 변경하지 않았고 장치 업로드/운전·새 시험·팀원 기능 병합을 하지 않았다.
- 이번 변경을 올릴 브랜치는 feature/arduino. 다른 담당 소스/ZIP·개인 Project2 원본·환경/빌드/로그/운영 데이터는 포함하지 않는다. PR 생성·main 병합은 팀장 이성민의 검토 후 진행해야 함.
