# 양승희 검토 요청 초안

작성: 2026-10-23 00:01 KST. 미전달·미게시.

- 원격 feature/mfc 최신4758be3이 기존 통합 기준과 동일함. MFC 파일을 새 원격 소스로 덮어쓰지 않았음.
- 기존 FINAL-01~03의 SESSION/HOME/MODE/START/PING/STOP/복구, CameraFresh, 작업/검사/DB 식별자, 혼합 자동 인식, 제품별 레시피 자동 선택을 유지했음. 이번 PC 제품 코드의 MFC 수정은 없음.
- API는965ead3으로 결과 Mapper/DEMO 분리와 이력/통계/품질을, Flask는4922017로 최신 UI/조회 기능을 반영했음.
- 통합 Debug/Release·일반 Release, 숨김 화면41·작업UI10, 운전113·CameraFresh44·STATUS401·조회81·혼합4회차 시험을 재검증했음. 실물 COM/카메라/모터 검증 아님.

## 확인해야 할 사항

1. 기존 화면·작업·레시피·알람 기능과 통합 동작의 충돌 여부 검토해야 함.
2. 알람 화면의 로컬 확인/조치와 서버 ACK/RESOLVE를 구분해야 함. 현재 실제 quality 조회/원격 조치 연결은 미완성임. 우지훈 API 응답/조치 UUID 계약과 맞출 후속 범위를 정해야 함.
3. 혼합 작업에서 제품 종류를 미리 고르게 되돌리면 안 됨. TOP 인식 후 회차별 CAM_TOP/MCP_TOP_SIDE를 사용해야 함.
4. STOP 잠금·늦은 검사 결과 폐기·명시 복구·CLEAR/새 START 조건을 유지해야 함.
5. ESTOP ZIP은 v0.2/DIRECT 기본값이라 v0.3 대체로 쓰면 안 됨. 현재 펌웨어/NC 입력 확인은 다음 실물 단계의 별도 작업임.

변경 전체/근거: [최신 통합 보고](LATEST_TEAM_INTEGRATION_20261022.md). 새 후보에서 실제 연결 시험은 아직 진행하지 않았음.
