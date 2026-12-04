# 이전 수동 펌웨어 경로 안내

2026-10-23 경로 정리로 실제 실행 소스를 저장소의 공식 경로로 옮겼다. 이 폴더에서는 코드를 수정하거나 컴파일하지 않는다.

- 통합 펌웨어와 컴파일 방법: [arduino/integration/main_aux_sorting](../integration/main_aux_sorting/README.md)
- 메인 코어: `arduino/bench/main_sorting_test/main_sorting_test.ino`
- 보조 코어: `sorting/bench/aux_sensorless_main_bridge_D11/`
- 호스트 시험: `tests/final_handoff/run_checks.cmd`

위 코드 경로는 저장소 루트 기준이다. 이전 README 원문과 교체 전 독립 벤치는 [archive/standalone](../../archive/standalone/README.md)에 보존한다. 이전 위치의 로컬 빌드 산출물은 보존 이력이며 현재 빌드·업로드 대상으로 사용하지 않는다.
