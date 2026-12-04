## 2026-10-26 10:07 KST — main 게시용 최종 검증 완료

main98738d0 기준의 별도 게시 checkout에서 최신 STOP/센서 보완을 다시 빌드·검증했다. MFC Debug/Release x64 성공, STATUS530·준비복구230·수동136·NC125·연속120·PC Debug/Release 각52·MFC 통신/비전111·네이티브 UI122·소스경로66 통과. 제품/시험2파일은 현재 실행 후보와 SHA256 동일하며 사용자 실행 파일·INI와 다른 worktree의 미커밋 상태 보존을 확인했다.

반영 대상은 코드/시험2개와 README·STATUS·변경 기록의5파일뿐이다. 실행 파일·개인 API 설정·검사/outbox·운영 DB·첨부 도면/렌더링은 제외한다. 실제 COM·장비 구동·펌웨어 업로드·운영 API/DB 저장·Pi 배포는 수행하지 않았다. 기존 main/팀원 이력을 보존하는 일반 커밋/푸시로 main만 갱신한다. 실물에서 정지 후 운전 준비 및 명시 복구가 가능한지는 사용자 확인이 남는다.

## 2026-10-25 18:47 KST — STOP 후 센서 감지 상태에서도 운전 준비 복구 가능하도록 최소 보완

실제 수신 조건(STOPPED/BENCH/BENCH_LOCAL, TOP LOW, AUX PHASE7/STOP_LATCH1)을 장비 없는 회귀 시험에 추가해 수정 전 415번째 검사에서 전체 STATUS가 사라지는 실패를 재현했다. CDataManager.cpp의 ApplyMegaMessage(sensorValue)에서 정상 STATUS 본문의 TOP/SIDE 감지 상태는 조립 중인 보고를 보존하고 완성 시 실제 취소/출력 상태를 반영하도록 고쳤다. 동일 LOW 보고 반복 시 준비 버튼이 깜빡이지 않는다. 비동기 SENSOR 전이·잘못된 값·다른 회차·누락·만료는 기존처럼 무효화한다.

CanBeginOperatorAction 및 기존 VERIFYEMPTY/RESUME/CLEAR/SESSION/HOME/LIVE 순서는 변경하지 않았다. 명시 사용자 확인이 있어야 복구를 시작하고 START는 별도다. 센서 감지로 전체 정보를 무효화하던 기존 구동 제한은 HOME 및 수동 구동 조건에 명시해 보존했고, START/CLEAR 센서 비움·NC OPEN·STOP 잠금은 유지한다. 수정 제품 파일은 Core/CDataManager.cpp 하나이며, tests/integration/final03_status_check.cpp에 TOP/SIDE/양쪽 감지·부분 보고·센서 전이·NC·구동 차단 회귀를 추가했다.

실제 수행: MFC Debug/Release x64 빌드 성공, STATUS530·준비복구230·수동136·NC125·연속120·PC Debug/Release 각52·MFC 통신비전111·네이티브 UI122·경로66 통과. 기존 Release 실행 경로에 반영했고 ApiEnabled=1/store/Pi 주소를 포함한 사용자 INI는 바이트 동일하다. 원본 소스/INI·수정 전 실패·검증 로그는 build/verification/stop-prepare-sensor-20261025에 보존했다. 실제 COM/장비 구동·펌웨어 업로드·운영 저장·Git 추가 게시는 하지 않았다. 다음은 사용자가 동일 MFC를 재실행·연결하고 실제 비움 후 운전 준비를 확인하는 단계다.

### 2026-10-25 15:59 KST — 게시용 checkout 최종 검증

이번 게시용 checkout에서 MFC Debug/Release x64·API Release(경고0/오류0)·Mega 컴파일을 실제 재실행해 성공했다. Mega는 flash66686·SRAM6889/8192(84%)이며 기존 메모리 여유 경고는 유지된다. 업로드·COM·실물 구동은 실행하지 않았다.

PC Debug/Release 각52, MFC 통신/비전111, 네이티브 UI122, 확대/역할별 해상도·PNG61, 연속 MCU29그룹·MFC120·비전145, 환경177·준비복구230·NC125·수동136·STATUS401, API 저장22/변환26, Flask 브라우저40, 경로/출처66을 통과했다. 최초 확대 시험 호출은 출력 폴더 인수 누락으로 실행 전 거부됐고, 올바른 인수로 재실행해61건을 통과했다. 검증 프로그램 오류정리의 기존 일반/ASan 결과는 앞선 기록이며 이번 UI122와 구분한다.

실제 MySQL 신규 저장·Flask Python HTTP 백엔드·운영 Pi·카메라·장비는 이번 게시 과정에서 재시험하지 않았다. 격리 DB/API26건은 동일 소스 후보의 앞선 검증 결과다. 현재 실행본911개 승인 소스와 다른 작업 폴더의 미커밋 상태 보존을 확인했다. Git 게시 대상은 소스·문서·시험101경로(신규18, 삭제0)이며 실행 파일·개인 설정·검사/outbox·DB·펌웨어 백업은 제외했다. Git 게시와 Pi 배포·Mega 업로드는 별개다.

## 2026-10-25 — 현재 통합본 main 게시 구성

이전 main2610adc + upstream ad16f98 + 현재 로컬 후보의 명시적 변경을 결합한다. MFC·PC·API·Flask 전체 일관된 소스, LIVE 연속 운전·ENV 단일 저장, LEFT1280×960/나머지1600×1200, UNKNOWN 사진 저장·새 회차 표시, UI 검증 예외 수명 수정을 포함한다. 제품 코드/모델/설정의 출처·검증·미검증은 아래 기록을 보존하며, Git 게시는 Pi 배포·Mega 업로드·실물 검증 성공과 구분한다. 최초 UI 힙 오류는 검증 프로그램의 예외 정리 경로로 재현/수정됐으며 정상 실행본의 버그로 변경하지 않는다. 개인 설정/실제 사진/outbox/DB/비밀번호/실행 산출물은 제외한다.

## 2026-10-25 15:36 KST — UI 검증 실패 경로의 객체 수명 보완

수정 파일: tests/integration/mfc_ui_integration_check.cpp(InitInstance의 별도 mcpPipeline 수명, FixtureWindowLifetime, 시험 전용 WaitForInspection/FailAt), 신규 tests/integration/run_ui_memory_checks.py(격리 사진/메모리 통신 fixture·실패4지점·병렬/ASan 검증). 실제 MFC/비전/MCU 제품 소스/설정/실행 파일은145개 해시 동일하다. 오류 복구 버튼 관련 중지·LEFT1280/4:3·운전/판정/서버 기능을 유지한다.

수정 전 ASan이 CVisionIntegration::~CVisionIntegration→Cancel에서 이미 파괴된 CDataManager.currentInspection 접근을 확인했다. 수정 후 동일 강제 실패1회, 일반 병렬8건 및 전체 ASan6건 기대 결과 통과. 의도한 예외 종료2와 실제 힙 손상 종료를 구분한다. 최초 재현·전체 스택·수정 전 소스·시나리오별 로그/해시는 build/verification/memory-fix-20261025에 보존한다. 실물 시험은 사용자 수행이며 Git 게시/운영 데이터 변경 없음.

## 2026-10-25 15:14 KST — 승인된 LEFT1280×960 예외

camera_modes.h/.cpp: TOP/RIGHT1600×1200을 유지하는 logical role별 선택 추가. camera_frames.cpp: 장치 index와 별개인 TOP0/LEFT1/RIGHT2로 선택기를 호출. side_inspection/app.h는 독립 도구 설정과 통합 실제 크기의 주석만 정정. IntegrationPipeline.cpp는 로컬 capture_profile 기록만 정정. transfer_image_checks.cpp에 LEFT1280 모드·16:9/잘못된 역할/비MJPEG 거부·기존640 검사·핀 표시·mixed-size PNG 동일 전송을 추가했다. integration/pc/README와 승인된 후속 소스 해시는 실제 변경에 맞췄고 원래 upstream 해시 기록은 보존했다.

Debug/Release 빌드와61/52/52/111/145/66 검증 통과. 실제 LEFT 영상은 아직 확인하지 않았다. 실제 장비/서버/DB/Git 조작 없음. 이전 오류 복구 버튼 중지는 유지한다. 변경 전 파일/해시·검증 로그는 build/verification/left-1280-20261025에 보존한다.

## 2026-10-25 14:54 KST — 승인된 2·3·4 로컬 결합·장비 없는 검증

우지훈 ad16f98의 촬영/검사용 축소/4:3 검출 이미지/표시·저장, 새 회차 자동 표시, UNKNOWN TOP-only HOLD 저장·조회와 API/Flask를 별도 후보에 결합했다. 기존 연속 운전/온습도 변경의48경로를 대조·보존했으며 제품 소스 충돌은 CVisionIntegration.cpp/CMonitoringDlg.cpp의 의미 보존 3방향 결합으로 해소했다. 기존 실행 영역은 변경하지 않았다. 추가 작성은 테스트 출처용 approved_local_combination_20261025.json과 source_layout_check.py의 명시적 후속 해시 읽기다. 원래 소스 이동 및 upstream 해시 문서는 그대로 유지한다.

사용자 승인에 따라 DEFECT > HOLD > PASS를 채택해 확정 불량과 다른 채널 HOLD를 함께 보존·저장한다. MCU 라벨 경로/명령/FSM·알고리즘/모델 변경은 없다. 검증 통과 및 미실행 범위·초기 UI 힙 오류/단독 재실행·ASan 결과와 카메라 고정1600 모드의 QHD 기록 불일치는 PROJECT_STATUS 최상단을 따른다. 상세 경로별 출처/해시는 검증 evidence의 source-combination.json 및 candidate-change-manifest.json이다. 이 기록은 실물·운영 Pi 적용 완료를 뜻하지 않는다.

## 2026-10-24 23:17 KST — LIVE 연속 운전 로컬 구현·장비 없는 검증 완료

사용자 '연속운전 부분도 수정' 승인으로 START1회 유지·보조 처리/다음 투입대기의 메인 회전·정상 시퀀스 종료 후 다음 투입 자동 허용을 기존 MCU/MFC에 반영했다. LIVE에만 적용하고 BENCH 단일 회차를 유지한다. 기존 TOP/SIDE 촬영·정상서보 배출 정지, 기구값·라벨 SIDE 필수·혼합 인식·UUID/회차·STOP/NC·환경 단일 저장을 보존했다. 새 RUN_STATUS V1에서 실제 세션/회차/세대/기한이 맞는 투입 허용만 화면에 표시한다. PC의 자동 START/CLEAR/VERIFYEMPTY 송신은 없다.

일반 새 펌웨어 화면은 회차별 다음 준비/별도 복구 버튼을 숨기고 '운전 준비'로 정리했다. 사용자의 원인 조치·정지·비움과 필요한 HOME 움직임 확인 후 기존 BENCH/VERIFYEMPTY/RESUME/CLEAR 실제 성공·IDLE을 확인하고 필요한 SESSION/HOME/LIVE만 이어간다. 개별 복구/상세8명령은 보존하고 START는 별도다. 완료사진은 다음 실제 TOP 요청까지 유지하며 저장 대기열 초과 자료는 불변요청으로 보존 후 STOP하고 배경처리한다.

실행 검증: MFC Debug/Release 최종 빌드·Mega66,686B/SRAM6,889B(84%, 잔여1,303B/메모리 경고), 신규 MCU29·MFC120·비전/저장145·준비/복구230·UI122(실패0) 통과. 기존 메인96·S1 6·sensor3·라벨23·수동22·smoke, 환경177·NC125·수동136·STATUS401·FINAL02 113·PC Debug/Release 각43·MFC111도 통과했다. 저장4건은 주입 모의 sender이며 운영 DB 성공이 아니다. STATE/RUN 분할 수신과 유지된 PC STOP 잠금 경계도 반영했다. 로그/기준해시는 build/verification/continuous-run-20261024에 보존한다.

실제 COM/카메라/업로드/구동·운영 API/DB/Pi·Git 변경 없음. 새 MFC는 기존 실행 경로에 빌드했으나 **새 Mega 펌웨어는 미업로드**다. 구 펌웨어는 기존 단일 회차로 동작한다. 개인INI·기존 환경/NC/수동 모듈·활성 모델/설정·기존 다른 폴더·게시 checkout main2610adc를 보존했다. 시퀀스 종료와 실제 배출/비움 확인은 분리하며 실물 반복성·부저 무음·S2/S3·메모리 여유는 별도 검증이다. [변경·모의검증·실제 적용 경계](CONTINUOUS_RUN_20261024.md).

## 2026-10-24 22:49 KST — 온습도 기준 단일 저장·운전 독립 설정 구현 완료

사용자 최신 지시로 환경 모니터링의 PC 참고 저장/MCU 적용을 '환경 기준 저장' 하나로 바꿨다. LIVE/BENCH·이송/검사·수동·STOP/FAULT·NC 상태와 무관하게 임계값만 변경하며, 실제 USB·최신 ENV·단일 요청·일치 ACK·기한 확인을 유지한다. 환경 응답 대기 중 LIVE PING/수동 감시/검사 결과 전송 유지, STOP 우선·복구/결과 송신 잠금 유지, 재연결/부팅/ENV_READY 후 과거 적용 확인 무효화를 구현했다. 사용자 MFC 종료 확인 후 기존 실행 경로에 Debug/Release를 빌드했다.

이번 실행 검증: MFC 환경177·NC125·FINAL02 113·운전복구189·수동136·혼합87, PC Debug/Release 각43·MFC111·UI112(실패0), MCU 환경39·IRQ7·NC29·라벨23·수동22·smoke4 통과. Mega 컴파일·포함 소스트리 대조 성공: Flash63,962B/SRAM6,702B(81%, 기존 경고). UI 첫 시도에서 삭제된 버튼을 참조하던 시험을 정정한 뒤 최종 통과했다. 코드/시험12파일을 수정했고 기존 공정·기구값·YOLO 모델/설정·개인INI는 보존했다. 기존 부저 무음이 해결됐다는 뜻은 아니다.

실제 COM/카메라/구동·펌웨어 업로드·운영 API/DB/Pi·Git 변경 없음. **새 MCU 제한 변경은 실물 미적용**이다. 환경 기준은 기존 RAM 계약으로 재부팅 시 기본값 복귀다. [전체 변경/검증/적용 경계](ENVIRONMENT_SAVE_20261024.md).

연속 운전은 수동1개 투입·검사/정상배출 정지 유지, 보조 처리/빈 메인 대기 중 회전·보조 완료 후 자동 다음 투입 허용이라는 방향을 사용자와 확인했다. 별도 투입 차단 장치를 추가하지 않는다. 이번에는 흐름만 기록하고 연속 운전 MCU/화면은 구현하지 않았다. 다음에는 MCU 내부 회차 종료·빈 메인 대기 타임아웃·출력 종료와 물리 배출의 의미를 분리하는 구현이 필요하다.

## 2026-10-24 21:19 KST — Pi API 주소 전환·MFC 연결 확인

사용자가 MFC 서버 주소를 바꾼 뒤 연결 성공을 확인했다. 현재 Pi API 주소는 http://192.168.0.204:5000, Flask 웹은 5001이다. PC에서 API health200·DB health200/CONNECTED·최근 실제 검사 목록200/37건·품질 summary200을 읽기 요청으로 확인했다. 이전 MFC 저장 주소는 192.168.0.101:5000이었고 그 PC의 DB/최근 목록 조회는 3초 시간초과였다.

이번에는 코드·INI·서버 설정·DB 데이터·장비·Git을 변경하지 않았다. MFC 화면의 연결 성공은 사용자 확인이며, Pi 주소에서 새 검사 저장/이미지 업로드·장비 자동 분류 성공은 이번에 검증하지 않았다. 아래 21:13 통합 완료의 운영 서버 미실행 설명은 당시 이력이다.

## 2026-10-24 21:13 KST — 최신 MFC 결합·장비 없는 검증 완료

사용자 승인으로 기존 `final-mfc-ui-integration-20261023`을 보존한 별도 `tmp/final-mfc-merged-20261024` 후보에서 feature/opencv ad11797의 최신 MFC를 기존 통합 제어와 결합했다. 실행은 후보의 `mfc/x64/Release/ManufacturingHMI.exe`다. 새 후보는 파일 폴더이며 Git 커밋/푸시/PR/병합은 하지 않았다. 기존 원본827파일 SHA256 동일·삭제0·기존 게시 checkout HEAD/dirty 동일.

최신 UI·최근DB50·사진 검증/유지·서버 품질 알림/ACK·원문 고정 재전송을 반영하고, 일반3절차/상세8명령·기존 단일Serial/STOP·ENV 일치ACK/NC·혼합 검사/CameraFresh/작업·저장 대응을 보존했다. Arduino·모델·알고리즘·640×480·S3우157°/보조9500ms·서버/DB/Flask는 변경하지 않았다. 새 서버 기능은 최신 서버 계약 제공이 필요하며 이번에 서버 묶음을 반입/배포하지 않았다.

이번 후보에서 Debug/Release 성공. 환경135·NC122·수동136·FINAL02 113·작업46·STATUS401·혼합87·시작설정48·운전복구/품질189·회차조회81·품질HTTP24+4·재전송33+44·Windows잠금14·최근50/UI101·작업HTTP11·PC각43·MFC111·네이티브UI111(실패0) 통과. MemoryChannel/저장사진/실제ONNX/임시파일/loopback HTTP만 사용했다. 실물/COM/카메라/운영 API/DB/Pi는 미실행.

기존 사용자 INI는 바이트 동일하며 이 PC의 ApiEnabled=1 설정을 유지한다. 기존 outbox357파일/90,509,090바이트를 해시 대조해 복사했다(completed31·검사증거35·pending0). 재전송/실제 저장은 하지 않았다. 기존 실제 flash/EEPROM 백업은 원본 build 이력에 남아 있다.

다음은 새 후보와 최신 운영 서버의 연결 확인 및 변경 접점 실물 검증이다. 완료한 Arduino·카메라 개별 시험을 다시 초기화하지 않는다. 기존 부저 무음·S2/S3 반복성·USER_BANG·NC 실물/판정정책 문제는 남아 있다. [전체 보고](MFC_MERGE_REPORT_20261024.md) · [사용법](MFC_통합본_간단사용법_20261024.md). 아래 날짜별 설명은 작성 당시 이력이다.

## 2026-10-23 18:17 KST — 새 YOLO 모델만 별도 반입 / 현재 MFC는 기존 모델 유지

사용자 요청으로 홍석민 feature/yolo d8a7332의ONNX/PT 두파일만 integration/pc/assets/candidates/yolo_d8a7332_20261023/에반입했다. 데이터셋/학습코드/다른담당코드는통합하지않았다. 후보YAML·레시피목록·원본SHA/출처·사용안내를같이준비했다. 기존모델/default설정/Release·DebugINI등보호7파일전후SHA동일.

후보ModelVersion=YOLO26n-d8a7332-20261023-candidate, 별도레시피candidate-d8a7332로기존작업3과구분한다. 기존판정수치/qualified-v2규칙·혼합자동인식·MCU정책은유지한다. 구성/해시독립확인38개통과. 실제새모델추론/정확도시험·MFC설정전환/재실행·카메라/COM/구동·운영작업/DB·Git변경은하지않았다. 제품코드변경이없어새빌드는없다.

나중에회차종료후MFC를닫고ModelConfig/RecipeCatalog두설정을함께선택해재실행하며, 실제시험은후보작업토큰으로기록한다. 현재는기존모델로계속사용한다. [전환·복귀방법/파일/검증범위](YOLO_MODEL_SWITCH_20261023.md). 환경부저무음은이전대로미해결.

## 2026-10-23 17:59 KST — 환경 주의 판정은 수신 / 실제 부저 무음 미해결

사용자 CSV213행에서 정상187·주의25·초기센서오류1, 주의25건 모두valid1/음소거0을 확인했다. 최고습도75%이며 위험기록은0이다. 사용자는기준미변경·S=D8/5V/GND연결확인. 소스와설치HEX/ELF의64,058B·실제D8/Timer2ISR/주의2kHz경로를확인했으나이는실제파형/소리검증이아니다.

사용자별도승인으로정지·비움·MFC종료후실제IDLE/BENCH·양출력0·NC닫힘확인,기존ENV_SET만으로8초주의상태를만들었다. 임시ACK/원래28/65/35/80복원ACK와WARNING·음소거0을확인했고COM4닫음. 사용자는8초에도전혀소리가없었다고확인해발음시험실패로기록했다. 펌웨어/제품소스/HOME/START/RESUME/구동/운영데이터/Git변경없음. 재부팅으로세션/HOME준비는초기화됐다.

미해결:실제전원·케이블·D8출력·부저모듈중원인미확정. 멀티미터가없어전압/파형미계측. 다음은모듈표기·배선사진대조이며필요시별도정상장치대조. 현재환경화면에는부저상태문구가없어해당문구를찾도록한안내는정정했다. [근거/실행명령/실제성공·실패](ENVIRONMENT_BUZZER_CHECK_20261023.md).

## 2026-10-23 16:48 KST — 환경·D26 NC 통합판 실제 적용·온습도 수신 확인

사용자 배선 완료와 MFC/시리얼 종료·비움·버튼 해제 확인 뒤 COM4의 이전 우157° 펌웨어 flash/EEPROM을 보존했다. 기존 프로그램57,852B 전부가 알려진 이미지와 일치했다. 현재 최종판은64,058B/SRAM6,702B이며 쓰기·읽기 검증 성공. 초기 적용에서 발견한 DHT 인터럽트 자기신호 오인과 완료시각 역전 만료를 환경 수집부만 보완했고 각 시도 이미지·실제 실패 로그를 보존했다.

실물 확인: 약42초 조회에서 초기 측정 대기1건 뒤 온습도20회 연속 valid1/NORMAL,24.0~24.9°C/30%RH. NC 해제 입력은4회 NC_OPEN0/LATCH0, IDLE/BENCH·회차0·메인/보조 출력0/예약0. 조회 명령만 송신했고 COM은 닫았다. HOME/START/RESUME/수동 이동·운영 데이터·Git 게시는 하지 않았다.

소프트웨어: 최종 환경32·AVR 경계7·ESTOP27·smoke4·라벨23·수동22 PASS. 기존 메인96/S1guard6/sensorguard3, MFC Debug/Release·환경135/ESTOP122/운전복구172/FINAL02 113/수동136/혼합87/STATUS401/작업46, PC각43/MFC111/UI102(실패0) PASS. 초기 고정시각·직접에지 주입 시험이 실제 AVR pending/시각 경계를 놓쳤던 한계도 기록했다. 메인·보조 코어·수동 원본은 해시 동일, 우157°·보조9500ms와 기존 판정/저장 계약 유지.

미실행: 실제 NC 버튼 누름·해제·복구, MFC 환경 화면/부저/임계값 적용/CSV, 환경과 실제 분류의 동시·장시간 시험. 다음은 현재 Release EXE → COM4/115200 연결 → 환경 모니터링의 실제값/그래프 확인이다. 표시만 보려면 운전 준비·HOME·START가 필요 없다. 버튼 해제만으로 자동 복구/재출발하지 않는다.

[전체 변경·실제 실패/보완/성공·사용 순서](ENVIRONMENT_ESTOP_DEPLOYMENT_20261023.md). 로컬 근거는 `build/verification/environment-estop-20261023/deployment-manifest.json`이며 실제 장비 백업/로그/산출물을 Git에 자동 게시하지 않는다. 아래 미배선·미업로드 표기는 각 작성 시점의 보존 이력이다.

## 2026-10-23 15:39 KST — DHT11 환경 추가판 소프트웨어 통합·검증 완료 / 실제 업로드 전

사용자 제공 `MFC_EnvironmentMonitoring_Module.zip`이 DHT11 온습도·수동 피에조 부저·MFC 환경 탭 모듈임을 확인했다. 사용자가 Uno 단독 실물 시험 완료를 확인했으며 그 시험을 반복하지 않았다. 아직 배선 전이므로 기존 핀과 겹치지 않도록 센서DATA18·부저신호8을 새 코드에 예약했다. 현재 Mega에는 직전 우157° v0.4가 유지되며 환경 추가판을 실제 업로드하지 않았다.

현재 후보에 비차단 DHT11 측정·2초 ENV 보고·7초 유효기한·체크섬·히스테리시스·부저·명시 ENV_SET/ACK를 추가했다. 기존 단일 Serial/로그 큐·STOP 우선·MCU 공정 FSM/시간/각도/수동과 혼합 비전·작업·저장 계약은 유지했다. MFC 환경 탭의 기존 그래프/CSV/PC 참고 기능을 보존하고, 실제 지원·IDLE/BENCH·회차0·출력 종료 때만 MCU 기준 적용을 허용했다. 일치 ACK 이전 성공 표시·시간초과/STOP/단절 후 자동 재시도는 없다. 환경 이상을 제품불량/설비FAULT로 대신 기록하거나 자동으로 벨트를 멈추지 않는다.

완료: Mega63002bytes/SRAM6683(81%, 기존 경고 유지)·실제 의존 경로 검사, MCU환경32·기존 메인96/smoke/S1guard6/sensorguard3/라벨23/수동22, MFC Debug/Release·환경135·기존113/172/136/87/401/46·PC각43/MFC111/UI102(실패0) 통과. 모든 새 시험은 장비 없는 모의/저장 이미지/숨김UI이며 실물 성공으로 기록하지 않는다.

미실행: 새 환경 펌웨어 업로드·배선·COM 개방·실측값/부저·기존 분류와 센서 동시 구동/장시간 시험. 운영 API/DB/Pi·Git 게시 없음. 다음은 사용자가 D18/D8 배선을 준비한 뒤 새 환경판을 적용하고, 기존 COM 연결만으로 환경 탭이 갱신되는지 확인하는 단계다. 환경 표시에는 HOME/START가 필요 없다. 환경 영속 DB 저장은 추가하지 않았으며 MFC 이력/CSV 범위다.

[변경 파일·배선·통신·검증·미검증](ENVIRONMENT_MEGA_INTEGRATION_20261023.md) · 로컬 원시 근거 `build/verification/environment-20261023/integration-manifest.json`.

## 2026-10-23 14:07 KST — S3 RIGHT 157° 실제 적용

사용자가 조정한 실제 보조 RIGHT_SLOT=157000L을 확인하고 과거160° 주석/안내·현재 README를157°로 맞췄다. smoke에 우157° 설정/렌즈불량 RIGHT 목표 검증을 추가했다. 기존 중앙5°/좌60°·보조9500ms/PWM192/속도60·메인 센서/이송/서보·정책은 유지했다.

실제 COM4 Mega의 기존 flash/EEPROM을 백업하고 새57852bytes 쓰기·읽기 검증에 성공했다. 컴파일 실제 MAIN/AUX/ManualControl 경로 확인, 메인96·smoke·S1guard6·sensorguard3·label23·manual22 통과. STATUS/LINK_STATUS에서 v0.4·IDLE/BENCH·양벨트 출력0·AUX9500·HOME 준비0을 확인하고 포트를 닫았다. 구동 명령·새각도 실물 분류 시험·운영 데이터·Git 게시 없음. MFC 재연결 후 명시적 운전 준비가 필요하다.

[변경·백업·검증·실제 적용 기록](MCU_S3_RIGHT_157_DEPLOYMENT_20261023.md)

## 2026-10-23 04:55 KST — 기존 실장 프로그램 보존·수동 v0.4 실제 적용

사용자 명시 지시로 MFC 종료 후 COM4 기존 flash/EEPROM을 읽어 별도 로컬 백업에 보존하고 v0.4를 업로드했다. 외부 전원은 사용자 지시대로 유지. 기존 실제 v0.3은8000ms였으며 복원 빌드54948bytes와 전 바이트 일치했다. 새9500ms는 사용자 추가 승인이다. 최종 flash57852bytes 쓰기/읽기 검증, 실제 MANUAL_STATUS V1·AUX9500·IDLE/출력0·S1/S2 SIGNAL0 조회 성공. STATUS/LINK_STATUS 외 구동/준비/복구 명령 없음. COM 종료.

실제 변경 코드는 별도 수동 후보의 compile.ps1뿐이다. Arduino cpp 복사 위치 때문에 첫 빌드가 외곽 과거 보조8000ms 소스를 선택한 문제를 실제 응답으로 발견했다. 기본 build를 해당 펌웨어 내부로 옮기고 compiler dependency에서 MAIN/AUX/ManualControl 경로를 검사해 다른 소스이면 실패시켰다. 올바른 빌드로 재업로드·9500 응답 확인했다. 실패/첫 적용 원시 기록은 백업에 보존. verify_ui_mcu_sources.py는 이 helper 한 파일만 추가된 보존 예외로 명시하고 원본19·원본721·나머지 보호 해시 검사를 유지한다.

검증: 올바른 빌드·잘못된source tree 거부·메인96/smoke9500/S1guard6/sensorguard3/label23/manual22 재실행 통과. MFC 소스 변경/재빌드 없음, 기존 GUI 모의 결과를 새 실물 조작 성공으로 취급하지 않음. SRAM79% 경고 유지. [전체 적용·복원·사용법](MFC_MANUAL_DEPLOYMENT_20261023.md). README/AGENTS/설명서/수동 보고·현황·결정을 실제 적용 상태로 갱신한다. Git·운영 데이터·알고리즘·서보 기준 변경 없음. DB/current503은 별도 미해결.

## 2026-10-23 04:32 KST — 운전 준비 후 START 비활성 실물 화면·서버 조회 분석

사용자 캡처에서 외부 SESSION 확인1·HOME1/2=1/1·준비정보1·준비 완료와 3카메라 수신을 확인했다. 운전 시작은 작업 상태 확인 필요로 비활성이며 검사 조회는 시간 초과다. 실제 운영 주소에 읽기 전용 GET 4건을 수행했다: health 200, DB health 503 DATABASE_UNAVAILABLE, 현재 작업 503 WORK_ORDER_DATABASE_UNAVAILABLE, 최근 검사 503 DATABASE_UNAVAILABLE. DB 연결 실패가 확인됐고 서버 프로세스 생존과 DB/작업 준비를 구분한다. SSH 터널 등 서버 내부 정확한 원인은 조회 응답만으로 확정하지 않는다.

`CDataManager::StartBlockedReason/WorkBlockedReason`은 최신 서버 작업 확인을 요구한다. MCU 준비 재실행이나 안전 조건 제거 대신 서버 DB 연결 복구가 우선이다. `CMonitoringDlg::Refresh`에서 기존 OperatorNotice가 비어 있지 않으면 상세 차단 사유보다 우선 표시하는 부분은 설명 부족의 원인으로 파악했으며 소스 수정은 하지 않았다.

수동 후보는 미업로드다. 실제 지원 보고 없이 버튼을 켜지 않는 기존 제한은 유지한다. 이번에는 PROJECT_STATUS와 본 기록만 갱신했고 COM/업로드/구동/빌드/제품 소스·설정/운영 DB 쓰기/Git 작업은 하지 않았다. 과거 모의 통과를 현재 실제 수동 동작 성공으로 표시하지 않는다.

## 2026-10-23 — 실제 수동 제어 확장 완료(소프트웨어/모의)

사용자 ‘MFC·Mega 수동 제어 연결 및 모의 검증’ 승인으로 별도 v0.3 복제19파일에 수동 확장 후보를 작성하고 최신 MFC의 수동 패널을 실제 typed 명령에 연결했다. [전체 변경 파일/함수·프로토콜·검증·미검증](MFC_MANUAL_CONTROL_20261023.md), [수동 시작 기준 해시](MANUAL_CONTROL_BASELINE_20261023.json). 기존 v0.3/과거 Arduino 폴더·자동 FSM/시간/각도·모델/비전·서버는 보존했다.

MFC: ManualControlProtocol, MachineStatus, DataManager, CommandManager, SerialManager, ManualDlg와 프로젝트/시험을 보완했다. 호환 지원 보고/세션/실제 BENCH/IDLE·출력·복구 확인 후만 허용한다. PWM/ms·서보1~3 각도/±1·±5, 전체 STOP, ACK/DONE/목표/STATUS 확인 및 PING/보고 만료 제한을 연결했다. 기존 MOVE2로 자동 이송시간을 바꾸는 부작용을 피했다. 보조 PWM 부호를 보고값으로 표시하며 준비는 여전히 출력0만 인정한다.

Mega: 새 manual_v03_20261023의 통합 dispatch·ManualControl.inc만 동작 확장. MAIN/AUX 원본 함수·Settings는 그대로다. 명시 token 명령·유한 출력시간·heartbeat2500ms 취소·명령 종료 보고. 부팅/HOME/START/구동을 자동 수행하지 않는다.

검증: Mega57,852bytes/SRAM6,504(79% 경고), MCU 새22·기존96/6/3/23+smoke, MFC Debug/Release·새수동136·UI102/실패0·PC각43/MFC111·기존113/172/87/48/원자STATUS401 통과. 수는 포함 관계가 있어 합산하지 않는다. 처음 수동 PING 대기 시작 누락·시험의 자동 STATUS 송신 개수/가상 미래 시각 전환을 보완하고 최종 통과했다. 제품의 시각 역행/부분 수신 차단은 완화하지 않았다.

설명서/화면검토/현황을 갱신했다. Arduino CLI는 컴파일만 수행했고 COM·업로드·모터/서보·운영 데이터·Git 작업은 하지 않았다. **새 펌웨어 미업로드로 실제 수동 버튼 활성/장비 동작은 미검증**이다. 기존 v0.3의 NC ESTOP 미지원, 서보3·S2 문제를 해결 완료로 기록하지 않는다.

## 2026-10-23 — 화면 항목 읽기 전용 검토·수동 제어 공백 확인

`MFC_화면항목_검토_20261023.md`에 운전·점검·세부 창의 표시/버튼 의미, 실제 연결 여부, 유지/정리/추가 후보를 기록했다. 사용자가 수동 기능을 필요하다고 명시해 삭제 후보에서 제외했다. 현재 시연 전용 버튼을 실제 제어로 바꾸려면 MFC 송수신/응답 처리와 Mega 통합 입구 보완이 필요함을 소스로 확인했다. MOVE2 ms의 자동 T_MOVE2 변경 부작용도 확인해 그대로 매핑하지 않는다.

제품 코드는 수정하지 않았다. 이번 빌드/시험/COM 개방·구동·업로드·운영 데이터·Git 변경 없음. 기존 Arduino 수정 금지 조건의 변경 승인 여부를 질문했으며 구현 완료로 기록하지 않는다. PROJECT_STATUS와 파일 출처 명세를 문서 상태에 맞춰 갱신한다.

## 2026-10-23 03:14 KST — 실행 파일 기본 카메라 설정

사용자 EXE 직접 실행 요청 반영. 실제 앱 시작점에서만 실행 파일 옆 기본 INI를 읽고 기존 CVisionIntegration에 프로세스 환경 설정으로 전달한다. 어댑터/모델/프레임 수집 알고리즘은 수정하지 않았다.

- `mfc/ManufacturingHMI/ManufacturingHMI.cpp`: InitInstance에서 창 생성 전 EXE 절대 위치 확인·기본 설정 적용. 파일 누락 시 경고. COM/HOME/START 없음.
- `mfc/ManufacturingHMI/Core/CStartupConfiguration.h`: ApplyDefaultPipelineConfiguration. 명시 환경 설정 우선, 기본 파일만 자동 선택, 실패 시 활성 설정을 만들지 않음. Windows 전역 환경/레지스트리 변경 없음.
- `mfc/ManufacturingHMI/ManufacturingHMI.vcxproj`: 시작 설정 헤더 등록.
- `integration/pc/MfcIntegration.props`: 실제 ManufacturingHMI 빌드 후 없는 기본 INI만 배포. 기존 사용자 INI 유지, UI 시험 프로젝트에는 배포하지 않음.
- `integration/pc/config/mfc.default.ini`: 기존 TOP0/LEFT1/RIGHT2·live·모델/레시피, 업로드 비활성. 운영 설정/비밀번호 복사 없음.
- `tests/integration/startup_configuration_check.cpp`, `run_startup_configuration_checks.cmd`: 기본 설정48검사. 작업 폴더 독립·한글/공백 경로·명시 비활성/없는 경로 우선·누락 오류·Debug/Release 자산 경로/매핑/업로드 비활성 확인.
- 설명서·현황·결정·보고·출처 명세: EXE 직접 실행으로 갱신. 이전 실행기는 보존하되 필수 조작에서 제외.

이번 재검증: Debug/Release x64 빌드, 시작 설정48, 실제 MSBuild 배포 target 2조건, PC Debug/Release·MFC111·UI86 통과. 실제 앱을 열어 카메라를 수집한 시험은 하지 않았다. 기존 API/DB 시험은 이전 통합 검증이며 이번에는 다시 실행하지 않았다. Arduino/Serial/비전/서버 제품 소스·원본 작업 영역·Git 보존.

## 2026-10-23 — 최신 UI·MCU 제어 결합 후보

사용자 승인: 최신 양승희 2차 ZIP UI + 기존 최종 통합 제어를 별도 후보에서 결합, 장비 없는 검증까지. 추가 요청으로 쉬운 사용 설명서 작성.

- 기존/ZIP 보존: [기준 해시](UI_MCU_BASELINE_20261023.json), [전체 파일별 출처/함수](UI_MCU_CHANGES_20261023.md), [최종 소스 지문](UI_MCU_SOURCES_20261023.json).
- 일반 사용자 동작3개를 기존 CommandManager에 연결하고 8개 개별 기능은 상세 modeless 점검창에 보존. 실제 MCU 응답마다 진행, 실패/STOP/세대 변경 후 후속 명령 중단. 새 공정 FSM 없음.
- 최신 운전/환경/품질/작업 표시를 유지하면서 기존 실제 검사·저장·회차·STOP 소유권 유지. LOCAL_INSPECTION 바이트 이미지를 이전 HTTP 전용 UI로 되돌리지 않음.
- 환경 원격 적용은 v0.3 계약 미지원이므로 명확한 미연동/비활성으로 남기고 PC 참고값과 구분. 품질 API와 ZIP 내부 모델/정책 대응은 후속이며 가짜집계 없음.
- Debug/Release·172새절차·86UI·기존회귀·새 전용DB/API/Flask 검증 통과. [전체 검증 범위](UI_MCU_INTEGRATION_20261023.md#6-실행한-검증). 운영 데이터·실제 COM/카메라/모터/서보/업로드 미실행.
- [사용 설명서](MFC_쉬운_사용설명서_20261023.md): 연결/준비/1개 투입/다음검사/복구/상세명령/저장조회/문제확인. 화면 예시는 소프트웨어 preview이며 실제생산 사진 아님.
- S2·서보3·ESTOP·라벨+SIDE HOLD 미해결 이력 유지. 보고서 초안만 작성, 팀원 메시지/커밋/푸시/PR/병합 없음.

## 2026-10-23 00:01 KST — 최신 팀원 PC 후보 결합·장비 없는 검증 완료

새 후보에 기존 실제636파일을 보존하고 API44/Flask53항목을 반영했다. MFC/YOLO 원격 기준은 같아 기존 통합 소스를 유지했다. 제품 코드의 충돌 결합/알고리즘/펌웨어 변경 없이 결과 Mapper/DEMO 책임 분리를 포함한 최신 소스를 적용했다. 시험 사진2장·시험 실행부2개·최신 실제 HTTP/SQL/PNG 공동 시험1개만 연결 보완했다. 파일 전체/전후 해시·초기 실패/해결·최종 로그는 [최신 보고](LATEST_TEAM_INTEGRATION_20261022.md)와 관련 JSON 명세에 있다.

Debug/Release·일반MFC·API, Serial/STOP/준비/CameraFresh/STATUS/작업/조회·혼합4회차·v0.3 host13·API MySQL192·Flask238/JS23·실제 로컬 공동49+최신43 검사 통과. 포함 관계가 있어 합산하지 않는다. 기존 원본636파일/Git 상태와 고정모델/DB 스키마를 보존했으며 실제 COM/구동/업로드·운영 데이터·Pi·Git 게시 없음. ESTOP ZIP 정책 차이와 서보3/S2 실물 문제·MFC 품질 서버 동기화 미완성은 후속으로 구분했다.

## 2026-10-22 23:14 KST — 라벨 불량 DB7 저장 / 서보3 실제 미동작·배출 실패

후속 사용자 확인: 중앙 통과 위치 그대로이며 소리·진동 없음. 현재 통합 dispatch/MFC에서 보조 원본 g1 단독 제어는 미노출이라 기존 통합본에서 사용할 수 있는 진단 명령으로 제시하지 않았다. 사용자에게 벨트 정지/모터 전원 분리 상태의 서보3 공급 전압 측정을 요청했으며 결과는 대기다. 코드/장비 변경 없이 기록만 보완했다.

사용자 실물 실패 보고를 신규 회차로 기록했다. 완료 전송물의 TOP 라벨 DEFECT/LEFT·RIGHT PASS·작업3·DB7 SAVED를 확인했다. LABEL->LEFT/60도는 코드상 필요한 동작이고, PIN->END/5도와 다르다. auxPrepare/serviceGuide의 준비 판정은 소프트웨어 명령/정착 시간이며 실제 축 위치 피드백이 없다는 한계를 확인했다. 현재 가이드 위치·소리/진동에 대한 사용자 관측 대기다. 제품 코드·설정·COM/장비 조작·빌드/업로드·Git 게시 변경 없이 진행 문서4개와 읽기 전용 관측 기록만 갱신했다.

## 2026-10-22 23:10 KST — 렌즈·핀 불량 배출 확인 / 사용자 직접 조작으로 인계

렌즈 불량은 사용자 RIGHT 상자 수거 확인과 DB 회차4 SAVED/DB LENS_MISSING을 확인했다. 이후 사용자가 MFC 전 조작·제품 투입을 직접 수행하고 AI는 읽기 전용 결과 확인만 맡도록 요청했다. 최근 핀 누락 두 건은 영수증상 DB 회차5·6/DEFECT, TOP PASS·LEFT 핀3/6 누락 판정·RIGHT PASS다. 서보3 미동작 최초 보고는 사용자가 오인이라고 정정하고 제대로 배출됐음을 확인해 최신 핀 불량 끝단 배출 성공으로 기록한다. 소스의 PIN->END/중앙5도/역회전과 일치하는 경로이며 이전 각도·실제 축 움직임을 계측하지는 않았다.

이번에는 기존 MFC 텍스트를 읽기만 했고 COM/버튼/구동/업로드·코드/설정/Git 변경 없음. 기록 파일은 PROJECT_STATUS.md, HANDOFF.md, 이 변경 이력, FINAL03_PRODUCT_INTEGRATION_20261022.md다. 렌즈·핀 이미지 상세 대조와 라벨/복수/HOLD 실물 검증, 기존 MCP 정상 배출 ms 보정은 별도 남은 항목이다.

## 2026-10-22 22:35 KST — STEP6 MCP 자동 저장·3이미지 조회 성공 / 실제 배출 보정 보류

새 MCP TOP 요청2/좌우 요청3이 모두 PASS, 검사ID 0468abda2ced4ffca67b08a7789a05a5·전송ID 0977bb51769d485c86fc7c4adf53adac으로 실제 MFC 자동 저장 SAVED/DB 회차3 성공. API의 작업3/VISION_PC·원래 검사ID·채널3행, Flask 동일 회차, MFC DB 회차3·정상·3장 수신/디코딩을 확인했다. TOP/LEFT/RIGHT PNG의 API·Flask6응답 모두 원본 바이트/해시와 일치. 카메라 DB2 복구와 합쳐 승인된 새 검사2건 저장·조회 성공, outbox pending0건이다.

사용자는 이번 MCP 실제 배출이 아슬아슬하게 실패했고 ms 보정을 뒤로 미루도록 지시했다. 정상 수거 성공으로 기록하지 않으며 타이밍/서보/MCU 값을 변경하지 않았다. DB PASS는 품질 판정이고 물리 수거 실패는 로컬 실제 관측으로 별도 보존한다. 마지막22:31 MFC STOPPED·모터 정지 출력·START 비활성 이후 추가 복구/구동 없음. 제품/시험23파일 해시 불변·새 빌드/펌웨어/모델/API/DB 스키마/Git 변경 없음. 상세와 원본 연결은 실물 보고 MCP 절·two-products-summary.json 참조.

## 2026-10-22 22:28 KST — STEP6 카메라 저장 복구·조회/이미지·명시 복구 완료

사용자 Visual Studio 실행 방식 확인 및 재확인 요청 후 API/DB/current200·작업3 RUNNING 확인. 승인된 원본 카메라 요청의 ID/해시/작업을 검증해 딱1회 재전송,201 SAVED/DB 회차2/PASS 반환 및 UUID 일치 확인. 영수증 보존·outbox 완료 경로 확인 후 API/Flask 회차·작업/품종·원본 UUID·TOP PNG459658바이트/SHA 일치를 검증했다. 실제 MFC DB 회차2/정상·이미지 수신/디코딩 완료 확인. 첫 자동 전송 실패 기록을 성공으로 주입하지 않았다.

다음 준비 시 실제 MCU STOPPED 확인으로 CLEAR 호출은 버튼 송신 전 차단했다. 서버 작업 무효 시 STOP 보호 코드는 있으나 실제 정지 원문이 없어 원인 단정 안 함. 사용자 비움 확인/명시 복구 승인을 받고 기존 MFC BENCH→VERIFYEMPTY→RESUME→CLEAR→LIVE 보고/허용 조건을 순서대로 확인했다. 같은 세션·HOME1/2 유지, 새 HOME/자동 START 없음. 현재 새 MCP 실물 투입 결과 대기. 앱/MCU/모델/API 계약/DB 스키마·Git 변경 없음. 상세 근거는 실물 보고 저장 복구 절과 build/verification의 camera-db2/frozen-retry/store-recovery 로그 참조.

## 2026-10-22 22:14 KST — 서버 실행 명령 오류 확인·경로 확인 중

사용자 스크린샷에서 API 폴더 대신 사용자 홈에서 .cmd를 실행한 CommandNotFoundException과 재입력 변수 앞 역슬래시를 확인했다. 실제 서버 실행 경로를 확인하지 않고 상대경로를 안내했던 점을 정정하고 실행 방식/파일 전체 경로를 요청했다. SSH 명령이 종료된 화면이므로 별도 터널 창 유지·API 창 분리를 안내했다. 독립GET(22:13) API health200/DB health503 확인, 설정 적용/서버 재실행 성공으로 기록하지 않음. 아직 원본 데이터 재전송·제품 재검사·새 코드/장비/Git 변경 없음.

## 2026-10-22 22:10 KST — STEP6 새 카메라 정상 배출 / 실제 업로드503 원인 확인

사용자 START·실물 카메라 투입 후 정상 상자 배출/S1 복귀 보고. 새 근거의 TOP PASS·작업3/CAM_TOP 대응과 MCU WAIT_CLEAR·정지 출력을 확인했다. MFC 실제 저장 표시가 API HTTP503 IMAGE_STORAGE_NOT_CONFIGURED이며 outbox pending에 원본 요청/PNG/작업 바인딩이 남아 있고 저장 영수증은 없다. DB health는 CONNECTED, 최신 DB는 기존 MCP 회차1이다. MCU 회차1과 DB 회차1을 같은 제품으로 해석하지 않는다.

실제 로컬 API 소스의 InspectionImageStorageService.CheckConfiguration은 InspectionImages:RootPath가 비었을 때 해당 오류를 내며 SaveService는 DB 쓰기 전에 이를 호출한다. 서버 코드 수정 대신 기존 설정1개 보완이 최소 대응이다. 사용자 서버 PC 설정 진행 응답 후 기존 API 종료→전용 이미지 폴더/환경변수→기존 실행.cmd 재실행을 안내했고 완료 대기다. SSH 터널/DB/장비는 변경하지 않음.

원본 전송ID/460765바이트 본문 SHA256 16b47da2ba1ebaceebeff712eabbd1833b0249cd9105b7b9a57855046d457413 보존 확인. Git 제외 one-shot 재전송 도구는 동일 ID/해시/작업3 RUNNING 검증·POST최대1회·영수증 ID 대조·안전한 로컬 완료 상태 반영으로 제한했다. 문법 확인만 했으며 아직 실행/재전송하지 않았다. 제품 소스·MCU·판정·Git 변경 없음. [상세](FINAL03_PRODUCT_INTEGRATION_20261022.md).

## 2026-10-22 21:58 KST — STEP6 저장용 HOME·LIVE 실물 준비 완료

사용자 외부 전원 연결·기구 간섭 확인·정상 카메라 준비 응답을 받고 기존 MFC의 HOME1→HOME2→LIVE 버튼만 수행했다. 각 단계 MCU 준비 보고 및21:58 재조회에서 HOME1/2=1/1·준비1·IDLE/LIVE·메인/보조 정지 출력·START 활성·3카메라 수신 확인. 실제 축 위치를 계측한 것은 아니다. START와 제품 투입은5초 감지 기한 때문에 사용자가 수행하도록 안내했으며 현재 결과 대기. 새 검사 파일/outbox·운영 검사 저장은 아직 없다. 제품 소스/펌웨어/설정/Git 추가 변경 없이 관측 기록만 갱신했다.

## 2026-10-22 21:53 KST — STEP6 운영 저장 승인·새 연결 준비

사용자가 같은 작업3의 새 정상 카메라/MCP 각1회차 저장·조회 및 MFC 재실행/연결 준비를 승인함. 사용자 비움/외부 구동 전원 분리 후 기존 MFC CLEAR→IDLE→BENCH 완료. 자동 설정/종료/재실행 복합 요청은 실행 전 도구 검토가 차단(구체 이유 미제공)하여, 로컬 설정만 별도 준비하고 사용자가 MFC를 직접 닫아 새 설정으로 실행했다. 우회 실행·강제 종료 없음.

추가 로컬 전용 파일 integration/pc/config/mfc.final03-store.local.ini: 기존 카메라 설정 유지, ApiEnabled1/ApiMode store·기존 저장 endpoint·별도 build/final03-live-store/outbox. 기존4회차 재전송 없음. 기존 MFC 버튼으로 API 연결/COM4 선택·연결/새 SESSION을 수행해 실제 확인1·준비1·IDLE/BENCH·HOME0/0·작업3/MIXED_AUTO·3카메라 수신을 확인했다. 현재 물리 전원/간섭/카메라 준비 응답 대기이며 새 검사·DB 저장은 아직 없다. 제품 코드·펌웨어/알고리즘·Git 변경 없음. Git 제외 보조 도구의 함수 이름 충돌은 COM 요청 전에 수정했고 앱 코드 오류로 기록하지 않는다.

## 2026-10-22 21:40 KST — 정상 제품 혼합4회차 실제 통합 성공

사용자 장비 준비 승인 후 기존 MFC의 HOME1→HOME2→LIVE와 MCU 준비 보고를 확인했다. 같은 작업3/MIXED_AUTO@qualified-v2·세션에서 사용자 START/단일 제품 투입→실제 AI→Mega 정상 배출을 카메라→MCP→카메라→MCP 순서로4회차 수행했다. 카메라 TOP PASS·MCP TOP/LEFT/RIGHT PASS, 각 정상 상자 배출/S1·S2 복귀 사용자 확인. 각 회차 비움 확인 뒤 CLEAR, 마지막은 WAIT_CLEAR로 유지했다. TEST 명령 없음.

로컬 실제 근거6요청/4검사ID 및 TOP·좌우 이미지 보존. API 업로드 비활성으로 운영 검사 저장 미실행. 기존 API/DB/current 및 Pi Flask 목록/기존 상세200 재확인, 새 저장 성공으로 확대하지 않음. UI의 숨겨진 페이지 잔류값·접수/배출 미확인 표시를 관측 제한으로 기록했다. 소스/시험23파일 해시 불변, 제품 코드/설정/펌웨어 변경·추가 빌드·운영 검사 POST·Git 게시 없음.

변경 문서: docs/FINAL03_PRODUCT_INTEGRATION_20261022.md(신규), PROJECT_STATUS.md, docs/HANDOFF.md, 이 기록. 실제 로그 및 조작 보조는 Git 제외 build/verification에 보존. [상세·다음 저장 시험 범위](FINAL03_PRODUCT_INTEGRATION_20261022.md). 다음 운영 저장은 승인 후 새 회차로 진행하며 기존4회차를 임의 재전송하지 않는다.

## 2026-10-22 18:40 KST — 실제 펌웨어 복원·SESSION 확인 완료 / API 시간 초과

실제 RESUME 거부는 팀원 NC ESTOP 시험 펌웨어와 미연결 버튼 때문이라는 사용자 보고로 확인. 사용자 복원 업로드 지시/USB-only/MFC종료 확인 후 기존 v0.3 39원본 불변 검증→최종 build 경로에 Mega 컴파일→COM4 --verify 업로드 성공. 실물STATUS/LINK_STATUS·v0.3 표식·IDLE/BENCH/출력0/보조준비/라벨SIDE필수 확인, 조회포트 닫고 최신MFC 재실행. 기존 무응답 연결은 사용자 재연결로 회복. 이후 SESSION확인1/준비1/HOME0/0/3카메라수신/START차단을 직접읽기6회 확인.

작업·레시피 조회창의 현재 작업3는 만료 표시. 독립운영 API GET8초·TCP2초/health3초 시간 초과로 최신작업 유효화 미완료 확인. 원격 원인 미확정, 기한/가짜작업으로 우회 안 함. 코드/설정·팀원 원본·Git 변경 없음. HOME/LIVE/START·물리 검사/배출·운영 검사 저장 없음. [상세 J~K절](FINAL03_STEP12_LIVE_20261022.md), 로컬 final-summary.json/부팅·UI·네트워크 로그에 실제 근거 보존.

## 2026-10-22 18:21 KST — 실제 화면 확인·비구동 복구 승인

사용자 화면에서 BENCH·STOPPED/준비정보1/SESSION 확인0·HOME0/0·비움 확인 활성 확인. 메인/보조 정지 출력, RIGHT 영상 미연결은 현재 관측이다. 실제 정지 경위 미확정. v0.3 복구 소스 대조 후 별도 승인받아 비움 확인→복구 승인→회차 정리→IDLE→SESSION 조작을 안내했으며 결과 대기다. 코드·설정/펌웨어·새 구동·운영 검사 저장·Git 변경 없음. [보고 I절](FINAL03_STEP12_LIVE_20261022.md).

## 2026-10-22 18:16 KST — 실제 STOPPED 차단 조건 확인

사용자 현재 MCU STOPPED·SESSION 확인0 보고. MegaPreparationBlockedReason의 IDLE 요구로 세션 등록 차단 조건 하나를 확인했다. MODE/준비/보조/정지 원인 전문 미확인, 코드/사용자 조작을 원인으로 단정 안 함. 현재 전체 화면을 받아 최소 복구 계획을 정할 예정. 복구/리셋/소스·설정/구동/검사 업로드/Git 변경 없음. [보고 H절](FINAL03_STEP12_LIVE_20261022.md).

## 2026-10-22 18:14 KST — 실제 MFC 세션 버튼 차단 조사

사용자 상태 수신 후 SESSION 버튼 비활성 보고. 실제 STATE/MODE/준비값 전문 요청, 원인 미확정. 혼합 직전 보존본과 세션 허용·STATUS 해석/조립 함수 및 CCommandManager/CSerialManager/CConfigDlg를 비교해 동일함을 확인했다. 전체 통합 정상으로 확대하지 않는다. 아직 코드/설정 수정·장비 복구·HOME/START·검사 저장 없음. [상세 G절](FINAL03_STEP12_LIVE_20261022.md).

## 2026-10-22 18:10 KST — 승인 운영 전환·최신 MFC 실행

사용자 승인 후 POST2/finish200→current404→POSTstart201을 수행했다. 새 작업3 MIXED_AUTO@qualified-v2 RUNNING을 current/GET3로 확인했다. GET2 COMPLETED, 기존 최신 검사 전후 동일. 검사 제출·하드웨어 명령 없음. 기존 live INI/ApiEnabled0으로 최신 Release MFC PID26716 실행/창 응답 확인. 사용자 비구동 상태/COM4·SESSION 승인을 받았고, 현재 네이티브 MFC 화면 조작·실제 수신 결과 대기다. 제품 소스/설정·원본·펌웨어·Git 변경 없이 문서/로컬 관측 기록만 갱신했다. [상세 F절](FINAL03_STEP12_LIVE_20261022.md).

## 2026-10-22 18:06 KST — 최종 실물 통합 STEP 1~2 준비·운영 GET

- 사용자 요청은 실제 STEP 1 운영 혼합 작업 준비와 STEP 2 비구동 통신. 기존 개별 시험 반복 금지, 운영 POST/COM은 각각 명시 승인 필요.
- 처음 health200/current·작업2·DB health503. 사용자 SSH 재연결 후 health·DB health·current·작업2·기존 최신 검사 모두200 확인. current=ID2 CAM_TOP@qualified-v2 RUNNING, 검사 회차1 이미지URL은 null. 저장/이미지 전체 검증으로 확대하지 않음.
- WorkOrders 실제 Controller/DTO/Service/Repository로 finish/start 계획을 구성. finish는 상태/종료시각만 갱신, start는 생성+RUNNING 하나의 요청. 승인 전 POST 없음. 초안/GET 원문은 build/verification/final03-step12-*.json.
- 혼합 소스/시험23파일 해시 및 최신 Release/기존 live INI 확인, ApiEnabled0은 WorkOrders 조회와 독립임을 소스로 확인. COM4는 장치 메타데이터 조회만 수행. 현재 사용자 장비 상태/COM 승인 전.
- 제품 소스·설정·빌드·펌웨어·모델/알고리즘·운영 데이터·원본·Git은 변경하지 않음. 이번 변경 파일은 이 기록·STATUS·HANDOFF와 docs/FINAL03_STEP12_LIVE_20261022.md뿐이다. 상세 실제/미실행 및 다음 조건은 새 보고서 참조.

## 2026-10-22 — 혼합 자동 인식 복구

- 사용자 승인 범위: 최종 작업 영역의 MFC·PC 연결부 수정/기본 설정/장비 없는 검증. 상세 원인·파일/함수·전후 동작은 [복구 보고](MIXED_AUTO_RESTORE_20261022.md), 전체 변경·SHA는 [출처 목록](MIXED_AUTO_SOURCES_20261022.json) 참조.
- 제품13파일: CDataManager·COperatorManagement·CJobRecipeDlg·CVisionIntegration 각 h/cpp, CurrentInspection.h, ManufacturingHMI.rc, IntegrationPipeline h/cpp, work_recipes.ini. 기존 화면 구조를 유지하고 작업 범위 기본값/인식 후 레시피 선택/잘못된 저장 차단/근거 보존을 연결했다.
- 작업 범위가 실제 품종을 덮어쓰거나 정상 다른 품종을 INSPECT_ERROR로 만드는 제약을 제거했다. 부모 작업 토큰과 실제 적용 레시피를 분리하며 TOP/SIDE 회차 고정과 STOP 우선·늦은 결과 폐기를 유지했다.
- DEFECT+HOLD 원본은 기존 UI 최종 판정 보류와 같이 저장도 보류한다. 원본 SIDE_RESULT와 MCU 배출 정책은 바꾸지 않았다. 최종 판정 정책을 임의 확정해 저장하는 것을 방지했다.
- 최종 Debug/Release·혼합87(실제 로컬 저장 포함92)·실제 v0.3 host13·기존 운전113/작업46(로컬87)/STATUS401/카메라44/PC각43/MFC111/UI41/Mock HTTP11 및 로컬 저장49검증 통과. 항목은 중첩되며 합산하지 않는다.
- 새 실제 COM/카메라·제품 투입/구동·업로드·운영 API/DB 변경·Pi 배포·Git 게시는 하지 않았다. 기존 개별 시험 이력은 유지한다. 원본 영역/소스 보존은 해시 검증 기록으로 확인한다.
- 남은 단계: 별도 승인 운영 작업 전환과 실제 혼합 공정. 운영 CAM 작업2에 MCP 저장 금지. 팀원에게는 아래 초안 검토 항목만 정리하며 메시지를 보내지 않는다.

## FINAL-03 카메라 작업·장비 준비 사용자 확인 — 2026-10-22 15:23 KST

- 사용자 ‘다 정상이고 운전시작 버튼 활성화 됐음’ 보고. 직전 묶음(API/카메라 레시피·작업 등록/전원·HOME1·2/LIVE 준비)의 정상 완료와 START 활성화를 사용자 실물 확인으로 기록. 준비 필드 전문/개별 동작 시각은 미제공.
- 읽기 전용 WorkOrders current 재조회200: ID2 / FINAL03_CAM_01 / CAM_TOP@qualified-v2 / RUNNING / ended_at=null. 첫3초 조회는 시간 초과였으나 이후 재조회 성공. 담당 MFC의 작업 조회/준비 활성 근거와 도구의 일시 지연을 구분함. 별도 POST 없음.
- 다음 F03-02: 사용자 직접 운전 시작→정상 카메라 모듈1개 즉시 투입→TOP 감지/670ms 보정 정지→새 프레임 실제 YOLO→TOP_RESULT→Mega 접수→S1 배출/복귀→WAIT_CLEAR 확인을 한 묶음으로 안내. START 후 TOP 감지 제한 기본5초를 설명. 성공 결과는 아직 받지 않음.
- 다음 제품/회차 정리는 첫 결과 확인 전 진행하지 않음. TEST 판정 입력/시리얼 모니터 동시 점유 없음. 도구에서 COM/구동·소스/설정·펌웨어·Git 변경 안 함. 검사 저장 ApiEnabled0 유지로 운영 검사 저장 미실행.

## FINAL-03 STEP 1 준비 표시 실물 확인 완료 — 2026-10-22 15:09 KST

- 새 MFC 실행/COM·세션 등록 후 준비정보·버튼 안정 확인 요청에 사용자 ‘이상 무’ 응답. 이번 분할 수신 보완 후 깜빡임 문제 없음을 사용자 실물 확인으로 기록. 정확한 관측 시간·RX 주기·값 전문은 미제공.
- HOME/LIVE/START·제품 AI 자동 배출 완료로 확대하지 않음. 이미 끝낸 Arduino/카메라/센서/STOP 개별 시험 반복 안 함.
- 읽기 전용 API 재조회: health200/RUNNING, current404/NO_RUNNING_WORK_ORDER. 서버는 응답하나 활성 작업 없음. 운영 작업 생성/시작/종료·검사 저장 POST 없음.
- 다음은 최종 MFC의 실제 API 연결/작업·레시피 목록 확인. 이후 정상 카메라 모듈용 실제 작업→명시 HOME/LIVE/START→실제 TOP AI 판정/S1 배출을 단계별 승인으로 진행. 작업 생성은 서버 DB 쓰기이므로 해당 단계의 별도 승인 필요. 현재 구동부 전원은 직전 분리 확인 이후 변경 보고 없음.
- 이번에는 관측/진행 문서만 갱신. 소스/설정/빌드/펌웨어/장비 조작/Git 게시 없음. [상세15절](FINAL03_REPORT_20261022.md).

## FINAL-03 STEP 1 STATUS 분할 수신 최소 보완 — 2026-10-22 15:04 KST

- 승인: 사용자 ‘승인 — MFC 종료 후 최소 보완·검증’, 이후 ‘MFC 종료 완료’. 프로세스 종료 확인 후 빌드함.
- 제품 변경2파일: CDataManager.h 내부 보고 조립 구조/헬퍼, CDataManager.cpp ApplyMegaMessage·신규 ApplyPreparationReport/InvalidateMegaPreparation·Reset/ExpectSession/STOP/Expire 연결. UI/CommandManager/SerialManager와 MCU·알고리즘·API 계약 변경 없음.
- 같은 세션·상태·값의 유효 보고는 수신 중 유지하고 필수511필드/같은 보고 AUX/끝줄을 충족한 준비 필드만 원자 반영함. 부분 수신으로 시각 갱신하지 않음. 실제 변화·오류·만료·STOP/재부팅/단절에서 무효화함.
- 시험 변경3파일: 기존 ControlFixture가 이번 끝줄 실제 수신을 기다리도록 보완, final03_status_check.cpp/run_final03_status_checks.cmd 추가. 신규401·기존 운전113/작업46/카메라44/PC43·MFC111·UI41 실패0, 통합 Debug/Release 성공.
- 실제 COM/카메라 개방·구동·운영 DB 쓰기 없음. 수정 전 실제 세션 접수와 수정 후 모의 결과를 구분. 실물 깜빡임 해소는 사용자 관측 대기. [파일별 이유·동작 전후](FINAL03_STATUS_REVIEW_DRAFT.md), [상세14절](FINAL03_REPORT_20261022.md), [출처/해시](FINAL03_STATUS_SOURCES.json).
- 원본 담당 영역/Arduino v0.3·모델·로컬 미커밋 통합 보존. stage/commit/push/PR/병합 없음.

## FINAL-03 STEP 1 실제 SESSION 확인·준비정보 분할 재현 — 2026-10-22 14:44 KST

- 사용자 SESSION 확인1/HOME0·0, 준비정보/버튼 간헐 깜빡임 보고. 실제 SESSION 접수 표시 확인, HOME/LIVE/START 중단 유지.
- 장비 없는 진단으로 같은 세션의 STATUS 헤더/본문 분할 시 준비·HOME 버튼1→0→1 재현. build/final03-readiness-repro/result.log. 약4초 실물 주기/추가 원인은 미계측.
- 제품 소스 미수정. CDataManager.h/.cpp 조립 버퍼/원자 반영+기존 만료/변경/STOP 차단 유지의 최소 수정안을 보고하고 승인 대기. [근거·검증 계획](FINAL03_REPORT_20261022.md#13-step-1-실제-세션-접수준비정보-깜빡임-조사--1444-kst). 실제 추가 COM/구동·펌웨어·운영 쓰기·Git 게시 없음.

## FINAL-03 STEP 0-1 USB 분리 감지·기본 검증 종료 — 2026-10-22 14:28 KST

- 실제 MFC3대 역할/프레임 증가/수신 중·시작 비활성에 더해 사용자가3대 각각 USB 분리 시 미연결 전환 확인. 재연결 후 자동 수신 복구는 되지 않음. 소스의 read 실패 후 worker 종료/재개방 없음과 일치.
- 사용자 지시로 자동 재연결 보완을 보류하고 MFC 재실행으로 운영. 이번 재시작 복구 성공·정확한2초 만료 수치는 미확인. 기존 모의44/113과 구분. [최종 시험 결과](FINAL03_REPORT_20261022.md#11-step-0-1-결과와-재연결-보완-보류--1428-kst).
- 제품 소스/빌드·COM/구동·운영 POST/DB·Git 변경 없음. 문서와 Git 제외 로컬 INI만 기록. STEP 1로 자동 진행하지 않음.

## FINAL-03 STEP 0-1 실제 카메라3대 수신·시작 제한 확인 — 2026-10-22 14:25 KST

- 사용자 수동 실행 후 최종 Release PID/경로 확인. TOP0·LEFT1·RIGHT2 역할/실시간 움직임/프레임 증가 사용자 확인,3대 수신 중과 Arduino/API 미연결·시작 비활성 화면 확인. 실제 CameraFresh UI 경로 확인이며 모의 자료가 아님.
- 서버 current14:24 GET404, 운영 POST 없음. 수신 중단/정확한 만료/복구는 결과 대기, STOP/FAULT 실물 시험 없음. 소스/빌드/구동/COM·Git 변경 없음. [근거·한계](FINAL03_REPORT_20261022.md#10-step-0-1-실제-카메라-수신역할-및-시작-제한--1425-kst).

## FINAL-03 STEP 0-1 실제 카메라 시험 실행 준비 — 2026-10-22 14:19 KST

- 최신 Release/소스 경로와 장치/프로세스 확인, 실제 카메라만 허용하는 사용자 범위 확인. 새 Git 제외 로컬 INI 준비, 후보0/1/2·실제영상 역할 확인 대기·ApiEnabled0. 제품 소스 추가 수정/재빌드 없음.
- MFC 자동 실행을 포함한 도구 명령은 blocked by policy로 실행 전 거부됨. 구체 사유 미제공, MFC/카메라 개방 미실행. 우회하지 않고 사용자 직접 실행을 안내한다.
- 실제 수신/CameraFresh/만료/역할·START 차단은 관측 전. 모의 성공과 구분. [현재 보고 9절](FINAL03_REPORT_20261022.md).

## FINAL-03 최소 카메라 준비 상태 연결 — 2026-10-22 14:05 KST

- 승인: 사용자 ‘다시 확인하고 최소 보완 방향으로 진행’. CameraFrames h/cpp의 읽기 전용 latest+촬영 시각, IntegrationPipeline h/cpp의 같은 촬영기 preview/최신3역할 전달, CVisionIntegration h/cpp의 UI 상태 반영을 추가. 기존 fresh/검사 알고리즘/소유·명령·저장·START 제한 유지.
- 새 시험2파일: final03_camera_check.cpp / run_final03_camera_checks.cmd. 전달44·기존 운전113·작업46·PC43/구성·MFC111·숨김UI41/실패0, 통합 Debug/Release 빌드 성공. 실제 촬영 성공으로 표현하지 않음.
- 실제 서버 읽기 재조회: health/DB health200, current404 NO_RUNNING_WORK_ORDER. 운영 작업/검사 POST 안 함. live 설정 적용·실제 카메라/COM·구동은 다음 사용자 승인 대상.
- 소스6개 전후·보존/시험 근거: [보고 8절](FINAL03_REPORT_20261022.md), [파일 해시](FINAL03_SOURCES.json). Git 게시 없음.

## FINAL-03 STEP 0 환경·소스 확인 — 2026-10-22 13:52 KST

- 최종 Release/FINAL-02.5 출처47항목·설정·v0.3 계약을 읽기 전용 대조. COM4·카메라3대 Windows 열거, Mega는 사용자 사용 가능 확인. 실제 COM/카메라 개방·구동·업로드·API POST/Git 변경 없음.
- 문서의 실제 API health/DB health/current는 응답 시간 초과, 로컬5021 예시는 연결 거부. 현재 유효 작업 ID/토큰은 확인 불가. 임의 ID로 우회하지 않음.
- 코드 연결 누락 발견: StartBlockedReason은 실제 CameraFresh를 요구하지만 기존 CameraFrames → MFC CameraFrameInbox/상태 공급 연결이 없음. 모의 시험의 명시 Mock 프레임과 실제 수집 연결을 구분. 코드 수정 없이 최소 연결 수정안을 보고하고 사용자 확인 대기.
- 별도 live INI/환경변수 적용 전. 외부 전원·잔류 제품·현재 전원 분리 수단·MCU 실제 상태도 미확인. STEP 1~3은 미실행. 기존 Arduino/카메라 개별 시험을 반복하지 않음.
- 이번 기록 파일: FINAL03_REPORT_20261022.md, 이 문서, PROJECT_STATUS.md. [STEP 0 근거·준비 조건·남은 문제](FINAL03_REPORT_20261022.md).

## FINAL-02.5 실제 작업·레시피 연결 완료 — 2026-10-22 12:36 KST

- 실제 완료: 기존 MFC 작업 시작/종료·조회 → 기존 WorkOrders HTTP 연결, 실제 서버 작업 ID/상태, 승인된 로컬 품종·레시피 대응, START 제한, TOP/SIDE 회차별 ID 고정·저장/영수증/로컬 추적.
- 유지: FINAL-01 서버/저장·특정 회차 조회, FINAL-02 단일 Serial/MCU FSM·SESSION/HOME/LIVE/START/PING/STOP/복구, YOLO/OpenCV·카메라/알람 기능.
- 검증: MFC Debug/Release x64·일반 Release·API Release 빌드 성공. 새 작업 단위46/실제 로컬 API·DB87(단위포함), 오류 Mock HTTP11, 실제 숨김 작업 UI10, 기존 MFC111·UI41·PC43/구성·운전113, 저장 옵션PC48/MFC123·Flask/이미지23·신규 교차 조회5/로컬 추적3 통과. 포함 관계 합산 금지.
- 미실행: 실제 Mega/COM·실카메라·컨베이어/서보·펌웨어 업로드·운영 API/MySQL/Pi 쓰기·Git stage/commit/push/PR/병합. Mega는 다른 사람이 사용 중.
- 남은 계약 범위: 서버 recipe catalog/품종 필드·목표/완료 수량·취소 API는 없음. 승인된 로컬 ID@version 대응을 사용하고 없는 기능을 완료로 기록하지 않음.
- 다음: 사용자 검토 후 장비 사용 가능/별도 지시 시 FINAL-03 실제 제품 통합 검증. 기존 Arduino·카메라 개별 시험 반복 안 함. FINAL-01~05 로컬 미커밋 통합 유지.

기존 담당자 파일/함수의 수정 전후·이유·영향·검토 요청은 [FINAL025_REVIEW_DRAFT.md](FINAL025_REVIEW_DRAFT.md), 기존 API 계약·고정 ID/오류·실제/모의 검증 구분은 [FINAL025_REPORT_20261022.md](FINAL025_REPORT_20261022.md), 전체 파일/해시는 [FINAL025_SOURCES.json](FINAL025_SOURCES.json)에 기록했다. 원본 및 기존 FINAL-01/02 보고/증거는 보존한다.

## FINAL-02 실제 운전 명령 소프트웨어 연결 완료 — 2026-10-22 11:07 KST

사용자 승인 범위에서 최신 MFC4758be3/FINAL-01 결합본에 Mega v0.3 SESSION·HOME1/2·MODE·START·PING·STOP·VERIFYEMPTY/RESUME/CLEAR를 연결했다. 기존 클래스/화면을 재사용하고 MCU 공정 FSM은 보존했다. 변경 파일·함수 전체와 전후 영향은 [FINAL02_CHANGE_INDEX.md](FINAL02_CHANGE_INDEX.md), wire 근거/조건은 [FINAL02_PROTOCOL_V03.md](FINAL02_PROTOCOL_V03.md), 양승희 검토용은 [아직 미발송 초안](FINAL02_REVIEW_DRAFT.md)이다.

STOP 우선·대기/늦은 검사 결과 폐기·재연결/재부팅 준비 무효화·명시 CLEAR에 의한 송신 잠금 해제와 LIVE 기한을 구현했다. 부분 STATUS로 준비 완료가 잘못 판정될 수 있는 경우를 수정한 뒤 새 운전113·기존 메모리111·PC43/구성·UI41 검증을 다시 통과했다. 통합 Debug/Release·일반 Release·API Release 빌드 성공. 독립 MySQL/API 저장 옵션PC48/MFC121·Flask/이미지23 통과, 전용 프로세스/포트 종료 확인. 시험 포함 관계는 합산하지 않는다.

실제 작업/레시피 API 바인딩은 기존 미완료로 남고 START 제한을 유지했다. 모의 운영 입력과 실물 준비를 구분한다. Mega는 다른 사람이 사용 중이며 COM4 포함 실제 포트·카메라·구동·업로드·운영 저장·Pi·Git 게시는 하지 않았다. 원본5개 영역2219파일·v0.3 39파일과 승인 외 소스 보존 대조 통과. [최종 보고](FINAL02_REPORT_20261022.md) 참조. FINAL-03 자동 진행 없이 지시 대기.

아래는 이전 단계 이력이다.

## FINAL-01 실제 결합·장비 없는 검증 완료 — 2026-10-22

사용자 승인으로 최신 MFC4758be3에서 별도 codex/final-integration worktree를 구성했다. 기존 전체 PC의 서버/API·Flask·DB·저장 시험 소스159개를 실제 파일/해시로 반영했다. 최신 MFC·비전·Serial·Arduino 알고리즘은 보존했다.

기존 코드 변경은 CInspectionReader.h/.cpp의 특정 DB 회차 조회 오버로드·응답 ID 검증, mfc_pipeline_checks.cpp의 추가 조회/이미지 회귀다. UI 최신 조회는 유지했다. 새로운 조회 HTTP 경계 시험과 원본 보존 도구, 출처/검토 초안을 추가하고 PC README 실행 표기를 바로잡았다. 저장 시험 도구의 Windows 전용 DB 하위 프로세스 종료 확인을 보완하고 재실행23개 및 포트/소유 프로세스 종료를 확인했다.

통합 Debug/Release·일반 Release 빌드, PC43/구성·메모리111·숨김UI37·조회81·API HTTP96/업로드32·Service18·변환19·전용 MySQL53·저장옵션PC48/MFC121·저장/Flask23·Flask65 검증을 이번 영역에서 실행했다. 포함된 시험은 합산하지 않는다. 상세 파일·함수·한계·최초 인자 누락 후 재실행 기록은 [FINAL01_REPORT_20261022.md](FINAL01_REPORT_20261022.md), 전체 출처는 [FINAL01_SOURCES.json](FINAL01_SOURCES.json)이다.

실제 COM·촬영·구동·펌웨어·운영 저장·Pi 배포·Git 게시는 하지 않았다. FINAL-02를 자동 시작하지 않는다. FINAL-01~05 로컬 미커밋 통합은 사용자의 확정 Git 방식이다. 담당자 전달은 초안만 작성했고 보류했다. 아래는 이전 단계 이력이다.

# 통합 변경 기록

## MFC·PC 현재 회차 연결 수정 — 2026-10-22

양승희 최신417589f의 화면·작업/알람 관리와 기존 PC 비전·모의 Serial 연결을 결합했다. PC 모드에서 검사 소유권과 currentInspection을 통일해 실제 PASS/검사 ID/사진 표시, UNKNOWN/HOLD와 실행 오류 구분을 수정했다. 기본 MFC 기능과 STOP/회차 제한을 유지하고 통합은 명시 설정으로만 활성화한다. 현재 공유 대상은 feature/mfc이며 main 병합과 실제 장비/운영 서버 검증은 수행하지 않았다.

[기존 파일별 변경과 시험 결과](MFC_INTEGRATION_FIX_20261022.md)

최종 검증: 통합 Debug/Release와 통합 비활성 Release 빌드 통과(경고0·오류0). PC 회귀 Debug/Release 각각43개, 메모리 MFC 연결111개(기반94개 포함), 숨김 MFC 호환성37개를 통과했다. 기존 담당자의 별도 검증 수와 합산하지 않는다.

검증은 장비 없는 빌드/모의 시험이며 실제 COM·카메라·서버/API·DB·Pi·모터/서보·업로드는 미실행이다. 아래 과거의 미연결/미공유 기록은 작성 시점의 이력이며 이번 수정 범위는 위 보고를 따른다.

## INT-01 feature/mfc 공유·양승희 작업 인계 — 2026-10-21 10:54 KST

- 최신 사용자 승인: 기존 INT-01 MFC 관련 변경을 양승희의 feature/mfc에 commit·push하고 담당 작업 안내를 Markdown으로 제공한다. main·다른 feature·별도 비전 시험620줄은 포함하지 않는다.
- 게시 대상 기준은 main5095e91 + 기존 승인/검증된 INT-01 코드다. 이번 공유 준비에서는 실행 코드를 추가 수정하지 않았다. 기존 MFC14파일·신규 프로토콜2파일·신규 모의 시험1파일과 문서6파일, 총23파일을 전달 대상으로 구성한다.
- C++/헤더/시험15개와 빌드 설정2개가 검증 완료 시점과 같은지 SHA-256으로 대조했다. 기존 Debug/Release·통신94개(API7포함)·화면/조회74 assertion·기존 MCU96그룹 결과를 인용하며 새 검증 실행으로 집계하지 않는다.
- 원래 팀 작업 폴더 미커밋23파일/620줄은 별도 해시 대조로 그대로임을 확인했다. 기존 Arduino/vision/sorting/server 소스를 수정하지 않는다. 이 인계 버전에서 실제 구동/펌웨어 업로드·main 병합은 수행하지 않는다.

### 이번 문서 변경 내역

| 파일 | 변경 이유·내용 |
| --- | --- |
| docs/양승희_MFC_작업요청_20261021.md — 신규 | 기존 수정16파일과 시험1파일, 확인된 실물/모의 결과, 검토·본인 PC 시험·오류 보완·담당 기능 개발 및 보고 방법을 한 문서로 인계 |
| mfc/README.md | 현재 INT-01 인계 진입점 추가. ZIP 당시 Serial 미구현/실물 미시험과 최신 전달본 구분 |
| tests/integration/README.md | 사용자 실제 USB 시험과 기존 메모리 모의 검증 범위 구분 |
| PROJECT_STATUS.md | 이번 승인 범위·main 통합 전 상태·검증/실물 결과·다음 담당 작업 기록 |
| docs/HANDOFF.md | feature/mfc 인계 문서 읽기 순서와 최신 승인 경계 기록 |
| docs/INTEGRATION_CHANGELOG.md | 이번 문서 변경 및 코드 검증 완료본 동일 여부, 공유 범위 기록 |

### 양승희 인계 시 현재 처리 방침

사용자는 재연결 이슈를 이 단계에서 더 추적하기보다 다음 개발로 진행하기로 했다. 초기 상태 미수신/STOP 기한 초과와 COM4 재선택 후 최종 반복 정상은 아래 실물 기록으로 보존하며 원인 해결을 주장하지 않는다. 모터/서보·AI·전체AUTO·실물 STOP 경합은 미검증이다. 화면 첨부 원본과 임시 빌드/검증 산출물은 로컬에만 있고 이 공유에 포함하지 않는다.

이 문서와 함께 제공되는 커밋은 feature/mfc용이며 main 병합 완료를 뜻하지 않는다. 푸시 실제 성공 여부는 원격 커밋 대조 및 팀장 완료 보고로 확인한다. 아래 ‘커밋/푸시 금지·미커밋’은 각 이전 승인 당시 기록으로 보존한다.

## INT-01 실제 USB 시험 결과 — 최종 갱신 2026-10-21 10:32 KST

사용자가 USB-00~09 비구동 시험 시작을 요청했다. 장비와 MFC 조작은 사용자가 직접 수행하며, 각 단계의 관측 결과를 받은 뒤 다음 단계로 진행한다. 소스 수정·펌웨어 업로드·커밋·푸시·PR·병합은 하지 않는다.

- 시험 직전 읽기 전용 OS 조회: **Arduino Mega 2560(COM4), 상태 OK**. COM1도 별도로 표시됨. 실제 포트를 열거나 MCU를 리셋한 결과가 아니다.
- USB-00: **준비 확인 통과 — 사용자 보고, 09:59 KST**. “외부 전원 분리했고 시리얼 모니터 닫음”을 확인받았다. 직전 읽기 전용 목록에서 Mega COM4가 식별됐다. 센서 입력의 실제 동작은 USB-04/05에서 별도 확인한다.
- USB-01: **통과 — 사용자 보고, 10:01 KST**. MFC가 정상적으로 열리고 「미연결」「설비 상태 확인 불가」가 표시됨. 연결 버튼을 누르기 전 초기 화면 관측이다.
- USB-02: **통과 — 사용자 제공 화면, 10:06 KST**. COM4/115200에서 연결 버튼이 비활성화되고 연결 해제가 활성화됨. 「연결 · 최신 Arduino 상태 수신」 표시 확인. 사용자가 직접 연결했으며 에이전트는 포트를 열지 않았다.
- USB-03: **통과 — USB-02 결과 화면에서 함께 관측, 10:06 KST**. 최신 Arduino 상태 수신과 `SESSION=BENCH_LOCAL PASSAGE=0 REQUEST=0 · 수신만 / AI 미실행` 표시를 확인했다. 검사·구동 완료가 아니라 현재 통신/상태 수신 확인이다. 근거: 사용자 첨부 codex-clipboard-f2023831-9600-44e4-80f0-da84ec94b640.png.
- USB-04: **통과 — 사용자 보고, 10:11 KST**. TOP 센서 표시 확인 안내 후 사용자가 「두 센서 모두 잘 됨」이라고 보고했다. 상세 입력 파형·센서 반복성 계측은 수행하지 않았다.
- USB-05: **통과 — 같은 사용자 보고, 10:11 KST**. 사용자가 SIDE를 포함한 두 센서 동작이 정상이라고 확인했다. 실제 화면 센서 반영 확인이며 위치 정확도/반복성 검증은 아니다.
- USB-06: **통과 — 사용자 첨부 화면, 10:14 KST**. 「마지막 STOP 기록 · HALT 보고 수신」「OS 송신 완료 기록 · 개별 ACK 없음」「현재 MCU 보고: STOPPED · 물리 정지 미확인」을 확인했다. 비구동 상태에서 실제 STOP 송신 및 HALT/STOPPED 보고 확인이며 물리 정지 성능·독립 ACK·응답 대기 중 경합을 입증한 것은 아니다. 근거: 사용자 첨부 codex-clipboard-6e7b3974-2948-40c6-8aa3-013cae069f49.png.
- USB-07: **통과 — 사용자 보고, 10:16 KST**. 5초 이상 버튼 조작 없이 기다린 뒤 「마지막 STOP 기록 · HALT 보고 수신」「현재 MCU 보고: STOPPED」가 그대로인지 질문했고 사용자가 「그대로」라고 확인했다. 주기 조회 후 기록 유지의 사용자 관측이며 개별 STATUS 패킷/순간 QUEUED·WRITTEN 단계의 육안 관측은 별도 미보고다.
- USB-08: **통과 — 사용자 보고, 10:18 KST**. 연결 해제 후 미연결·현재 MCU 보고 확인 불가·과거 STOP 기록/HALT 수신 표시를 확인하도록 안내했고 사용자가 「다 정상」이라고 보고했다. USB 케이블 분리 시험이 아니라 MFC 연결 해제 버튼 시험이다.
- USB-09: **재연결 기능 재시험 정상 — 초기 실패 이력 보존 / 원인 미확정**.
  1. 초기 실패: STOP→연결 해제→재연결 후 COM4/115200 포트는 열렸지만 최신 MCU 상태 미수신. 「연결 · 최신 설비 상태 확인 불가」와 초기 연결 안내가 유지됐다. 근거: codex-clipboard-7a09b7c6-6796-40ce-bcbd-ca94bfc21cd1.png.
  2. 앱 재실행 비교: 사용자가 「지금은 됨」 및 일반 해제/재연결 반복 성공을 보고했다. 이어 STOP 후 해제/재연결에서 다시 실패한다고 조건을 특정했다.
  3. 실패 연결의 추가 STOP 진단: 사용자가 「결과 확인 불가」라고 보고하고 화면을 제공했다. 「마지막 STOP 기록 · 결과 확인 불가」「송신/처리 결과 확인 불가」「현재 MCU 보고: 확인 불가」「Serial 송신/MCU 보고 기한 초과 · 물리 결과 미확인」을 확인했다. 근거: codex-clipboard-9b4d7d8c-dccc-4e13-a186-28e70c9506cc.png. 기존 코드의 3초 보고 기한 초과에 해당한다. 화면은 이때 송신 이력도 일반 문구로 표시하므로 실제 Write 완료 여부까지 판정할 수 없다.
  4. 최신 회복 관측: 사용자가 화면상 COM4를 다시 클릭해 COM4를 재선택한 후 연결하니 회복됐고, 이후 STOP→연결 해제→재연결도 정상이라고 보고했다. 정확한 반복 횟수·각 시도 시각·재연결 후 원문 MCU 상태는 미보고다.
  - 판정: 현재 사용자 관측상 재연결은 정상이나, 앞선 실패를 삭제하거나 근본 원인 해결로 기록하지 않는다. 이전의 ‘STOP 이후 항상 재현’ 해석을 최신 성공 결과로 정정한다. COM4 재선택 자체·대기 시간·다른 재연결 효과 중 어떤 것이 회복 원인인지는 미확정이다.
  - 읽기 전용 소스 검토: COM 포트 재선택에 독립적인 초기화 핸들러는 없다. 연결 버튼은 현재 선택된 포트 문자열을 읽는다. HALT 처리의 대기 해제·재연결의 세대 갱신/조회 초기화·MCU STOPPED의 STATUS 처리 경로도 존재한다. 이를 UI 선택 버그나 MCU/드라이버 문제로 단정하지 않는다.
- 단계 판정: USB-00~08 통과 9항목. USB-09는 실패 후 재시험 정상으로 기록한다. 기본 비구동 연결/상태·센서·STOP/HALT·조회 후 기록 유지·해제/재연결 기능을 확인했으며, 재연결 실패 이력의 원인 및 장시간 신뢰성은 미확정이다. 재연결 후 정확한 원문 상태·과거 HALT 표시의 별도 캡처는 없다. 실물 STOP 경합/지연·물리 정지·실제 구동·AI·전체 AUTO는 미검증이다.

### 양승희 전달 보고 — 실제 USB 시험 결과

- 대상: INT-01 MFC↔Mega 비구동 USB 시험. 사용자가 장비/화면을 직접 조작했으며 에이전트는 관측 결과 기록과 읽기 전용 분석을 수행함.
- USB-00~08: COM4/115200 연결·최신 상태 수신·TOP/SIDE 표시·STOP 송신/HALT 수신/현재 STOPPED·5초 이상 기록 유지·해제 후 확인 불가/과거 HALT 구분을 사용자 보고/첨부 화면으로 확인함.
- USB-09: 처음에는 STOP 후 재연결에서 포트 열림/상태 미수신이 발생함. 실패 연결에서 새 STOP도 3초 보고 기한 초과로 끝남. 앱 재실행 후 회복/일반 재연결 성공 이력이 있었고, 최종적으로 사용자가 COM4 재선택 후 회복 및 STOP 후 해제/재연결까지 정상이라고 보고함. **재시험 정상과 초기 실패 이력을 함께 보존해야 함.**
- 원인은 아직 미확정임. COM4 재선택 자체를 해결책이나 필수 절차로 확정하면 안 됨. 실제 Write 완료 여부/원시 수신/선택 포트·연결 세대 기록이 부족함. 재발 시 해당 기록으로 원인을 좁히는 최소 진단 보완을 검토해야 하며, 소스 변경 전에는 사용자 승인을 받아야 함.
- 기존 수동 영역의 「통신 연결 대기」는 실제 연결과 별개인 비시연 분기 안내 문구임. BENCH의 「모드 확인 불가」와 통신 실패를 혼동하지 않도록 해야 함. 안내 문구 혼동은 기록했으며 승인 없이 수정하지 않았음.
- 실제 구동·AI·전체 AUTO·실물 STOP 우선 경합/물리 정지는 별도 미검증임. 재시험 정상만으로 산업용 신뢰성/장시간 안정성이나 전체 통합 완료를 주장하면 안 됨.
- 이번 실물 시험 중 코드/펌웨어 변경·빌드·업로드·커밋·푸시·PR·병합을 하지 않았음. 기존 미커밋 통합 작업과 원본620줄/담당자 코드 보존 상태를 유지함. 추가 진단 코드나 TOP/YOLO 연결은 이번에 시작하지 않음.
- 아래 과거 구현/모의 검증 보고 및 미시험 문구는 당시 이력으로 보존함. 현재 실물 결론은 이 절과 단계별 결과를 기준으로 읽어야 함.

## INT-01 화면 표시·STOP 기록 보완 — 2026-10-21 02:47 KST

- 사용자 승인: CMonitoringDlg.cpp·CManualDlg.cpp·CConfigDlg.cpp만 최소 보완하고 Debug/Release·관련 모의 검증까지 진행한다. 실제 COM/센서/STOP 전송·업로드·Git 게시·추가 개선 반복은 진행하지 않는다.
- 상태: **승인한 소스3파일 보완·Debug/Release·관련 모의 검증 완료**. 이전 USB 시험표는 전부 미실행이다. 코드3파일 사본과 기존 전체 작업물 해시를 로컬 Git 제외 검증 폴더에 보존했다. 완료 후 추가 코드 개선을 진행하지 않는다.

| 원 담당·파일 | 변경 전 | 수정 이유·이번 최소 변경 | 영향·확인 |
| --- | --- | --- | --- |
| 양승희 · mfc/ManufacturingHMI/Dialogs/CMonitoringDlg.cpp | TOP만 표시 | 기존 출력 문구에 TOP/SIDE를 각각 표시하고 연결/최신 상태가 없으면 둘 다 확인 불가로 표시 | 새 화면·센서 판정·펌웨어 변경 없음 |
| 양승희 · mfc/ManufacturingHMI/Dialogs/CManualDlg.cpp | 새 전송 단계가 대기로 표시되고 실제 보고 문구 누락 | 요청/송신/HALT 보고를 기존 영역에 표시. 마지막 STOP 기록과 현재 MCU 보고를 구분. 끊김·만료·재부팅/다른 상태에서는 HALT를 과거 기록으로 표시 | 시연 기능·인터록 유지. 과거 HALT로 실제 현재 상태를 단정하지 않음 |
| 양승희 · mfc/ManufacturingHMI/Dialogs/CConfigDlg.cpp | 주기 STATUS가 마지막 명령을 덮음 | 주기 조회를 기존 Serial의 허용된 STATUS 송신 접점으로 분리해 사용자 STOP 기록 유지 | 단일 소유·STOP 우선·기존 조회 주기/수신 유지. 모델/API/프로토콜 변경 없음 |

### 실제 수정 내용·기존 기능 영향

| 파일 | 수정한 함수 | 추가/변경 동작 | 이번 단계 diff |
| --- | --- | --- | --- |
| CMonitoringDlg.cpp | Refresh | 기존 OutputStates에 TOP IR/SIDE IR을 독립 표시. connected/fresh가 아니면 둘 다 ‘확인 불가’ | +2/-1 |
| CManualDlg.cpp | CommandLabel, PhaseLabel, Refresh | ! 정지 표시 이름·QUEUED/WRITTEN/REPORT_RECEIVED/HALT_REPORTED 표시 추가. 마지막 STOP 기록/OS 송신 기록/현재 MCU 원문 보고를 분리. 과거 HALT 표시 조건 추가 | +30/-2 |
| CConfigDlg.cpp | PumpSerial | 자동 STATUS는 기존 m_serial.SendLine으로 전송. 마지막 사용자 명령을 덮지 않음. 조회 송신 실패는 기존 피드백/로그에 표시 | +9/-3 |

diff는 이 보완 직전 사본을 UTF-8 BOM 제외·줄 끝 정규화로 읽은 텍스트 비교이며 주석·마지막 줄 끝 변경을 포함한다. 최초 main 대비 통합 전체 변경량이 아니다. 새 함수·필드·명령·화면·리소스를 추가하지 않았고 API/검사/펌웨어·통신 계약·제어 인터록은 변경하지 않았다. 기존 시연의 ACK/STATUS 표시·기능은 유지했다.

마지막 STOP 기록은 주기 조회 후에도 유지하지만 현재 장비 상태로 취급하지 않는다. 연결 끊김·3초 상태 만료·재연결/부팅으로 stopWritten 초기화·현재 MCU 원문이 STOPPED와 다른 경우, HALT는 ‘과거 STOP 기록’으로 표시한다. 별도 줄에는 최신 수신 유효성에 따른 ‘현재 MCU 보고’를 표시하며 물리 정지를 확인했다고 쓰지 않는다. PC의 기존 정지 잠금도 유지한다.

### 이번 실제 검증 결과

| 항목 | 결과 | 수행 범위 |
| --- | --- | --- |
| Release x64 | 통과, 종료 코드0 | 변경3파일 실제 빌드 |
| Debug x64 | 통과, 종료 코드0 | 변경3파일 실제 빌드 |
| 숨김 MFC 화면·조회 모의 | **74 assertion 통과** | 실제 기존 화면 컨트롤을 생성하고 모의 상태 주입. TOP/SIDE4조합·만료, 요청/송신/HALT, pending STOP 버튼, STATUS3회 후 기록 유지, 원문 상태 변경·만료·끊김·재연결·부팅의 과거 HALT 구분, 기존 시연 표시 확인 |
| 기존 통신 모의 | **94개 통과**, API파서7예시 포함 | MemoryChannel, 기존 회차·오류·STOP 검증 재실행 |
| 기존 MCU 호스트 | **96그룹 통과** | 기존 .ino·스텁 검증 재실행, MCU 소스 변경 없음 |
| 보존·범위 | 통과 | 수정 소스는 승인3파일뿐. 다른 소스/헤더/프로젝트 설정 동일. 기존 dirty23파일·620줄 해시 동일, Git refs 동일 |

모의 검증의 STOP은 가짜 송신부 또는 메모리 채널에서만 처리했다. 실제 COM Open·센서 조작·장비 STOP 전송·모터/서보·업로드·카메라/AI·서버 실행은 하지 않았다. 숨김 화면의 컨트롤 값 검증이며 실제 USB 드라이버나 사용자의 화면 클릭·물리 동작 검증이 아니다. 위74/94/96은 서로 다른 검증의 수치다.

임시 UI 검증 도구·소스 사본·단계별 diff·검증 JSON은 Git 제외 로컬 검증 폴더에만 두었다. 저장소의 기존 시험 소스/프로젝트에 파일을 추가하거나 수정하지 않았다.

### 양승희에게 전달할 표시 보완 보고

**대상: 양승희 / INT-01 표시 보완 / 통합 담당: 이성민**

- 기존 CMonitoringDlg/CManualDlg/CConfigDlg의3개 cpp만 수정함. 기존 표시 영역·화면 구조·API 조회·MCU 계약을 유지함.
- TOP/SIDE 센서를 각각 표시하고 최신 상태가 아니면 확인 불가로 표시함.
- 기존 단계 매핑에서 누락된 요청 접수·OS 송신·조회 보고·HALT 보고를 표시함. 마지막 STOP 기록과 현재 MCU 보고를 분리하고, 과거 HALT가 현재 정지 증거처럼 보이지 않도록 표시함.
- 주기 STATUS는 기존 Serial 허용 송신 경로로 분리함. 마지막 STOP 결과가 조회 명령으로 덮이지 않으며, 단일 COM 소유·정지 우선·조회 간격을 유지함.
- Debug/Release, 숨김 UI/조회74 assertion, 기존 통신94개(API7예시 포함), MCU96그룹을 통과함. 실제 COM/장비/사용자 클릭 시험은 아직 미실시임.
- 확인 요청: 실제 연결 시험에서 TOP/SIDE 표시, 공통 STOP 단계, 주기 조회 후 정지 기록 유지, 해제/재연결 시 과거 기록과 현재 상태 구분을 확인해야 함. 모의 검증을 실물 완료로 기록하면 안 됨.

실제 메시지는 전송하지 않았다. 기존 첫 통합 보고서에 대한 추가 변경 보고이며, 아래 과거 승인 대기/실물 미시험 기록은 당시 이력으로 보존한다.

### 다음 단계: 사용자 시작 대기

이제 추가 개선을 반복하지 않고 실제 Mega 비구동 연결 시험으로 넘어갈 준비를 마쳤다. 구동부 전원 분리·기존 센서 전원/USB와 COM4·115200 확인 후, 사용자가 시작을 명시하면 아래 USB-00~09 순서로 진행한다. SIDE/STOP 표시 공백은 이번에 보완했으나 실물 결과는 전부 미실행이다. 실제 시험 전에는 앱의 연결 버튼·STOP·센서를 조작하지 않는다.

현재 통합 폴더의 누적 변경은21파일(이전19파일에 기존 CMonitoringDlg.cpp/CManualDlg.cpp의 변경 추가)이며, 이번 소스 변경은 위3파일뿐이다. 커밋·푸시·PR·병합·브랜치 추가/이동을 하지 않았다.

## INT-01 실제 USB·화면 시험 준비 — 2026-10-21 02:33 KST

- 사용자 요청: 구동부 전원을 분리한 상태에서 MFC 실행→COM 연결→STATUS→센서→STOP/HALT→해제/재연결을 확인한다. 실제 COM 연결·장비 조작은 사용자 명시 시작 후에만 진행한다.
- **현재 실물 시험 성공0건·실패0건·모두 미실행**이다. 아래 화면 문제는 소스 대조로 확인한 구현 공백이며 실제 USB 시험 실패로 집계하지 않는다.
- 이 준비 단계에서는 앱 실행·COM Open·STOP 송신·전원/USB 조작·업로드·새 빌드/시험·코드 수정·Git 게시를 하지 않았다. 기존 통합 브랜치·미커밋 작업·원본620줄을 유지한다.

### 시험 안내를 바로잡아야 하는 화면 연결 공백

1. CMonitoringDlg.cpp는 TOP 감지만 표시한다. SIDE 입력은 내부 수신되지만 화면 표시가 없다.
2. CManualDlg.cpp의 PhaseLabel은 QUEUED/WRITTEN/REPORT_RECEIVED/HALT_REPORTED를 모르면 ‘대기’로 표시한다. IdReportedStatus도 새 실제 상태의 last.statusText를 표시하지 않는다. 따라서 앞선 문서의 ‘화면에서 QUEUED→WRITTEN→HALT_REPORTED 확인’은 현재 구현으로 보장되지 않는다.
3. CConfigDlg.cpp의 주기 STATUS가 CCommandManager.Submit을 사용해 마지막 명령을 약1초마다 조회 명령으로 덮는다. STOP 결과를 계속 확인하기 어렵다. CDataManager.events의 원문은 내부 저장이며 기존 주 화면에 원문 로그 창이 있다고 가정하지 않는다.

이전 구현/모의 검증은 유지하지만, 화면 표시까지 확인된 것처럼 안내한 부분을 정정한다. 소스/빌드·모의 통과와 실제 UI 가시성은 별도다.

### 최소 수정 제안 — 승인 전 미수정

| 파일·원 담당 | 제안 범위 | 영향 |
| --- | --- | --- |
| mfc/ManufacturingHMI/Dialogs/CMonitoringDlg.cpp · 양승희 | 기존 출력/센서 문구에 SIDE 감지·미감지 추가 | 기존 표시 영역 사용. 새 화면/리소스 없음 |
| mfc/ManufacturingHMI/Dialogs/CManualDlg.cpp · 양승희 | 새 통신 단계·실제 송신/보고 문구 표시, 정지 명령의 표시 이름 정리 | 시연 표시 유지. 물리 완료/명령 ACK를 만들지 않음 |
| mfc/ManufacturingHMI/Dialogs/CConfigDlg.cpp · 양승희 | 주기 상태 조회가 마지막 사용자 STOP 기록을 덮지 않도록 조회 송신 접점 최소 조정 | 단일 Serial·허용 목록·STOP 우선 유지. 검사/구동 명령 추가 없음 |

사용자의 ‘코드 수정 전 승인’ 조건에 따라 승인 대기한다. 승인받으면 위3파일과 변경 기록만 보완하고 빌드·관련 모의 회귀를 확인한다. 실제 포트는 그 뒤에도 사용자 시작 전에는 열지 않는다.

### 단계별 시험표

| ID | 사용자가 시작 후 할 일 | 확인할 결과 | 현재 상태 |
| --- | --- | --- | --- |
| USB-00 | 모터·서보 외부 전원 분리, 기존 결선/펌웨어 유지, Mega USB 및 센서의 기존 전원 상태 확인 | 구동 없이 통신/센서 확인 가능한 상태 | 준비 확인 대기 |
| USB-01 | INT-01 Release MFC 실행 | 기본 미연결, 자동 COM 연결/구동 없음 | 미실행 |
| USB-02 | 점검·설정→Arduino USB Serial에서 COM4·115200 선택→연결 | 연결 오류 없음. DTR 리셋 가능성을 고려해 초기 수신 대기 | 미실행 |
| USB-03 | 약1초 주기 STATUS 수신 대기 | ‘연결 · 최신 Arduino 상태 수신’, SESSION/PASSAGE/REQUEST 갱신 | 미실행 |
| USB-04 | TOP 센서만 가렸다가 제거 | 운전 화면 하단 상부 IR 감지→미감지. 센서 전원·LOW 입력과 대조 | 미실행 |
| USB-05 | SIDE 센서만 가렸다가 제거 | SIDE 표시 감지→미감지. TOP과 독립 | 미실행 / 현재 표시 보완 필요 |
| USB-06 | 상단 공통 ‘운전 정지’ 클릭 | 다른 조회 대기와 무관하게 요청·송신. 물리 정지 완료로 표현하지 않음 | 미실행 |
| USB-07 | STOP 뒤 상태/보고 확인 | HALT 보고 관측을 표시하고 주기 STATUS 후에도 마지막 정지 기록을 확인 가능 | 미실행 / 현재 표시·기록 유지 보완 필요 |
| USB-08 | 점검·설정→Arduino 쪽 연결 해제 | 미연결/상태 미확인. 물리 정지 확인으로 간주하지 않음 | 미실행 |
| USB-09 | 같은 현재 포트로 명시 재연결 | STATUS 재수신. START/HOME/검사/이전 명령 자동 재실행 없음 | 미실행 |

COM4는 직전 장치 목록 관찰이다. 다시 목록에 없으면 장치 관리자에서 현재 Mega 포트·USB·전원부터 확인한다. 앞선 미식별 원인은 사용자가 확인한 전원/USB 미연결이며 코드 고장으로 되돌려 기록하지 않는다. COM 목록이 앱 시작 시 수집되는 점을 고려해 Mega USB를 연결한 상태에서 앱을 실행한다.

실행 파일은 이 로컬 검증 폴더의 Release/ManufacturingHMI.exe다. 원래 팀 폴더의 별도 비전 프로토타입 실행 파일과 구분한다. 이번 통신 시험에 API 서버·YOLO·카메라 실행은 필요하지 않다. Arduino IDE 시리얼 모니터는 닫아 MFC가 포트를 단독 소유하게 한다.

### 오류 발생 시 기록·수정 원칙

- 단계 ID, 사용자가 누른 버튼, 발생 시각, 화면 오류 전문, 표시 상태, 재현 조건을 기록한다. 성공·실패·미실행·확인 불가를 분리한다.
- 포트 열기 실패는 점유/현재 포트/OS 오류와 구분하고, 연결 후 수신 없음은 펌웨어·속도·리셋/입력·파싱 조건을 읽기 전용으로 분석한다.
- 코드 변경이 필요하면 원인·최소 파일/함수·기존 기능 영향·재검증 범위를 먼저 보고하고 승인을 받는다. 승인 없이 펌웨어/통신/화면을 수정하지 않는다.
- 실제 결과가 들어올 때 위 시험표와 양승희 보고서의 실물 검증 결과를 갱신한다. 현재 보고서의 실제 USB/UI 미시험 상태는 유지하며 최종 실물 성공 보고는 대기한다.

## INT-01 — MFC↔Mega 통신·수신·STOP

- 최종 갱신: 2026-10-21 02:19 KST.
- 상태: **첫 연결 코드 구현·Debug/Release 빌드·장비 없는 검증 완료. 실제 USB/장비 시험은 미실시.** 사용자 승인 범위는 실제 COM 코드, 상태/검사 요청 해석, 우선 STOP 및 장비 없는 검증이다.
- 기준: main 5095e91. 브랜치 codex/integration-main-mega. 기존 dirty 폴더와 620줄은 보존한 별도 작업 폴더다.
- 실제 COM 열기·장비 구동·업로드·촬영/추론 호출·검사 결과 전송·커밋/푸시는 금지 범위로 유지한다.

### 변경 단위 1: 전송·프로토콜

- 기존 수정: mfc/ManufacturingHMI/Communication/CSerialManager.h·.cpp — 원 담당 양승희.
- 신규: mfc/ManufacturingHMI/Communication/CMegaBenchProtocol.h·.cpp — 이성민 통합, 양승희 검토.
- 변경 전: 실제 COM I/O가 없고 줄 분리기만 있음. Mega는 기존 ASCII 줄 프로토콜을 사용함.
- 이유/내용: 기존 줄 분리기를 유지하고 단일 전송자·수신 큐·명령 허용 목록·우선 정지를 추가한다. 별도 하드웨어 없는 전송부 대체로 검증 가능하게 한다.
- 추가 예정: ISerialChannel, SerialEvent, SendPriorityStop/DrainEvents, MegaMessage/ParseMegaBenchLine.
- 기존 동작: 줄 분리 기능 유지. Connect/SendLine의 미구현 반환을 실제 명시적 연결 동작으로 변경한다.
- 영향: COM 소유자는 기존 CConfigDlg의 한 객체. MCU/AI/서버 규약 변경 없음.
- 검증: 아직 수행 전. 담당 확인: 단일 객체 수명·오류 및 상태 반영 방식 검토 필요.

### 변경 단위 2: 상태 저장·명령 우선순위

- 기존 수정: Models/MachineStatus.h, Core/CDataManager.h·.cpp, Core/CCommandManager.h·.cpp (모두 mfc/ManufacturingHMI/ 아래), 원 담당 양승희.
- 변경 전: 상태 연결 조작·명령 완료는 가상 시연용. pending 검사가 STOP보다 먼저 수행됨. 실제 MCU 회차 필드 없음.
- 변경 이유/내용: SetSerialLink/ApplyMegaMessage/ExpireSerialStatus 및 요청 문맥을 추가하고 UI 스레드에서만 반영한다. SetSerialSender/ObserveSerialEvent로 기존 명령기를 재사용한다. 실제는 STATUS/HELP/정지만 허용하며 시연 400/900ms ACK를 생성하지 않는다.
- 동작 변경: 일반 대기 중 STOP을 우선 접수해 이전 대기를 무효화한다. STOP 이후 늦은 운전 보고는 원문에 보존하되 정지 잠금을 되돌리지 않는다. 시연 경로도 pending STOP을 허용한다. AI는 호출하지 않는다.
- 영향: API 검사 ID와 별도 MCU ID 필드 사용. 다른 원 담당 코드·MCU 규약 변경 없음.
- 검증: 아직 수행 전. 담당 확인: 실제/시연 구분, 상태 만료·정지 잠금 표시와 기존 조회 화면 호환 확인 필요.

### 변경 단위 3: 기존 화면·빌드 접점

- 기존 수정: mfc/ManufacturingHMI/Dialogs/CConfigDlg.h·.cpp, ManufacturingHMIDlg.cpp, ManufacturingHMI.vcxproj·.filters — 원 담당 양승희.
- 변경 전: 설정의 Serial 객체는 실 I/O 미구현이며 메인 STOP 버튼이 pending/fresh 조건에 막힘.
- 이유/내용: 기존 COM 선택/연결 UI와 단일 객체를 재사용. PumpSerial/CloseSerial로 기존 100ms 타이머에서 UI 상태를 반영하고 명시적 연결 후 STATUS만 조회한다. 부모 종료 시 Serial 작업을 정리한다. 신규 프로토콜 파일만 빌드 등록한다.
- 동작 변경: STOP 버튼은 연결이 있으면 pending/fresh/FAULT와 무관하게 요청 가능. 새 화면·OpenCV 의존성·실제 구동 명령은 추가하지 않는다. 실제 상태 이름은 그대로 표시한다.
- 영향: 기존 API 조회 worker·이미지·메뉴와 원본 알고리즘 유지. ManufacturingHMIDlg.h는 변경 필요가 없어 보존한다.
- 검증: 아직 수행 전. 담당 확인: 기존 설정/조회·종료 처리 호환과 STOP 동작 검토 필요.

### 변경 단위 4: 장비 없는 회귀 시험

- 신규: tests/integration/mfc_mega_serial_check.cpp — 이성민 통합.
- 이유/내용: MemoryChannel로 실제 전송/해석/상태/명령 클래스를 검증한다. 원 담당의 API 계약 예시7개도 파서 회귀용으로 포함한다. 실제 COM Connect·카메라·서버를 사용하지 않는다.
- 추가 시험: pending 중 STOP, 오래된 연결/회차, OS 송신과 HALT 구분, STOP 뒤 운전 보고 무시, 대기열 STOP 우선, IO/프레이밍 실패, 연결 종료, 기존 시연의 시작 요청 무효화.
- 현재 검증: Release/Debug x64 빌드 통과, 1차 모의71개 및 기존 MCU호스트96그룹 통과. 추가 대기열/API 회귀는 실행 전이며 최종 결과는 아래에 갱신한다.
- 기존 기능 변경/삭제: 없음(시험 추가). 담당 확인: 검증 fixture와 실제 장비의 차이 검토 필요.

### 검증 중 보완

- CSerialManager.cpp: IO 실패 후 작업 스레드에서도 채널을 닫아 다음 수동 재연결/다른 도구의 포트 사용을 막는 핸들이 남지 않도록 보완함. 실제 COM 해제 동작은 미시험.
- CMegaBenchProtocol.cpp / CDataManager.cpp: 센서 edge 로그뿐 아니라 STATUS의 TOP_LOW/SIDE_LOW 스냅샷을 읽도록 보완함. 연결 시 이미 가려진 센서를 기본 false로 표시하는 오류를 방지함.
- mfc_mega_serial_check.cpp: 메모리 전송→실제 해석→상태 저장→명령 처리의 전체 호출 순서, STOP 이후 늦은 운전 보고를 추가 검증함. 84개 통과 후 위 보완을 반영한 최종 시험은 아래에 기록함.
- CDataManager.cpp / mfc_mega_serial_check.cpp: STOP 요청·HALT 보고만으로 기존 FAULT를 해제하지 않도록 보완하고 검증을 추가함. AUTO 제한 안내도 ‘Serial 미구현’ 대신 이번 단계의 ‘조회/정지만 지원’으로 바로잡음. 92개 통과 후 최종 재검증 예정.

## 최종 결과

| 검증 | 이번 실제 결과 | 한계 |
| --- | --- | --- |
| MFC Release x64 | Rebuild 및 최종 보완 후 Build 성공, 종료 코드0 | 앱에서 실제 COM/장비를 조작한 결과 아님 |
| MFC Debug x64 | Rebuild 및 최종 보완 후 Build 성공, 종료 코드0 | 실제 UI 클릭·드라이버·USB 동작 미시험 |
| 새 통신 모의 시험 | **94개 통과**, 종료 코드0 | 메모리 채널 사용. 실제 Win32 장치 Open 호출 안 함 |
| 기존 API 파서 회귀 | 기존 계약 예시7개 통과, 위94개에 포함 | HTTP/이미지 다운로드·서버/DB 실행 미시험 |
| 기존 메인 MCU 호스트 | **96그룹 통과**, 종료 코드0 | .ino를 스텁으로 실행. 실제 Mega 실행·구동 시험 아님 |
| 원본 보존 | 원래 dirty23파일의 SHA-256·상태 동일, 기존 refs 유지 | 새 통합 브랜치1개만 추가 |
| 승인 외 구현 | arduino/vision/sorting/server의 HEAD 대비 diff 없음 | 폴더의 기존 완료/미완료 상태를 새로 검증한 것은 아님 |

예비71개→대기열/API84개→전체 호출92개→FAULT보존94개 순으로 검증 범위를 보완했다. 서로 더해 341개로 집계하지 않는다. 최종 통신 시험 수는94개다. 마지막 코드 보완 이후 두 설정의 빌드와94개/96그룹을 다시 통과했다.

확인한 핵심 동작:

- 일반 조회 대기 중 STOP 접수. 송신 대기열에 STATUS/HELP가 있어도 아직 송신하지 않은 조회를 취소하고 `!\n`을 먼저 송신.
- 이전 명령의 전송 이벤트·현재 요청과 다른 회차·이전 연결 세대·중복 INSPECT를 현재 요청에 적용하지 않음.
- STOP 후 늦은 운전 상태·출력 보고를 원문으로 남기되 정지 요청 상태와 무효 요청을 되돌리지 않음. START/구동·검사 결과 송신을 새로 생성하지 않음.
- STOP 또는 HALT만으로 기존 FAULT를 해제하지 않음. 재연결도 자동 재개·자동 재전송·자동 HOME을 수행하지 않음.
- OS 송신, MCU HALT 보고 관측, 물리 정지를 구분. 실제 경로에 시연 ACK/상태 타이머를 적용하지 않음.
- 모터 출력0/시간 종료/검사 결과를 실제 배출·DB 저장으로 변환하지 않음.

## 실제 변경한 전체 파일

다음19개가 이 통합 작업 폴더의 전체 변경 파일이다. E=기존 수정, N=신규. 변경 단위1~4의 이유·동작·영향과 함께 읽는다. 미수행 실물 시험은 모든 파일에 공통으로 적용된다.

| 구분 | 파일 | 원 담당 | 실제 변경·추가 및 확인 사항 |
| --- | --- | --- | --- |
| E | mfc/ManufacturingHMI/Communication/CSerialManager.h | 양승희 | 기존 프레이머 선언 유지, ISerialChannel·SerialEvent·작업 스레드/대기열·SendPriorityStop/DrainEvents 선언 추가 |
| E | mfc/ManufacturingHMI/Communication/CSerialManager.cpp | 양승희 | 미구현 Connect/SendLine을 Win32 COM I/O로 구현. 단독 소유·115200/8N1·제한 시간·오류 종료·허용 목록·정지 우선. 기존 줄 분리 알고리즘 유지 |
| N | mfc/ManufacturingHMI/Communication/CMegaBenchProtocol.h | 이성민 통합 | MegaMessage·MegaRequestContext와 파서 접점. DB 검사 ID와 분리 |
| N | mfc/ManufacturingHMI/Communication/CMegaBenchProtocol.cpp | 이성민 통합 | 기존 ASCII의 STATUS/STATE/SENSOR/INSPECT/HALT/ERROR·출력·센서 스냅샷 해석, 범위/중복 필드 검사. 미지원 로그 원문 보존 |
| E | mfc/ManufacturingHMI/Core/CCommandManager.h | 양승희 | SetSerialSender/ObserveSerialEvent 추가. 기존 Submit/Tick 접점 유지 |
| E | mfc/ManufacturingHMI/Core/CCommandManager.cpp | 양승희 | 실제 조회/정지 경로, pending보다 STOP 우선, 늦은 이벤트·타임아웃 처리, 실제/시연 분리. 시연의 pending STOP 거부도 수정 |
| E | mfc/ManufacturingHMI/Core/CDataManager.h | 양승희 | SetSerialLink/ApplyMegaMessage/ExpireSerialStatus/정지 잠금/CanRequestStop 선언 |
| E | mfc/ManufacturingHMI/Core/CDataManager.cpp | 양승희 | UI 스레드 상태·요청 수명 적용, 센서2개와 원문 상태,3초 상태 만료, 정지 잠금/FAULT 보존, 현재 AUTO 미지원 안내 |
| E | mfc/ManufacturingHMI/Models/MachineStatus.h | 양승희 | serialGeneration·MCU SESSION/PASSAGE/REQUEST·SIDE 입력·원문 상태·requestContext·정지 요청/송신 필드 추가 |
| E | mfc/ManufacturingHMI/Dialogs/CConfigDlg.h | 양승희 | 기존 단일 m_serial 유지, PumpSerial/CloseSerial·조회 간격 필드 추가 |
| E | mfc/ManufacturingHMI/Dialogs/CConfigDlg.cpp | 양승희 | 기존 COM 선택/연결 버튼 재사용, 실제 연결 상태 적용·수신 처리·주기 STATUS·종료 정리. 실제 상태를 시연 함수로 주입하지 않음 |
| E | mfc/ManufacturingHMI/ManufacturingHMIDlg.cpp | 양승희 | 기존100ms 타이머에 수신 처리 연결, CanRequestStop으로 정지 버튼 pending/fresh 제한 해소, 종료 시 채널 정리, 실제 벤치 상태 이름 표시 |
| E | mfc/ManufacturingHMI/ManufacturingHMI.vcxproj | 양승희 | 신규 프로토콜 h/cpp만 등록. 새 패키지·OpenCV·화면 추가 없음 |
| E | mfc/ManufacturingHMI/ManufacturingHMI.vcxproj.filters | 양승희 | 신규 프로토콜 파일을 프로젝트 목록에 등록 |
| N | tests/integration/mfc_mega_serial_check.cpp | 이성민 통합 | 실제 클래스+메모리 채널94검증. 원 담당 API 계약7예시 포함 |
| E | tests/integration/README.md | 팀 공통 | 새 시험·빌드 명령·실물 미검증/단계 제한 기록 |
| N | docs/INTEGRATION_CHANGELOG.md | 팀 공통 | 단계별 변경/담당·검증·이 보고서·실제 연결 안내 기록 |
| E | PROJECT_STATUS.md | 팀 공통 | 이번 첫 통합 범위·검증 결과·다음 승인 경계 기록 |
| E | docs/HANDOFF.md | 팀 공통 | 집 인계에서 이번 브랜치·기록을 먼저 읽도록 안내 |

ManufacturingHMIDlg.h는 처음 계획의 후보였지만 실제 수정이 필요 없어 보존했다. 기존 resource.h/.rc, YOLO/OpenCV 원본, 서버, Arduino·보조 .ino·설정·알고리즘·핀·교정값은 수정하지 않았다. 새 브랜치에 이전620줄을 가져오지 않았다. 기존 MFC 기능 삭제·화면 재배치는 없으며, 실제 명령 지원을 현재 단계의 목록으로 제한했다. BOM 변경은 의미 있는 기능 삭제로 집계하지 않는다.

팀 Git 소스 밖에서는 원본 보존 사본과 검증 실행 파일/중간 산출물·검증 요약을 Git 제외 로컬 위치에 만들었고, 개인 Project2 STATUS/HANDOFF에 이 결과의 위치를 기록한다. 해당 산출물은 업로드 대상이 아니다.

## 통신과 지원 명령

- COM은 기존 CConfigDlg의 한 CSerialManager가 단독 소유한다. 생성/앱 시작만으로 포트를 열지 않는다.
- 기존 설정의 연결 버튼으로 명시적으로 Connect한 뒤에만 통신한다. 허용 속도115200bps·8N1, 줄 끝 `\n`이다.
- 기존 줄 프레이머 이름은 CJsonLinesFramer로 유지했지만 실제로 Mega의 텍스트 줄을 해석한다. MCU를 JSON으로 바꾸지 않는다.
- 수신·송신은 한 작업 스레드에서 수행하고, UI 소유 상태는 기존100ms 타이머에서만 반영한다. 조회 대기열·수신 이벤트·줄 길이에 상한을 둔다.
- 읽기 대기20ms·쓰기 제한250ms를 설정했다. 이 값은 드라이버/실제 정지 지연의 실측값이나 실시간 보장이 아니다.

| 송신 | 용도 | 현재 사용자 조작 |
| --- | --- | --- |
| STATUS | 상태 조회. 명시 연결 뒤 약1초 주기, 다른 요청 대기 중 중복 조회 제한 | 기존 연결 버튼 후 자동 조회 |
| HELP | 기존 MCU 도움말 | 코드 접점 지원. 새 명령 입력 UI는 추가하지 않음 |
| STOP / ! | 기존 MCU의 `!`와 줄 끝으로 우선 정지 요청 | 기존 공통 운전 정지 버튼 |

기존 명령기의 AUTO_STOP/MAIN_STOP/AUX_STOP 접점은 이번 실제 경로에서 모두 메인 벤치의 `!`로 변환한다. 개별 장비별 정지·보조 모듈 제어를 구현한 것은 아니다. 전송부는 STOP/! 별칭을 지원하며 새 시리얼 명령 입력 화면은 없다.

START·HOME·서보/벨트·MODE·SESSION·CLEAR·RESUME·TEST·TOP_RESULT·SIDE_RESULT·AUX_READY는 이 전송 경로에서 미지원이다. API를 통해 우회 송신하지도 않는다. 실제 INSPECT는 SESSION/PASSAGE/REQUEST/VIEW 및 연결 세대로 수신·해석·기록만 하며 촬영/AI 호출·결과 송신은 없다.

정지 요청 이후의 잠금은 현재 단계에서 유지한다. 기존 MCU에 새로운 복구 규칙을 넣거나 MFC가 자동 복구·재시작하지 않는다. MODE BENCH/LIVE를 UI AUTO/MANUAL로 치환하지 않고, 보고되지 않은 보조 상태는 UNKNOWN으로 둔다.

## 양승희에게 전달할 변경 보고서

**담당자: 양승희 / 변경 영역: MFC↔Mega 첫 통신 연결 / 통합 담당: 이성민**

기존 MFC 구조와 운전/점검·설정 화면을 유지하면서 실제 Mega 통신 접점을 연결함. 원본 CSerialManager의 미구현 송수신, 기존 명령 대기/STOP 순서와 정지 버튼 조건을 수정함. 전체 변경 파일은 위 표의 MFC14파일이며, 기존12파일 수정·연결2파일 추가임. 시험1파일·문서4파일은 별도임.

1. 기존 CConfigDlg의 m_serial 한 개를 재사용함. CSerialManager가 실제 COM I/O·제한된 송신·수신 대기열을 담당하고 기존 타이머가 상태를 반영함.
2. Mega가 사용하는 기존 ASCII 줄을 파싱함. JSON·공정 순서·핀·교정값을 MCU에 새로 요구하지 않음.
3. STATUS/HELP/STOP만 송신 가능함. 공통 정지는 pending·fresh 만료·FAULT에 막히지 않게 함. 이전 명령 대기를 무효화하고, 아직 보내지 않은 일반 조회보다 우선 송신함.
4. 연결·OS 송신·MCU 보고·물리 완료를 구분함. 기존400/900ms 시연 ACK를 실제 장비에 적용하지 않음.
5. STOP 후 늦은 상태/요청이 정지 잠금을 해제하거나 동작을 새로 요청하지 않게 함. FAULT는 정지 요청/HALT만으로 해제하지 않음.
6. MCU 검사 요청의 세션·회차·요청·뷰와 PC 연결 세대를 별도 보관함. 기존 서버 검사 ID·API 조회 이미지와 섞지 않음. 검사 함수 호출과 결과 송신은 다음 단계임.
7. 기존 API 조회·이미지 처리·화면 리소스·메뉴 구조는 유지함. 첫 통합에서는 실제 AUTO/수동 구동을 허용하지 않음.

검증 결과: Debug/Release x64 빌드, 메모리 채널94검증(기존 API 파서7예시 포함), 기존 메인 MCU96그룹 통과함. 실제 MFC 버튼 클릭·USB COM 송수신·장비 정지·촬영/자동 배출은 미시험임.

확인 요청:

- 기존 설정/조회·Serial 객체 수명·타이머/종료 처리와 충돌하는 부분이 있는지 위14파일의 diff를 검토해야 함.
- 실제 MCU 상태와 API 검사 이력의 출처가 혼동되지 않는지 확인해야 함.
- 연결 시점·명령 대기·상태 만료·FAULT에서도 공통 STOP 요청이 막히지 않는지 실제 UI에서 확인해야 함.
- 현재 단계에서는 동작 제어가 제한돼 있으므로, 향후 AUTO/MANUAL 연결 시 pending STOP·세션/회차 무효화 규칙을 유지해야 함.
- 개별 화면 자체 기능과 미완성 검사/서버 기능은 이번 통신 수정과 구분해 담당 영역에서 보완해야 함.

이 보고서는 전달용 문구이며 실제 메시지를 전송하지 않았다.

## 실제 Mega 연결 시험 안내 — 아직 실행하지 않음

### 장치 인식 정정

읽기 전용 장치 목록에서 현재 **Arduino Mega 2560(COM4), 상태 OK**를 확인했다. 사용자가 앞선 미식별 시점에는 **전원 및 USB를 연결하지 않았음**을 확인했다. 따라서 앞선 미식별을 코드·드라이버 고장으로 기록하지 않는다. COM4는 현재 관찰이며 다음 연결에서도 고정된 번호를 보장하지 않는다.

### 사용자가 시험 시작을 명시한 뒤 진행할 순서

1. 첫 시험은 모터·서보 구동부 전원을 분리한 통신 확인으로 진행한다. USB 인식·현재 Mega COM, 기존 정상 벤치 펌웨어가 그대로인지 확인한다. 새 펌웨어를 업로드할 필요는 없다.
2. Arduino IDE 시리얼 모니터 등 포트 점유 도구를 닫는다. 장치 관리자에서 현재 Arduino Mega 2560의 포트를 확인한다. 목록이 없으면 USB/전원·데이터 케이블·장치 인식부터 확인한다.
3. 빌드한 기존 MFC를 실행한다. 앱 시작만으로 COM을 열지 않는다. 점검·설정에서 현재 포트(이번 확인 COM4)와115200을 선택하고 사용자가 연결을 누른다. DTR로 Mega가 리셋될 수 있으며 RAM 설정/진행 회차가 유지된다고 가정하지 않는다.
4. 기존 로그/상태에서 `MAIN_SORTING_TEST v1.4` 안내 또는 STATUS·STATE/센서 스냅샷 수신을 확인한다. 포트가 열렸다는 이유로 fresh/운전 준비가 됐다고 표시하지 않는지 확인한다. 이 단계에서 START나 서보 HOME을 실행하지 않는다.
5. 기존 공통 운전 정지를 누른다. `QUEUED → WRITTEN → HALT_REPORTED` 또는 실패/OUTCOME_UNKNOWN을 확인한다. HALT_REPORTED는 송신 후 보고 관측이며, 개별 command_id ACK나 물리 정지 검증이 아니다. 실제 움직이는 제품을 정지시키는 시험은 후속이다.
6. 연결 해제/재연결 때 상태가 미확인으로 바뀌고 자동 START·HOME·이전 명령 재송신이 없는지 확인한다. 미완료 제품·장치 상태를 별도로 확인한다.

실물 INSPECT 발생에는 기존 센서 공정 구동이 필요하므로, 첫 비구동 시험에서는 수신 파서 모의 검증으로 대체한다. 벨트·서보·업로드 시험을 이번 결과에 포함하지 않는다.

## 남은 문제와 다음 TOP 연결 준비

- 실제 USB 드라이버의 Open/Read/Write·DTR 리셋·다중 포트 점유·I/O 오류/종료 동작은 아직 시험 전이다. 메모리 시험을 드라이버 검증으로 대신하지 않는다.
- 실제 UI 클릭·장치 연결 상태의 화면 표현과 물리 정지 지연은 미검증이다. 소프트웨어 STOP은 하드웨어 비상정지가 아니다.
- 일반 명령의 command_id ACK가 기존 펌웨어에 없다. 현재는 전송 후 보고를 관측할 뿐 전용 응답 상관관계를 보장하지 않는다. 공통 규약 변경이 필요하면 먼저 이유/영향을 보고해야 한다.
- 현재 STOP 잠금의 운영 복구·실제 AUTO/MANUAL·LIVE 세션/heartbeat 연결은 후속이다. 새 연결에서 이를 자동 활성화하지 않는다.
- TOP/SIDE 검사·분류 결과 반환·보조 단일 Mega·신규 API 저장은 이번 구현에 포함되지 않는다.

다음 TOP 단계에서는 기존 촬영 함수→기존 runYOLO 반환 어댑터→MFC 결과의 범위부터 별도 승인받아 연결한다. 상부 카메라 역할/번호·지원 해상도와 사진 방향을 확인하고, 촬영 경로 한 곳이 장치를 소유하게 해야 한다. 모델은 요청마다 다시 로드하지 않고 기존 캐시 어댑터 재사용 여부를 검토해야 한다. 요청 문맥을 촬영·추론 완료까지 유지하고 STOP/끊김/취소/기한이 지난 결과는 폐기해야 한다. 품질 불확실과 촬영/추론 실행 실패를 구분해야 한다.

아직 검사 결과를 Mega에 보내거나 S1을 움직이지 않는다. 이후 실제 AI→S1 연결은 추가 단계이며 기존 정상 경로와 TEST 벤치를 보존한다. 보조가 준비되기 전 불량/HOLD 방출을 허용해서는 안 된다.

## Git 및 다음 경계

이번 변경은 로컬 통합 브랜치에 미커밋 상태로만 있다. 스테이징·커밋·푸시·PR·main 병합을 하지 않았다. 기존 main·담당 feature·dirty620줄은 유지했다. 다음 작업은 이 결과 검토 후 사용자 지시이며, 실제 COM 열기와 TOP 연결을 자동으로 이어서 진행하지 않는다.
