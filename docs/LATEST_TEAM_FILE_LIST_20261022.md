# 최신 팀원 소스 반영 파일 전체 목록

작성: 2026-10-23 00:01 KST. 전체 해시는 [가져온 파일 명세](LATEST_TEAM_IMPORTS_20261022.json), [시험 보완 명세](LATEST_TEAM_LOCAL_ADAPTATIONS_20261022.json)를 참조한다.

원격 변경97항목은 추가70·수정26·기존 클래스 책임 분리1이다. API영역44, Flask영역53이며 신규 개발량을 뜻하지 않는다. 삭제 목록의 MfcInspectionService는 실제 결과 Mapper/DEMO 생성 클래스로 기능을 분리한 담당자 변경이다. 이전 원문은 기존 통합본과 로컬 build/verification/previous-source에 보존했다.

| 파일 | 원래 담당 | 반영 | 최종/보존 SHA256 앞16자리 |
| --- | --- | --- | --- |
| `server/README.md` | 우지훈 | 수정 | `275d9a5e984a0293` |
| `server/api/README.md` | 우지훈 | 수정 | `9c7b6eaf795af953` |
| `server/api/examples/history.http` | 우지훈 | 추가 | `247133d5f443aa30` |
| `server/api/examples/quality.http` | 우지훈 | 추가 | `71ff66ee380c66ba` |
| `server/api/examples/statistics.http` | 우지훈 | 추가 | `33194a156f7ec9e9` |
| `server/api/src/Manufacturing.Server/Controllers/MfcController.cs` | 우지훈 | 수정 | `7e63a5a29becff85` |
| `server/api/src/Manufacturing.Server/Controllers/PassageHistoryController.cs` | 우지훈 | 추가 | `d2af73862e051534` |
| `server/api/src/Manufacturing.Server/Controllers/PeriodStatisticsController.cs` | 우지훈 | 추가 | `58717520ce5ac092` |
| `server/api/src/Manufacturing.Server/Controllers/QualityController.cs` | 우지훈 | 추가 | `1220e355f090a936` |
| `server/api/src/Manufacturing.Server/DTOs/PassageHistoryResponse.cs` | 우지훈 | 추가 | `d209f2dcebe6bde9` |
| `server/api/src/Manufacturing.Server/DTOs/PassageResponse.cs` | 우지훈 | 수정 | `6051231b15bc2afd` |
| `server/api/src/Manufacturing.Server/DTOs/PeriodStatisticsResponse.cs` | 우지훈 | 추가 | `7ba410c5baa279ef` |
| `server/api/src/Manufacturing.Server/DTOs/QualityResponse.cs` | 우지훈 | 추가 | `bdea023762d230fe` |
| `server/api/src/Manufacturing.Server/Data/QualityPersistence.cs` | 우지훈 | 추가 | `86da8f56764f5fbf` |
| `server/api/src/Manufacturing.Server/Program.cs` | 우지훈 | 수정 | `ea09e07279f5bc5e` |
| `server/api/src/Manufacturing.Server/Properties/launchSettings.json` | 우지훈 | 수정 | `448dd20a3874956c` |
| `server/api/src/Manufacturing.Server/Repositories/InspectionRepository.cs` | 우지훈 | 수정 | `abbdfa02596463c5` |
| `server/api/src/Manufacturing.Server/Repositories/PassageHistoryRepository.cs` | 우지훈 | 추가 | `b6a35c93930e8389` |
| `server/api/src/Manufacturing.Server/Repositories/QualityRepository.cs` | 우지훈 | 추가 | `110eed3966eb484e` |
| `server/api/src/Manufacturing.Server/Repositories/WorkOrderRepository.cs` | 우지훈 | 수정 | `fb0e1deb9d31b92b` |
| `server/api/src/Manufacturing.Server/Services/InspectionResultMapper.cs` | 우지훈 | 추가 | `d53bb3c1173f4df1` |
| `server/api/src/Manufacturing.Server/Services/MfcDemoService.cs` | 우지훈 | 추가 | `66c50e50ec7f2e08` |
| `server/api/src/Manufacturing.Server/Services/MfcInspectionService.cs` | 우지훈 | 클래스 책임 분리 | `bb52b5e1c3a6780a` |
| `server/api/src/Manufacturing.Server/Services/PassageHistoryFilter.cs` | 우지훈 | 추가 | `cb044bb3833e0399` |
| `server/api/src/Manufacturing.Server/Services/PassageHistoryService.cs` | 우지훈 | 추가 | `9d9e91ea435ced34` |
| `server/api/src/Manufacturing.Server/Services/PeriodStatisticsCalculator.cs` | 우지훈 | 추가 | `098476ef5a414f53` |
| `server/api/src/Manufacturing.Server/Services/PeriodStatisticsFilter.cs` | 우지훈 | 추가 | `322b23f6543d680e` |
| `server/api/src/Manufacturing.Server/Services/PeriodStatisticsService.cs` | 우지훈 | 추가 | `1a369cd8a1c1dddd` |
| `server/api/src/Manufacturing.Server/Services/QualityCalculator.cs` | 우지훈 | 추가 | `eda74d68bc58a7d2` |
| `server/api/src/Manufacturing.Server/Services/QualityMonitorWorker.cs` | 우지훈 | 추가 | `eec27a755f9915c4` |
| `server/api/src/Manufacturing.Server/Services/QualityPolicy.cs` | 우지훈 | 추가 | `7146a27e9222b3f7` |
| `server/api/src/Manufacturing.Server/Services/QualityService.cs` | 우지훈 | 추가 | `a00f5f66b08974b5` |
| `server/api/src/Manufacturing.Server/Services/WorkOrderService.cs` | 우지훈 | 수정 | `015752b9f81ed0c4` |
| `server/api/src/Manufacturing.Server/appsettings.Local.example.json` | 우지훈 | 수정 | `5f616a3b0b316633` |
| `server/api/src/Manufacturing.Server/appsettings.json` | 우지훈 | 수정 | `1c39b97f6d03beee` |
| `server/api/검증/history_mysql_checks.py` | 우지훈 | 추가 | `268602333403561a` |
| `server/api/검증/mfc_contract/Program.cs` | 우지훈 | 수정 | `77a598ec41ddeb5c` |
| `server/api/검증/quality_api_checks.ps1` | 우지훈 | 추가 | `c9ed167e4fcd559a` |
| `server/api/검증/quality_contract/Program.cs` | 우지훈 | 추가 | `5b17e81a1ba895e8` |
| `server/api/검증/quality_contract/QualityChecks.csproj` | 우지훈 | 추가 | `33c7aaeda5d46438` |
| `server/api/검증/quality_mysql_checks.py` | 우지훈 | 추가 | `305fbfe5a710d245` |
| `server/api/검증/statistics_mysql_checks.py` | 우지훈 | 추가 | `cc2c70c240ccf20d` |
| `server/api/검증/submission_api_checks.py` | 우지훈 | 수정 | `41c4983b663b411b` |
| `server/api/검증/submission_mysql_checks.py` | 우지훈 | 수정 | `f2f7ceee458ffcba` |
| `server/flask_app/API_INTEGRATION.md` | 김승환 | 수정 | `f08aaa7243cef284` |
| `server/flask_app/README.md` | 김승환 | 수정 | `0bd8c7a43c91c4f4` |
| `server/flask_app/WORK_REPORT.md` | 김승환 | 수정 | `83de8244f4ff8f00` |
| `server/flask_app/app/api_client.py` | 김승환 | 수정 | `e2011255fa0ee5cf` |
| `server/flask_app/app/api_web.py` | 김승환 | 수정 | `a9ca55948827c8e9` |
| `server/flask_app/app/history_contract.py` | 김승환 | 추가 | `157ce5e9ca4b1424` |
| `server/flask_app/app/quality_contract.py` | 김승환 | 추가 | `460186c4cc39882e` |
| `server/flask_app/app/static/api_dashboard.css` | 김승환 | 수정 | `69e16e883d948f30` |
| `server/flask_app/app/static/api_dashboard.js` | 김승환 | 수정 | `d7d806df05f8d463` |
| `server/flask_app/app/static/compact.css` | 김승환 | 추가 | `b138e81ac742848a` |
| `server/flask_app/app/static/compact_ui.js` | 김승환 | 추가 | `735339e10d848797` |
| `server/flask_app/app/static/inspection_images.js` | 김승환 | 추가 | `a2d094658a4f7a79` |
| `server/flask_app/app/static/live_history.js` | 김승환 | 추가 | `1bfd06c21cccb54e` |
| `server/flask_app/app/static/period_statistics.js` | 김승환 | 추가 | `3bd0f354895afb15` |
| `server/flask_app/app/static/quality_chart.js` | 김승환 | 추가 | `aafaa1a181c9ce7d` |
| `server/flask_app/app/statistics_contract.py` | 김승환 | 추가 | `ed07bf9bdd9eb608` |
| `server/flask_app/app/templates/_history_panel.html` | 김승환 | 수정 | `bb5efdc101183416` |
| `server/flask_app/app/templates/_period_statistics.html` | 김승환 | 추가 | `96b1a7dad32725ad` |
| `server/flask_app/app/templates/_quality_summary.html` | 김승환 | 추가 | `0548cf82793b0ee3` |
| `server/flask_app/app/templates/_workspace_alerts.html` | 김승환 | 추가 | `ba24c827a1a7f223` |
| `server/flask_app/app/templates/_workspace_analytics.html` | 김승환 | 추가 | `efcfbc1c177759db` |
| `server/flask_app/app/templates/_workspace_criteria.html` | 김승환 | 추가 | `d307dd57f689a6cc` |
| `server/flask_app/app/templates/_workspace_lookup.html` | 김승환 | 추가 | `00092ca72e94dcd2` |
| `server/flask_app/app/templates/_workspace_operations.html` | 김승환 | 추가 | `cce0cba16012bb7d` |
| `server/flask_app/app/templates/api_dashboard.html` | 김승환 | 수정 | `6e6bb400a38c4d73` |
| `server/flask_app/docs/API.md` | 김승환 | 수정 | `2c948bb2a9e9f7ce` |
| `server/flask_app/docs/COMPACT_UI_AUDIT_2026-10-22.md` | 김승환 | 추가 | `2379c473d1c47618` |
| `server/flask_app/docs/COMPACT_UI_DEPLOYMENT_2026-10-22.md` | 김승환 | 추가 | `dc2d365ae40aa1ad` |
| `server/flask_app/docs/COMPACT_UI_RECHECK_2026-10-22.md` | 김승환 | 추가 | `bf0f15f2af4635e0` |
| `server/flask_app/docs/HISTORY_CSV_CONNECTION_2026-10-21.md` | 김승환 | 추가 | `31462d0439dac6e8` |
| `server/flask_app/docs/IMAGE_INTEGRATION_2026-10-22.md` | 김승환 | 추가 | `c5713501d1692c0a` |
| `server/flask_app/docs/LIVE_API_CHECK_2026-10-21.md` | 김승환 | 추가 | `97c208f4bce59019` |
| `server/flask_app/docs/MERGE_HANDOFF_2026-10-22.md` | 김승환 | 추가 | `0f545c7602bf3f35` |
| `server/flask_app/docs/OFFICE_UI_REVIEW_2026-10-22.md` | 김승환 | 추가 | `1399eeb6ca07b5f1` |
| `server/flask_app/docs/PERIOD_STATISTICS_2026-10-22.md` | 김승환 | 추가 | `dad1f0dd4df76578` |
| `server/flask_app/docs/PI_API_RECHECK_2026-10-21.md` | 김승환 | 추가 | `4ca4df7e347ae688` |
| `server/flask_app/docs/PI_LATEST_UI_DEPLOYMENT_2026-10-21.md` | 김승환 | 추가 | `a538471636fd8041` |
| `server/flask_app/docs/READABILITY_UI_2026-10-22.md` | 김승환 | 추가 | `c90259d78b58f860` |
| `server/flask_app/docs/REAL_RECORDS_UI_2026-10-22.md` | 김승환 | 추가 | `3ef66adf5779c29e` |
| `server/flask_app/docs/WORKSPACE_FUNCTIONS_2026-10-21.md` | 김승환 | 추가 | `e99f7191795c5f7e` |
| `server/flask_app/docs/WORK_SUMMARY_2026-10-21.md` | 김승환 | 수정 | `f0a6cb32d4320be0` |
| `server/flask_app/scripts/check_inspection_images.py` | 김승환 | 추가 | `8949e7c125338523` |
| `server/flask_app/scripts/pi/build_office_release.py` | 김승환 | 추가 | `f171289069811c88` |
| `server/flask_app/scripts/pi/build_workspaces_release.py` | 김승환 | 추가 | `3deb471da96f0a32` |
| `server/flask_app/scripts/pi/deploy_office_ui.py` | 김승환 | 추가 | `8d4b80eaddfc995a` |
| `server/flask_app/tests_api/browser_image_harness.py` | 김승환 | 추가 | `8c0018dddfc26b54` |
| `server/flask_app/tests_api/inspection_images.test.cjs` | 김승환 | 추가 | `16d59cc076152bfc` |
| `server/flask_app/tests_api/period_statistics.test.cjs` | 김승환 | 추가 | `b3c695aef4b1d69a` |
| `server/flask_app/tests_api/quality_chart.test.cjs` | 김승환 | 추가 | `439356bc478f77ac` |
| `server/flask_app/tests_api/test_gateway.py` | 김승환 | 수정 | `fc3bb622b8b5fb1d` |
| `server/flask_app/tests_api/test_history.py` | 김승환 | 추가 | `5a8d17ed5016088b` |
| `server/flask_app/tests_api/test_image_integration.py` | 김승환 | 추가 | `55e2c856f1498aa4` |
| `server/flask_app/tests_api/test_statistics.py` | 김승환 | 추가 | `cec01b48014bbfdb` |

## 신규 후보에서 보완한 시험 파일

제품 알고리즘·MFC 기능은 변경하지 않았다. 기존 실제 측면 시험 사진2장과 실행부, 최신 계약의 실제 SQL/HTTP/PNG 대조 시험만 추가/보완했다.

| 파일 | 처리 | SHA256 앞16자리 |
| --- | --- | --- |
| `tests/integration/run_mixed_auto_checks.cmd` | 시험 실행부 보완 | `f8b0efac151ef7c3` |
| `integration/pc/tests/run_storage_stack.py` | 시험 실행부 보완 | `819653778dd73a77` |
| `integration/pc/tests/latest_team_storage_checks.py` | 추가 | `d9b0fa4579aa922b` |
| `tests/fixtures/mixed_saved_frames/left.png` | 추가 | `8992fc5e49b84c31` |
| `tests/fixtures/mixed_saved_frames/right.png` | 추가 | `e339cd443bd9f2ed` |

새 보고서·출처 명세·담당 검토 초안 및 AGENTS/README/STATUS/HANDOFF/CHANGELOG의 최신 안내도 이 후보 안에서만 작성했다. 기존 소스 폴더에는 기록을 덮어쓰지 않았다. build/verification은 로컬 조사/검증 자료이며 운영 데이터나 Git 게시물이 아니다.
