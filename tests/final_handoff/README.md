# Mega 통합·수동 제어 호스트 회귀 시험

현재 실행 소스는 루트 `arduino/integration/main_aux_sorting/`다. Windows에서는 `run_checks.cmd`를 실행한다. 실행 당시 작업 폴더와 관계없이 저장소 루트를 선택하고 `build/host`에 빌드·실행 로그를 남긴다. 기존 설치 Visual Studio 2022 Community의 MSVC x64를 사용한다.

- 메인 코어96그룹
- 최종 설정·TOP/SIDE 이송·STOP smoke
- S1 beam guard6그룹, 센서/서보 guard3그룹
- 라벨 SIDE 정책23그룹
- 수동 MCU22그룹

실제 COM·모터·서보·카메라·DB에는 접근하지 않는다. `tests/integration/main_aux_sorting/test.cpp`는 smoke/guard에서 helper를 재사용하는 과거47그룹 파일이다. 이 파일의 구형 기대값을 현재 독립 통과 결과로 보고하지 않는다.

## 개별 smoke 시험 참고

`smoke.cpp` verifies the finalized handoff settings, two conveyor transfer schedules and STOP using stubbed Arduino hardware.

Linux/WSL example from project root:

```sh
g++ -std=c++17 -O0 -I tests/bench/main_sorting/stubs tests/final_handoff/smoke.cpp -o /tmp/conveyor_handoff_smoke
/tmp/conveyor_handoff_smoke
```

Windows with MSVC x64 Native Tools Command Prompt:

```bat
cl /nologo /std:c++17 /EHsc /utf-8 /D_CRT_SECURE_NO_WARNINGS /I tests\bench\main_sorting\stubs /Fe:"%TEMP%\conveyor_handoff_smoke.exe" tests\final_handoff\smoke.cpp
"%TEMP%\conveyor_handoff_smoke.exe"
```

The smoke test reuses helper functions from the historic integration test; it does not execute that old test's outdated expectations. It does not access real hardware or validate mechanical motion.
