# 양승희 전달 초안 — FINAL-02 운전 명령 연결

**아직 전달하지 않은 검토 초안.** 최종 로컬 영역 `codex/final-integration`, 기준 `4758be3`. FINAL-01 이후 이번 변경만 설명함.

## 변경 내용

- 기존 CSerialManager 단일 COM 소유 구조에 Mega v0.3의 SESSION·HOME·MODE·START·PING·복구 명령 연결함.
- CDataManager에서 세션 echo/STATUS·전체 준비 보고·HOME_READY·시간·센서 CLEAR·보조 출력/준비 상태 해석함.
- CCommandManager에서 일반 명령과 STOP 우선 처리, 실제 송신/MCU 보고/미확인 구분, LIVE PING과 명시 복구 연결함. MCU 공정 FSM은 변경 없음.
- 기존 점검·설정의 Arduino 카드에 세션/HOME1/HOME2/BENCH/LIVE/비움/복구/회차정리 버튼 추가함. 새 화면 없음. 기존 시작·정지 버튼 사용함.
- 재연결·재부팅으로 자동 HOME/START/RESUME 하지 않음. STOP 이후 늦은 결과 폐기 및 CLEAR 보고 확인 전 송신 잠금 유지함.
- CManualDlg의 완료 설명을 조회 보고→MCU 보고로 바꿈. MANUAL 조그 기능을 지원하는 것으로 확대하지 않음.

전체 수정 파일/함수와 이유는 [FINAL02_CHANGE_INDEX.md](FINAL02_CHANGE_INDEX.md), wire 계약은 [FINAL02_PROTOCOL_V03.md](FINAL02_PROTOCOL_V03.md) 확인 필요.

## 유지한 기능

최신 화면·작업/레시피·알람 구조, currentInspection·검사 소유권·중복 실행 방지, 기존 TOP/SIDE 비전·결과 송신, FINAL-01 특정 DB 회차 조회·저장 소스 유지함. Arduino·모델·알고리즘·API 계약·DB 스키마 변경 없음. 원본 담당 브랜치/폴더는 수정하지 않음.

## 검증 결과

- 통합 MFC Debug/Release x64, 일반 Release 빌드 성공.
- FINAL-02 MemoryChannel 113 assertion, 기존 통신/비전111(기반94포함), PC43/구성, 숨김 UI41 통과.
- 독립 로컬 API/MySQL 저장 옵션 PC48/MFC121, Flask·회차/이미지23 통과. 운영 서버/Pi 미사용.
- 실제 COM·모터·서보·카메라·펌웨어 업로드는 미실행. Mega는 현재 다른 사람이 사용 중임.

## 확인 요청 — 추후 담당자 전달 시

1. 기존 Arduino 카드 내 준비 버튼/문구가 담당 화면 구성과 충돌하지 않는지 검토 필요.
2. 기존 시작 버튼은 `StartBlockedReason`과 동일한 준비/작업·레시피/영상 조건을 따르는지 확인 필요.
3. 실제 API 활성 작업·레시피를 MFC 상태에 반영하는 기존 미완료 연결 정리 필요. 이번에는 가짜 작업 생성이나 시작 제한 제거로 우회하지 않았음.
4. 통신 상태/마지막 STOP 기록/MCU 출력 보고/물리 동작을 구분하는 화면 동작 검토 필요.
5. 실제 Mega 사용 가능·사용자 승인 후 새 연결/세션·HOME·LIVE·START·복구 및 STOP 경합 확인 필요. 이미 끝난 Arduino/카메라 개별 시험 전체를 재시작하는 작업 아님.

FINAL-03은 아직 시작하지 않음. Git commit/push/PR/병합은 최종 로컬 통합 검증 후 사용자 별도 승인으로 진행함.
