# 우지훈 검토 요청 초안

작성: 2026-10-23 00:01 KST. 미전달·미게시.

feature/opencv fefa284→965ead3의 API44항목을 반영했음. Controller뿐 아니라 DTO·Service·Repository·DI·설정 예시·검증 코드를 같은 버전으로 결합했음. WorkOrders/InspectionSubmissions·UUID 재전송·이미지 저장 기능은 유지했음. MfcInspectionService는 최신 InspectionResultMapper/MfcDemoService로 기능 분리한 원문을 반영했고 이전 소스도 보존했음.

## 확인해야 할 사항

1. 같은 MIXED_AUTO 작업 아래 카메라/MCP 저장과 기존 업로드/조회 계약의 호환성을 검토해야 함. 새 전용 MySQL 저장·중복 요청·작업/UUID/이미지·이력/CSV/통계 대조는 통과했음.
2. QualityMonitoring은 운영 기본 비활성/TEMPORARY임. 이번 시험의3%/5%·60분·100개를 최종 정책으로 확정하면 안 됨.
3. MFC가 현재 로컬로만 기록하는 알람 확인/조치를 서버 GET/ACK/RESOLVE와 연결하는 범위를 양승희와 정해야 함. 웹은 GET 전용을 유지해야 함.
4. 운영 이미지 RootPath·API 실행 프로필·DB 터널 및 향후 Pi 이전은 이번에 바꾸지 않았음. 소스 결합 완료와 운영 배포를 구분해야 함.
5. DB schema.sql 변경 없음. 새로운 운영 마이그레이션/정책 변경은 별도 합의해야 함.

검증: API Release 경고0/오류0, 결과 변환19·품질23·HTTP133·새 로컬 MySQL192 및 PC/Flask 공동 저장 시험 통과. 전체 파일/함수/해시는 [통합 보고](LATEST_TEAM_INTEGRATION_20261022.md) 참조해야 함.
