# FINAL-01 담당자 검토 요청 초안

상태: **전달 보류**. 팀장이 검토 후 사용할 초안임. 2026-10-22 FINAL-01의 실제 코드·검증 기준이며, FINAL-02 자동 운전 연결은 아직 구현하지 않았음.

## 양승희 — MFC

- 기준은 feature/mfc 4758be3임. 최신 운전/작업/레시피/알람 화면·currentInspection·검사 소유권·STOP 처리를 유지했음.
- 실제 기존 코드 변경은 Communication/CInspectionReader.h/.cpp의 Start 오버로드, 내부 StartRequest, ReadCycle임. 기존 Start(base)의 최신 조회·NO_INSPECTIONS 처리·화면 호출은 유지했음.
- 추가된 Start(base, positive DB passage ID)는 해당 회차를 조회함. 응답 회차가 다르면 결과 발행·이미지 요청 전에 실패 처리함. 최신 화면을 과거 회차 화면으로 바꾸거나 새 화면을 추가하지 않았음.
- 통합 Debug/Release, 일반 Release 빌드·숨김 화면37개·기존 메모리111개·조회 경계81개·실제 로컬 저장 연계121개를 통과했음. 기반 검증은 중복 포함이므로 합산하면 안 됨.
- 기존 latest 화면 동작과 특정 회차 조회 오버로드가 이후 이력 화면 개발과 충돌하지 않는지 검토 필요함.
- 실제 SESSION/START/PING/복구 연결은 다음 단계임. 기존 작업/레시피 초안 저장을 실제 API 작업 생성·MCU 적용 완료로 표시하면 안 됨.

## 우지훈 — 카메라·SIDE·ASP.NET API

- PC 통합본의 최신 API를 Controller·DTO·Service·Repository·transaction·이미지 저장·DI·관련 검증과 함께 반영했음. 원본 API 파일·계약·SIDE 알고리즘을 고치지 않았음.
- WorkOrdersController/InspectionSubmissionsController와 실제 저장·조회 경로의 빌드를 확인했음. HTTP96/업로드32, Service18, MFC 변환19, 전용 MySQL53 및 PC 저장 통합을 실행했음.
- API 반환 passage_id로 MFC의 해당 회차·이미지를 조회함. 더 최신 회차가 있어도 이전 회차를 정확히 조회하는 시험을 추가했음.
- 루트에서 SDK10.0.301/net8.0 빌드했으며 global.json 9.0.316은 보존했음. 개발 실행 위치와 SDK 선택 방식 확인 필요함.
- 운영 주소·터널·실제 작업 번호·운영 저장 검증은 후속 승인 대상임. process_context/MCU 이벤트 연결 및 혼합 판정은 이번에 임의 변경하지 않았음.
- 통합 시험 도구 run_storage_stack.py의 finally만 Windows 전용 DB 종료 확인으로 보완했음. 저장 로직·API 계약을 바꾼 것이 아님. 원본 도구는 보존했고 최종 영역에서 재검증했음.

## 김승환 — MySQL·Flask

- 기존 PC 통합본의 최신 API 조회형 Flask·DB 소스/자료를 반영했음. SQLite 직접 DB 구조로 되돌리거나 운영 Pi/DB를 변경하지 않았음.
- Flask tests_api 65개, 전용 로컬 MySQL/API를 거친 저장/Flask/이미지23개 검증이 통과했음. 운영 Pi 신규 검사 저장 성공과 구분해야 함.
- 스키마 의미 변경 없음. 실제 검사 회차3개·결과 행7개는 로컬 시험 데이터임. 실제 생산량으로 집계하면 안 됨.
- 다음 운영 시험에서 동일 passage_id의 검사·불량 코드·이미지와 실제 데이터 출처 표시 확인 필요함.
- 라벨 DEFECT+SIDE HOLD의 MCU 경로·MFC·API 최종 집계 차이는 합의 전까지 보존해야 함. preview 목록/CSV 시험 통과를 실제 운영 목록·CSV 완성으로 표시하면 안 됨.

전체 출처와 실제 변경 근거는 FINAL01_REPORT_20261022.md, FINAL01_SOURCES.json, FINAL01_FILE_LIST.md 및 build/verification 로그를 확인하면 됨.
