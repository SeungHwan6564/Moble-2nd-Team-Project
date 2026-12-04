# 과거 독립 시험 원본 보존

이 폴더는 2026-10-23 경로 정리 때 현재 실행본과 겹치던 이전 메인·보조·촬영·측면 시험 원본을 바이트 그대로 보존한 곳이다. 현재 개발·빌드 시작점은 [소스 위치 안내](../../docs/SOURCE_LAYOUT.md)를 사용한다.

| 보존 자료 | 현재 실행 위치 |
| --- | --- |
| `arduino/bench/main_sorting_test/` | `arduino/bench/main_sorting_test/` (저장소 루트 기준 현재 버전) |
| `sorting/bench/aux_sensorless_main_bridge_D11/` | `sorting/bench/aux_sensorless_main_bridge_D11/` (저장소 루트 기준 현재 9500ms 버전) |
| `tests/bench/main_sorting/` | `tests/bench/main_sorting/` (저장소 루트 기준 현재 시험) |
| `vision/camera/`, `vision/side_opencv/` | `vision/runtime/` |
| `arduino/manual_v03_20261023/README.md` | `arduino/integration/main_aux_sorting/README.md` |

실행 소스·빌드는 이 보존 폴더를 참조하지 않는다. 과거 단독 헤더 계약을 검사하는 `tests/vision/top_capture_check.cpp`만 보존 원본을 명시적으로 참조하며 통합 비전 검사는 `integration/pc/tests/`에서 별도로 수행한다. 과거 상대 링크·실행 명령은 작성 당시 위치 기준이므로 현재 실행 안내로 사용하지 않는다.
