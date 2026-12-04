# 보조 단일 가이드 스케치 호스트 시험

[실제 .ino](../../../sorting/bench/aux_guide_manual_test/aux_guide_manual_test.ino)를 포함하고 GPIO/시계/UART·Servo 명령 캐시만 대체한다. 스텁은 기계 동작 모델이 아니며 서보 속도·토크·실제 위치·핀 파형을 검증하지 않는다. 설치된 도구만 사용하고 포트/장비 접근은 없다.

## 구성

- test.cpp: 실제 스케치 호출·수신·시간 진행·출력 검증.
- stubs/Arduino.h·avr/pgmspace.h: 기존 센서 시험 스텁 재사용.
- stubs/Servo.h: 명령 캐시/attach 순서 확인용 모델, 실제 Servo 라이브러리의 대체 구현 아님.

## 호스트 재실행

Visual Studio 개발자 PowerShell에서 저장소 루트를 기준으로 실행한다. 산출물은 임시 폴더에 둔다.

~~~powershell
cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /DAUX_GUIDE_PIN=10 /I tests/bench/aux_guide_manual/stubs /Fe:"$env:TEMP/aux_guide_host.exe" /Fo:"$env:TEMP/aux_guide_host.obj" tests/bench/aux_guide_manual/test.cpp
& "$env:TEMP/aux_guide_host.exe"
~~~

D10은 유효 핀 분기 확인을 위한 시험용 override다. 현재 실제 가이드 핀 확정/배선 변경이 아니다. -1/5/22/0/70으로 바꾸면 미설정·모터/센서/Serial 충돌·범위 밖 설정 거부를 시험한다.

## 확인하는 것

부팅OFF/미attach, PWM 부호·범위, 역전/재출발1초·취소,10초 상한/동일 방향 재명령 기한 유지, STOP/!·resume·detach, 첫 명령 pre-attach 캐시, 속도 램프/중간 목표 변경, RAM3위치·범위·거부, 가이드/벨트 상호 제한, 잘못된/부분/긴/비ASCII 입력, UART 정체와 로그 손실,32비트 시간 순환을 확인한다. 메인D2/D3/D12/D13에 양의 출력을 주거나 센서D22/D24를 조작하지 않는지도 확인한다.

최종 실제 결과는 하드웨어 시험 로그와 PROJECT_STATUS에 기록한다. Mega 컴파일은 별도로 Arduino CLI의 arduino:avr:mega + Servo1.3.0에서 수행하며 업로드하지 않는다.

## 이번 실제 검증 결과 — 2026-10-19 21:05 KST

- Arduino CLI1.5.1 / AVR1.8.8 / Servo1.3.0, Mega 컴파일 통과.
- 원본 AUX_GUIDE_PIN=-1: Flash14468/253952·SRAM2253/8192 bytes.
- 시험용 -DAUX_GUIDE_PIN=10: Flash14512/253952·SRAM2261/8192 bytes. 실제 배선 확정이 아닌 컴파일 분기 확인.
- 기존 코어 new.cpp 미사용 인수 경고4개 외 새 스케치 경고 없음.
- MSVC14.44 호스트 검증: 시험용 유효D10 설정28그룹, 미설정-1/충돌5·22·0/범위밖70 설정은 각각13그룹 통과. 총93그룹 실행이며 서로 다른 기능93개라는 의미는 아님. 최종 호스트 컴파일 경고0.
- 최종 .ino SHA-256: 46cedd100520308840f3dea3c527aca8779ce42012b11f1c517f39396ae889b5.
- 보드 포트 열기·업로드·장비 구동·실제 축/벨트/수거·센서 정지 타이밍 시험은 하지 않았다.
