# 메인 센서·검사 결과·서보 분류 호스트 시험

## v1.4 추가 회귀 검증

기존86그룹과 센서 준비 판정10그룹을 통과했다. 반복되는1ms LOW에도 빈 상태 유지·초기 HIGH 자격/100ms 대기·5ms 실제 LOW와 짧은 HIGH 틈새·정상670ms 정지·독립 TOP·SIDE 시작 차단/조건별 진단·시간 순환·빈 경로 CLEAR 후 무동작을 확인했다. 기존 재출발 중 차단 시험은 원시1ms가 아닌 필터를 통과한 LOW를 기준으로 유지한다. 사용자 현재 FILTER5를 보존하고 초기값/재시작 복원 시험을 이에 맞췄다. GPIO/센서 전기 파형과 실물 성능은 검증하지 않는다.

[실제 .ino](../../../arduino/bench/main_sorting_test/main_sorting_test.ino)를 그대로 포함하고 GPIO·Servo 명령 캐시·Serial·시계만 스텁으로 대체한다. 장치·포트·카메라·네트워크를 열지 않는다. 스텁은 기존 센서/보조 시험에서 복사해 이 시험 폴더 안에 독립 보관했다.

MSVC14.44 / C++17 / W4로 **96그룹 통과**, 새 코드 경고 없음. 카메라/MCP 정상 경로·좌우 핀/라벨/렌즈/HOLD 분기·미정 정책 대기·독립 센서 지연·0ms 추가이송·실제 PWM 적용 원점·서보1/2 선택·복귀·중복/이전 세션/회차/검사 거부·정지/재출발 취소·센서/AI/heartbeat 기한·예상 밖 센서·출력 상태 불일치·숫자/긴 입력·UART 막힘·millis32비트 순환을 확인한다.

v1.1에서 기존48그룹을 유지하고 TOP/SIDE 독립교정12그룹을 추가했다. SESSION/서보 미설정 시작·대상 센서 독립·필터/0ms·값 변경 반복·재출력 대기/취소·기한·LIVE/서보 이동 거부·UART 막힘/시간 순환·교정 후 기존 통합 경로를 확인한다.

v1.2에서는 센서가 LOW인 채 TOP670→서보1, SIDE900→MOVE2→서보2, STOP/FAULT 후 명시 수동 조작, AUTO 중단/이전 결과 거부, 이송/서보 겹침 거부 등16그룹을 추가했다. 기존 STOP 시험은 AUTO/예약 취소 검증을 유지하고 BENCH의 새 수동 서보 명령 허용을 별도 확인하도록 갱신했다. 실제 거리/각도 측정이 아니다.

v1.3은 실제 부팅 상수를 사용하는10그룹을 추가했다. 무동작 부팅/명시 HOME·상수로 카메라/MCP 전체 정상 경로·재부팅 시 덮어쓰기 복원·미설정 보조시간·로컬 TEST 세션과 외부/LIVE 세션 구분을 확인한다. 기존76그룹은 미설정/잘못된 설정의 거부 분기를 유지하기 위해 setup 후 의도적으로 설정을 비운 fixture를 사용하며, 신규10그룹은 실제 setup 초기값 그대로 실행한다.

Visual Studio 개발자 PowerShell에서 저장소 루트 기준으로 실행한다. 새 도구 설치는 필요하지 않다.

~~~powershell
cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /I tests/bench/main_sorting/stubs /Fe:"$env:TEMP/main_sort_host.exe" /Fo:"$env:TEMP/main_sort_host.obj" tests/bench/main_sorting/test.cpp
& "$env:TEMP/main_sort_host.exe"
~~~

정상 출력은 PASS 96 host main-sort logic groups다. 이는 실제 서보 역학·배출 성공·AVR 실행 지연·USB 전송/타이머 파형·센서 전기 조건·안전 검증이 아니다. Mega 컴파일은 스케치 폴더에 arduino:avr:mega를 지정해 별도로 수행했다. 스텁을 IDE 스케치 폴더에 복사하지 않는다.
