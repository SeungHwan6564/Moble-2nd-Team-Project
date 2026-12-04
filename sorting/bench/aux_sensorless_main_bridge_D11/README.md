# 보조 코어 — 현재 통합 펌웨어가 사용하는 소스

조민경 담당 보조 벨트·가이드의 현재 실행 코드다. `arduino/integration/main_aux_sorting/MainAuxController.cpp`가 이 폴더의 `.ino`를 직접 포함한다. 전체 Mega에는 이 파일을 별도 업로드하지 않고 [통합 스케치](../../../arduino/integration/main_aux_sorting/README.md)를 사용한다.

- 보조 모터 D5/D6·가이드 D11, PWM192·자동 출력9500ms, 중앙5°·좌60°·우157°와 명령 변화율60도/초를 사용한다. 오른쪽 각도는 2026-10-23 사용자 조정으로 160°에서 157°로 변경했다.
- LABEL→LEFT·PIN→END·LENS→RIGHT와 HOLD 경로/메인 전달 시점은 통합 `Settings.h`·`MainAuxController.cpp`가 연결한다.
- 센서 없는 보조의 `DONE`은 출력 시간 종료 보고이며 실제 상자 수거·비움을 확인한 결과가 아니다. 보조 경로 비움 확인과 기존 복구 제한을 유지한다.
- 이번 경로 정리에서는 코드·각도·시간·알고리즘을 바꾸지 않았다. 서보3 고장과 실제 분류 상태는 루트 `PROJECT_STATUS.md`를 읽는다.

기존 독립 제출본(8000ms)·원본 안내문·예제는 `archive/standalone/sorting/bench/aux_sensorless_main_bridge_D11/`에 보존한다. 그 파일을 수정해도 현재 실행본에는 반영되지 않는다.
