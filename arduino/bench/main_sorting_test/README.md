# 메인 코어 — 현재 통합 펌웨어가 사용하는 소스

이 폴더의 `main_sorting_test.ino`를 `arduino/integration/main_aux_sorting/MainAuxController.cpp`가 직접 포함한다. 메인 센서·S1/S2·공정 코어를 수정할 위치다. 전체 MFC 운전에는 이 파일 단독 대신 [통합 스케치](../../integration/main_aux_sorting/README.md)를 컴파일한다.

TOP670ms·SIDE900ms·SIDE→S2 2500ms·PWM128·필터5ms·S1 180↔0·S2 0↔180·명령 변화율220도/초를 유지한다. 이번 경로 정리에서 코드는 바꾸지 않았다. 메인 호스트96그룹은 `tests/final_handoff/run_checks.cmd`에 포함된다.

교체 전 독립 메인 시험 코드와 상세 이력은 `archive/standalone/arduino/bench/main_sorting_test/`에 보존한다. 과거 README의 전체 통합 미구현 설명을 현재 통합 상태로 해석하지 않는다. 실제 제품 시험 결과·남은 문제는 루트 `PROJECT_STATUS.md`를 읽는다.
