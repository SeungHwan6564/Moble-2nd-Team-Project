# LIVE 연속 운전 MCU 호스트 검증

저장소 루트에서 `tests\continuous_run_mega\run_checks.cmd`를 실행한다. 기존 설치 Visual Studio 2022 Community와 Arduino/Servo 호스트 stub을 사용하며 `build/host/continuous_run_mega-*.log`에 빌드·실행 근거를 남긴다. 실제 COM·카메라·DB·모터·서보에 접근하지 않는다.

이번 실행 원시 로그는 `build/verification/continuous-run-20261024/mega-*.log`에도 복사해 통합 검증 근거와 함께 보존했다. `mega-compile.log`는 컴파일 도구가 반환한 출력, `mega-compiler-dependencies.d`는 실제 의존 파일 사본이며, helper 목록 확장 뒤의 추가 경로 확인은 `mega-continuous-dependency-check.log`다. 로그 정리를 위한 시험 재실행은 하지 않았다.

2026-10-24 새 29그룹 통과:

- 부팅 무구동·RUN_STATUS 해제 보고, BENCH 단일 회차 유지, LIVE START 한 번과 65초 빈벨트 투입 대기.
- 긴 대기 이후 TOP 670ms·SIDE 900ms 정지, 정상 카메라 S1·정상 MCP 2500ms 추가 이송/S2·HOME 후 자동 다음 투입.
- 회차/검사 요청 증가·이전 응답 거부, 라벨+핀 원인과 SIDE 필수·라벨 경로 유지.
- SIDE→보조 4500ms/시작지연1000ms·TOP→보조8000ms/시작지연6000ms·보조9500ms 유지, 보조 종료 대기 중 메인 PWM 연속·10초 초과 후 정상 다음 투입.
- HOLD 보조 정방향, 운영자 비움 ACK 없이 별도 정상 시퀀스 해제·물리배출 미확인 기록.
- 센서 CLEAR 대기·미해제 기한, 기존 S1 광선 간섭 예외, 보조 중 새 TOP 감지 차단.
- STOP/NC 해제만으로 재개 금지, 빈 대기/보조 대기의 기존 LIVE heartbeat 5000ms, SIDE/검사 기한·실행 오류·보조 출력 중단·취소 후 해제 거부.
- 중복 START/CLEAR/VERIFYEMPTY로 문맥 변경 금지, 부분 명령 기한, 카운터 소진, 32비트 시간 순환과 RUN_STATUS 계약.

새 시험은 유지된 `tests/integration/main_aux_sorting/test.cpp`의 fixture만 재사용한다. 그 파일의 과거 47그룹 main을 실행하거나 현재 성공으로 인용하지 않는다. 기존 `tests/final_handoff/run_checks.cmd`는 BENCH 단일 회차 회귀로 그대로 실행하며 메인96·smoke·S1 6·sensor3·라벨23·수동22가 통과했다.

Mega 컴파일은 공식 `arduino/integration/main_aux_sorting/compile.ps1`을 사용했다. Flash 66,686bytes·SRAM6,889/8,192bytes(84%, 잔여1,303·메모리 경고)이며 compiler `.d`에서 현재 checkout의 MAIN/AUX/ManualControl/EnvironmentMonitor/EstopInput/ContinuousRun 선택을 확인했다. 컴파일 결과는 실제 반복 안정성·정지·축 위치·제품 전달/수거·배출 비움·MFC/API/DB 통합 성공을 뜻하지 않는다. 업로드나 장비 명령을 실행하지 않았다.
