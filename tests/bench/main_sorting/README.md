# 메인 코어 장비 없는 회귀 시험

현재 `arduino/bench/main_sorting_test/main_sorting_test.ino`를 stub Arduino 환경에서 호출하는96그룹이다. 기존 파일과 내용은 같으며 실행 소스의 공식 경로 정리만 반영했다.

저장소의 어느 폴더에서든 `tests/final_handoff/run_checks.cmd`를 실행하면 이 시험과 통합 smoke·센서/서보 guard·라벨·수동 시험을 함께 실행한다. 결과는 루트 `build/host`에 남는다. 실제 COM·센서·모터·서보에는 접근하지 않는다.

이전 독립 시험의 원문 README와 바이트 단위 원본은 `archive/standalone/tests/bench/main_sorting/`에 보존한다.
