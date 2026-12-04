# 센서 정지 스케치 호스트 모의 시험

하드웨어 없이 [실제 .ino](../../../arduino/bench/sensor_stop_timing_test/sensor_stop_timing_test.ino)를 포함하고 GPIO·시계·Serial만 대체한다. 테스트용 Arduino/PROGMEM 스텁은 stubs/에 있다. 프레임워크·패키지 설치나 장치접근을 하지 않는다.

## 수행 결과

설치돼 있던 MSVC14.44/C++17로35그룹 통과. 초기OFF·미설정/이미LOW 거부, TOP/SIDE 독립, 잡음/중복, 첫LOW 기준 시간·필터 지연, STOP/!·부분줄/오버플로·수치범위,1초 재시작 대기/취소, 센서/총구동 기한, 로그막힘, 비정상상태, millis32비트순환을 확인했다. 모의시험은 실제UART·AVR 실행시간·전기적 결선·물리정지/위치/안전 검증이 아니다.

## 재실행

Visual Studio 개발자 PowerShell에서 저장소 루트를 기준으로 아래를 실행한다. cl 환경이 없으면 이번 작업을 이유로 새 도구를 자동 설치하지 않는다. 산출물은 임시 폴더에 둔다.

~~~powershell
cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /I tests/bench/sensor_stop_timing/stubs /Fe:"$env:TEMP/sensor_stop_host.exe" /Fo:"$env:TEMP/sensor_stop_host.obj" tests/bench/sensor_stop_timing/test.cpp
& "$env:TEMP/sensor_stop_host.exe"
~~~

성공 출력은 PASS 35 host logic groups이며 실패하면 그룹 이름/검증식과 종료코드1을 반환한다. 스텁/호스트테스트를 Arduino IDE 스케치폴더에 복사하지 않는다. 실제 Mega 컴파일은 스케치폴더에 대해 arduino:avr:mega로 별도로 확인한다.
