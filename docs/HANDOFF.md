## 2026-10-24 23:17 KST — 현재 로컬 실행 후보와 미적용 변경

현재 후보는 final-mfc-merged-20261024이고, MFC실행은 mfc/x64/Release/ManufacturingHMI.exe다. 온습도 단일저장과 LIVE연속운전 코드·장비없는 검증을 완료했다. 새 펌웨어 진입점은 arduino/integration/main_aux_sorting/main_aux_sorting.ino다. **아직 업로드/실물구동/Git게시하지 않았다.** 원격main2610adc는 이전 공유 기준으로 보존했다. 사용자 실제제품 투입과 장비조작은 후속 지시가 필요하다.

[현재구현·검증·적용범위](CONTINUOUS_RUN_20261024.md) → [STATUS](../PROJECT_STATUS.md) → [쉬운사용법](MFC_통합본_간단사용법_20261024.md)을 읽는다. START1회유지/보조중메인회전/자동다음투입은 새LIVE펌웨어에서만가능하고 구펌웨어/BENCH는 단일회차다. 정지·오류·NC는 명시운전준비 및 별도새START를 유지한다. 기존 팀원자료/모델/환경·단일Serial·운영데이터는 보존했다. 아래 미구현표기는 해당과거기록이다.

## 2026-10-24 21:19 KST — Pi API 주소 전환·MFC 연결 확인

사용자가 MFC 서버 주소를 바꾼 뒤 연결 성공을 확인했다. 현재 Pi API 주소는 http://192.168.0.204:5000, Flask 웹은 5001이다. PC에서 API health200·DB health200/CONNECTED·최근 실제 검사 목록200/37건·품질 summary200을 읽기 요청으로 확인했다. 이전 MFC 저장 주소는 192.168.0.101:5000이었고 그 PC의 DB/최근 목록 조회는 3초 시간초과였다.

이번에는 코드·INI·서버 설정·DB 데이터·장비·Git을 변경하지 않았다. MFC 화면의 연결 성공은 사용자 확인이며, Pi 주소에서 새 검사 저장/이미지 업로드·장비 자동 분류 성공은 이번에 검증하지 않았다. 아래 21:13 통합 완료의 운영 서버 미실행 설명은 당시 이력이다.

## 2026-10-24 21:13 KST — 최신 MFC 결합·장비 없는 검증 완료

사용자 승인으로 기존 `final-mfc-ui-integration-20261023`을 보존한 별도 `tmp/final-mfc-merged-20261024` 후보에서 feature/opencv ad11797의 최신 MFC를 기존 통합 제어와 결합했다. 실행은 후보의 `mfc/x64/Release/ManufacturingHMI.exe`다. 새 후보는 파일 폴더이며 Git 커밋/푸시/PR/병합은 하지 않았다. 기존 원본827파일 SHA256 동일·삭제0·기존 게시 checkout HEAD/dirty 동일.

최신 UI·최근DB50·사진 검증/유지·서버 품질 알림/ACK·원문 고정 재전송을 반영하고, 일반3절차/상세8명령·기존 단일Serial/STOP·ENV 일치ACK/NC·혼합 검사/CameraFresh/작업·저장 대응을 보존했다. Arduino·모델·알고리즘·640×480·S3우157°/보조9500ms·서버/DB/Flask는 변경하지 않았다. 새 서버 기능은 최신 서버 계약 제공이 필요하며 이번에 서버 묶음을 반입/배포하지 않았다.

이번 후보에서 Debug/Release 성공. 환경135·NC122·수동136·FINAL02 113·작업46·STATUS401·혼합87·시작설정48·운전복구/품질189·회차조회81·품질HTTP24+4·재전송33+44·Windows잠금14·최근50/UI101·작업HTTP11·PC각43·MFC111·네이티브UI111(실패0) 통과. MemoryChannel/저장사진/실제ONNX/임시파일/loopback HTTP만 사용했다. 실물/COM/카메라/운영 API/DB/Pi는 미실행.

기존 사용자 INI는 바이트 동일하며 이 PC의 ApiEnabled=1 설정을 유지한다. 기존 outbox357파일/90,509,090바이트를 해시 대조해 복사했다(completed31·검사증거35·pending0). 재전송/실제 저장은 하지 않았다. 기존 실제 flash/EEPROM 백업은 원본 build 이력에 남아 있다.

다음은 새 후보와 최신 운영 서버의 연결 확인 및 변경 접점 실물 검증이다. 완료한 Arduino·카메라 개별 시험을 다시 초기화하지 않는다. 기존 부저 무음·S2/S3 반복성·USER_BANG·NC 실물/판정정책 문제는 남아 있다. [전체 보고](MFC_MERGE_REPORT_20261024.md) · [사용법](MFC_통합본_간단사용법_20261024.md). 아래 날짜별 설명은 작성 당시 이력이다.

## 2026-10-24 20:39 KST — 우지훈 새 통합 푸시 읽기 검토·MFC 결합 방향

사용자 요청으로 feature/opencv ad11797349af51f372f5e67d8c83930572d7ef68의 실제168변경파일·패치·관련 보고와 현재 로컬 소스를 읽었다. main dd454dc는 그대로다. 최신 묶음은 MFC49/API37/Flask30/PC통합19/비전11/Pi이전12/공통문서·시험10이며, 과거의 기간 CSV API 누락은 이 새 브랜치에서 구현됐다. 새 Pi 도구는 준비물이며 실제 이전 완료가 아니다.

현재 통합본을 기준으로 새 UI·최근DB50·사진·품질API·저장복원을 결합할 수 있으나 그대로 폴더 대체하면 안 된다. 실제 보완 지점은 일반3절차·상세MCU 진입점 삭제, 환경 기준 적용의 송신/ACK 연결 누락, recentMode에 의한 현재 실검사 표시 가림, 새 품질 모델과 게시 운전시험의 선언/호출 불일치다. 현재 로컬 환경/NC·제어 확장13소스를 보존하고 원격과 동시에 수정된5파일은 의미를 대조해야 한다. 텍스트 충돌5건이라고 확정한 것은 아니다.

새 서버는 DEFECT→HOLD→PASS 집계·버전과 자동 재전송을 포함한다. 현재의 보류 정책·원문/영수증·기존pending·UNKNOWN 한계를 확인하며 임의 적용하지 않는다. 카메라1600×1200 수집/640검사·4:3표시는 관련 코드 묶음으로 검토했고 실제 새 모드 수신/FPS/USB 성공은 별도다. [상세 근거·보존/결합 단위·회귀 계획](UPSTREAM_OPENCV_MFC_REVIEW_20261024.md).

이번에는 원격 읽기와 로컬 검토 기록만 수행했다. 원격 코드를 제품 폴더로 가져오거나 pull/fetch/checkout/병합하지 않았다. 제품코드/사용자INI/펌웨어23파일의 검토 기록 전후 SHA256 동일, 기존 게시 checkout의 HEAD/dirty상태 동일. 빌드/시험·장비/COM·서버/DB/Pi·커밋/푸시 없음. 다음은 사용자 실제 반영 승인 전까지 검토 결과를 유지한다.

## 2026-10-24 19:42 KST — 우지훈 일괄 공유 예정·MFC 결합 기준

사용자가 Flask·서버(API)·MFC 최신 작업은 우지훈이 나중에 한 번에 푸시할 예정이라고 알렸다. 아직 올라오지 않은 변경을 미구현/누락으로 단정하지 않고 해당 공유본 수신 후 실제 브랜치·커밋·파일 차이를 확인한다. 앞선 기간 CSV의 API 지원 차이도 그때 함께 대조한다. 이번 안내는 즉시 게시·병합·Pi 이전 실행 승인이 아니다.

MFC는 현재 로컬 최종 통합본을 보존한 상태에서 새 공유본의 차이를 검토해 결합한다. 새 폴더 전체 덮어쓰기로 기존 Serial 단일 소유·STOP 우선·준비/복구·수동 제어·혼합 자동 인식·TOP/SIDE·CameraFresh·작업/저장/조회·환경/NC 연결을 잃지 않도록 한다. 새 MFC의 화면·추가 기능도 비교해 보존하고 중복/충돌은 연결부에서 조정한다. 핵심 프로토콜·안전·판정 정책 충돌은 임의 완화하지 않고 보고한다. 수신 후 관련 빌드·회귀 검증과 실제 실행 범위를 구분한다.

이번에는 본 현황·인계 기록만 갱신했다. 제품 코드/설정·빌드·Git 커밋/푸시/병합·서버/DB/Pi/장비 조작 없음.

## 2026-10-23 18:26 KST — 현재 카메라3대 지원 해상도 실제 조회

Windows PnP정상3대와DirectShow제공모드를프레임촬영없이조회했다. MJPEG최대:8Mega autofous webcamera3264×2448/15fps, QHD Webcam2592×1944/30fps, Global Shutter Camera1920×1200/약90fps. FHD는각각30/30/약90fps제공. 전체해상도·MJPEG/YUY2범위를기록했다. 이는지원모드이며3대동시실측FPS/실제화질성공은미검증.

현재MFC는3대640×480요청을그대로유지하며SIDE검사640×480제한도변경하지않았다. 장치명↔TOP/LEFT/RIGHT현재대응은미확정. 사진/카메라스트림수집·MFC/COM/장비/운영데이터/Git변경없음. [전체모드와현재설정관계](CAMERA_SUPPORTED_MODES_20261023.md).

## 2026-10-23 18:17 KST — 새 YOLO 모델만 별도 반입 / 현재 MFC는 기존 모델 유지

사용자 요청으로 홍석민 feature/yolo d8a7332의ONNX/PT 두파일만 integration/pc/assets/candidates/yolo_d8a7332_20261023/에반입했다. 데이터셋/학습코드/다른담당코드는통합하지않았다. 후보YAML·레시피목록·원본SHA/출처·사용안내를같이준비했다. 기존모델/default설정/Release·DebugINI등보호7파일전후SHA동일.

후보ModelVersion=YOLO26n-d8a7332-20261023-candidate, 별도레시피candidate-d8a7332로기존작업3과구분한다. 기존판정수치/qualified-v2규칙·혼합자동인식·MCU정책은유지한다. 구성/해시독립확인38개통과. 실제새모델추론/정확도시험·MFC설정전환/재실행·카메라/COM/구동·운영작업/DB·Git변경은하지않았다. 제품코드변경이없어새빌드는없다.

나중에회차종료후MFC를닫고ModelConfig/RecipeCatalog두설정을함께선택해재실행하며, 실제시험은후보작업토큰으로기록한다. 현재는기존모델로계속사용한다. [전환·복귀방법/파일/검증범위](YOLO_MODEL_SWITCH_20261023.md). 환경부저무음은이전대로미해결.

## 2026-10-23 18:11 KST — 홍석민 feature/yolo 새2커밋 읽기 검토

원격최신d8a7332(10/23 15:34 KST), 이전공통화afe6ff0이후홍석민커밋2개를확인했다. main은dd454dc유지. 실제964파일(수정4·추가960·삭제0): PT/ONNX·README/STATUS갱신, 사진/라벨480쌍추가. 현재600쌍=학습420/검증120/test60·원본160/증강440이며기존120쌍보존. 라벨형식/좌표600개검사통과·동일원본/동일이미지분할교차0.

새ONNX의4클래스·float32입력[1,3,640,640]/출력[1,8,8400]은현행추론형식과정적일치. 모델가중치도실제교체됐다. 다만MFC는고정assets/top_yolo_46fd595.onnx를사용해새best.onnx가자동적용되지않는다. 새모델추론/정확도비교/실물/자동연결은이번미실행, WORK_REPORT의12장성공은과거모델기록이다.

제품소스/실행설정/모델·COM/운영데이터·기존Git브랜치/원격은변경하지않았다. 격리조사캐시와본기록만작성. 부저무음문제는이전대로미해결. [새푸시전체변경·현재실행영향](YOLO_BRANCH_REVIEW_20261023.md).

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

# 현재 인계 — 최종 통합 공통 개발 기준 (2026-10-23)

먼저 [실제 수정할 소스 위치](SOURCE_LAYOUT.md) → [PROJECT_STATUS](../PROJECT_STATUS.md) → [루트 README](../README.md)를 읽는다. 현재 Mega 진입점은 `arduino/integration/main_aux_sorting/`, 실제 검사·촬영 묶음은 `vision/runtime/`이다. 이전 중복·독립 시험 코드는 `archive/standalone/`에 원문 보존했다. 기존 출처/시험 문서의 옛 경로는 당시 기록이다.

사용자가 경로 정리 후 main과 모든 작업 브랜치를 동일 파일 기준으로 맞추도록 승인했다. 팀원은 자기 로컬 변경을 보존하고 깨끗한 자기 브랜치에서 최신 원격을 받아 담당 부분의 수정·추가를 이어간다. 오래된 전체 폴더 복사나 reset/force를 사용하지 않는다. 기존 각 브랜치 커밋 이력은 유지한다. `arduino_test`는 이제 전체 통합본 기준이며 과거 최소 배포와 YOLO 독립 패키지는 이전 커밋에서 확인한다.

**최신:** 사용자 승인으로 현재 최종 통합본을 `feature/arduino`에 공유한다. main·담당자 브랜치 병합은 아직 하지 않는다. [PROJECT_STATUS](../PROJECT_STATUS.md)의 최상단 새 실물 결과 → [루트 README](../README.md)의 새 PC 빌드/현재 펌웨어/설정 → [쉬운 사용법](MFC_쉬운_사용설명서_20261023.md) 순서로 읽는다. 아래 과거 미업로드/실물 미실행/Git 금지는 해당 시점 이력이다.

이번 새 시험은 정상 카메라 정상 상자+DB8·Flask 사진까지 성공. 렌즈 누락 최초 PASS 오판(DB9), 재시험 DEFECT 저장(DB10)·서보3 고장에 따른 RIGHT 분류 실패다. 서보3 고장은 사용자 교차 대조 확인이며 보조 불량 시험은 보류했다. MCP4종은 이번에는 미실행. 원본/로컬 증거·운영 DB는 유지했고 게시물에는 실물 사진/outbox/DB/비밀/실행파일을 넣지 않는다. 현재 소스·검증과 물리 성공 범위를 구분한다.

새 PC의 표준 실행은 루트 README의 통합 빌드 후 EXE+기본 INI다. `*.local.ini`와 과거 편의 실행기 설정·현재 장비 flash/EEPROM 백업은 로컬에만 있으며 Git clone만으로 복원되지 않는다. 새 환경의 서버 주소/자격·영상 장치번호·실제 업로드 활성은 해당 환경에서 확인한다. 원본 보존 hash 검사는 기능 회귀와 별개의 로컬 원본 대조다.

[쉬운 설명서](MFC_쉬운_사용설명서_20261023.md) → [이번 통합 보고](UI_MCU_INTEGRATION_20261023.md) → [PROJECT_STATUS](../PROJECT_STATUS.md) 순서로 읽는다. 이 후보는 별도 소스 복제본이며 원본 통합 영역과 최신 ZIP을 덮어쓰지 않았다. 실제 COM/장비/운영 DB 시험은 하지 않았으며 기존 하드웨어 성공·S2/서보3 미해결 이력과 구분한다.

## 최신 후보 통합 완료 — 2026-10-23 00:01 KST

현재 새 영역은 `final-integration-latest-20261022`이며 기존 final-integration-20261022는 그대로 보존했다. [최신 팀원 통합 보고](LATEST_TEAM_INTEGRATION_20261022.md)와 [파일 목록](LATEST_TEAM_FILE_LIST_20261022.md)을 우선 읽는다.

원격 MFC4758be3은 기존 기준과 같아 FINAL-01~03·혼합 자동 인식/STOP/CameraFresh/작업·저장 연결을 보존했다. API965ead3·Flask4922017의97항목을 반영하고 Debug/Release/일반 MFC/API 빌드, 기존 회귀, 혼합4회차, 새 전용 MySQL/API/Flask 이력·CSV·통계·품질·PNG 대조를 통과했다. 원본636파일/Git 상태 불변, 운영 DB·Pi·COM/장비/펌웨어·Git 게시 변경 없음.

이번은 장비 없는 검증이다. 조민경 ZIP의 v0.2 ESTOP/DIRECT와 기존 v0.3 SIDE필수는 별도 승인할 펌웨어 결합 범위다. 현재 NC 입력/실제 펌웨어 미조회, 기존 서보3 라벨 배출 실패·S2 보정 보류·카메라 재연결 제한·MFC 알람 서버 동기화 미완성을 유지한다. 아래 실제 시험/준비 지시는 작성 시점 이력이며 자동 재개하지 않는다.

## 현재 이어갈 지점 — 라벨 불량 회차의 서보3 미동작 / 2026-10-22 23:14 KST

사용자가 실제 서보3 미동작/배출 실패를 보고했다. 이번은 DB 회차7: TOP 라벨 불량, 좌우 PASS, SAVED/DEFECT이며 앞선 핀 누락 회차6의 성공과 다르다. LABEL 경로는 LEFT/명령60도여서 END/중앙5도 유지 설명으로 이번 실패를 넘기지 않는다. 실제 축 피드백은 없으므로 명령 준비 완료/저장 성공은 실제 가이드 이동·배출 성공의 증거가 아니다.

사용자에게 현재 장비 정지 확인 및 서보의 중앙 유지/부분 이동·진동 등 관측을 요청했다. 추가 장비 조작·코드/펌웨어 변경 없음. 다음 회차를 시작하기 전에 이번 실패 원인을 분리 확인한다. 최신 상세는 실물 보고 STEP7 보완과 STATUS 참조. 앞선 렌즈 RIGHT/핀 끝단 성공은 그대로 보존한다.

후속 사용자 관측은 중앙 그대로/소리·진동 없음이다. 현재 통합 dispatch/MFC에는 보조 원본의 g1 단독 제어를 노출하지 않아 임의 단독 명령을 보내지 않았다. 기존 펌웨어 유지 상태에서 사용자 서보3 공급 전압 측정 대기이며 AI 장비 조작은 없다.

## 현재 이어갈 지점 — 사용자 직접 MFC 시험 / 렌즈·핀 불량 배출 확인 / 2026-10-22 23:10 KST

[최신 실물 기록](FINAL03_PRODUCT_INTEGRATION_20261022.md)와 [STATUS](../PROJECT_STATUS.md)를 읽는다. 렌즈 불량 RIGHT 상자 배출은 사용자 확인, 검사ID 2710edd0a28f4d70b8588884a93791d6/DB4 DEFECT 저장 확인이다. 최근 MCP 두 건은 DB5·6에 TOP PASS/LEFT 핀3·6 누락 판정/RIGHT PASS로 저장됐다. 사용자는 서보3 미동작 보고를 오인으로 정정하고 제대로 배출됐다고 확인했다. 최신 핀 불량의 역회전 끝단 배출 성공이며 두 건 모두의 물리 성공을 별도 확인한 것은 아니다.

현재 운영 방식은 사용자가 모든 MFC 버튼·복구·제품 투입을 직접 수행하고 AI가 로그·판정·DB 저장을 확인하는 방식이다. AI가 장비 명령/버튼/COM을 대신 조작하지 않는다. 23:07 MFC 읽기는 LIVE/IDLE·새 세션 확인1·HOME1/2=1/1·3카메라 수신·두 벨트 정지 출력이었다. PIN END는 가이드 중앙5도/역회전이며 이미 중앙이면 추가 회전이 없을 수 있다. 물리 서보 각도는 미계측이다.

다음은 사용자 선택의 라벨 불량·복수 불량·HOLD 시험 결과 확인. 새 품질/저장 정책을 임의 확정하지 않는다. 기존 정상 MCP 배출 보정 보류와 렌즈·핀 신규 이미지의 상세 대조 미완료를 유지한다. 코드·설정·펌웨어·Git 게시 변경 없음. 아래 정지점은 당시 이력이다.

## 현재 이어갈 지점 — 정상2종 저장·조회 완료 / MCP 실제 배출 보정 보류 / 2026-10-22 22:35 KST

[실물 보고 저장 복구 절](FINAL03_PRODUCT_INTEGRATION_20261022.md) → [STATUS](../PROJECT_STATUS.md)를 읽는다. 같은 카메라 원본의 승인된 재전송이201 SAVED·DB 회차2/PASS로 성공했다. API/Flask의 작업3·실제 검사ID·TOP 이미지 바이트/해시 일치, 실제 MFC DB 회차2/정상·이미지 수신/디코딩 완료 확인. 최초 MFC 자동 전송 실패와 이 일회성 재전송 성공을 구분하며 기존 혼합4회차는 재전송하지 않았다.

다음 회차 준비 중 STOPPED를 확인해 별도 승인된 기존 복구를 수행한 뒤, 새 MCP의 TOP/좌우 PASS·DB 회차3 자동 SAVED·작업/검사ID/이미지3장 연결까지 성공했다. MFC의 DB 회차3·이미지3장 수신/디코딩과 API/Flask 원본 바이트/해시 일치를 확인했다. 사용자는 이번 MCP의 실제 상자 배출은 아슬아슬하게 실패했고 ms 조정은 나중에 하도록 지시했다. 품질 PASS/저장 성공과 실제 배출 실패를 구분하며 보정은 보류한다.

마지막 MFC 실제 관측은 LIVE·STOPPED·메인/보조 정지 출력·START 비활성이다. 추가 복구/회차 정리/구동 없음. 원본/영수증은 build/final03-live-store/outbox/completed의 두 UUID 폴더에 있고 pending0건이다. 카메라는 승인 원본 재전송으로 복구, MCP는 MFC 자동 전송 성공이다. 기존 혼합4회차 성공을 덮어쓰지 않고 이번 반복의 배출 실패를 추가 기록한다. 다음 실물 불량/HOLD·STOP 시험은 장비 비움/현재 상태와 해당 승인 범위를 확인해 진행한다. MCU/타이밍/알고리즘·Git 게시 변경 없음.

## 현재 이어갈 지점 — 저장용 운전 준비 완료 / 2026-10-22 21:58 KST

정상 혼합4회차 성공 후 사용자가 새 카메라/MCP 각1회차의 실제 DB 저장·조회 시험을 승인했다. 기존4회차 재전송 없음. 기존 회차 CLEAR/IDLE/BENCH 후, 사용자 구동 전원 분리 상태에서 새 저장 설정으로 MFC를 직접 재실행했다. 자동 종료/재실행 요청은 도구 검토가 차단했고 구체 사유는 미제공이다. 에이전트가 이를 우회 실행하지 않았다.

현재 새 MFC PID22124, API/COM4 최신 상태, 세션 PCC5F9A080C1EE4A 확인1·준비1, 작업3/MIXED_AUTO RUNNING·3카메라 수신 확인. 사용자 외부 전원 연결/간섭/카메라 준비 확인 후 기존 HOME1→HOME2→LIVE 수행, HOME1/2=1/1·IDLE/LIVE·START 활성 확인. 지금은 사용자 START/새 정상 카메라 투입 결과 대기다. 카메라 다음에는 비움 확인/CLEAR 후 새 MCP 저장을 진행한다. 아직 새 검사·운영 검사 저장은 없다. 저장 INI와 outbox는 로컬 전용으로 이전 설정·4회차 근거를 보존한다. [실물 보고 STEP6 보완](FINAL03_PRODUCT_INTEGRATION_20261022.md) → [STATUS](../PROJECT_STATUS.md).

## 현재 실제 통합 결과 — 2026-10-22 21:40 KST

[정상 혼합4회차 실물 보고](FINAL03_PRODUCT_INTEGRATION_20261022.md) → [STATUS](../PROJECT_STATUS.md)를 먼저 읽는다. 같은 작업3/MIXED_AUTO@qualified-v2·세션에서 카메라→MCP→카메라→MCP의 실제 AI 검사·각 정상 상자 배출·서보 복귀를 확인했다. 카메라 TOP PASS, MCP TOP/LEFT/RIGHT PASS. 실제 근거와 사용자 물리 관측을 구분해 기록했다. 기존 개별 시험이나 기본 설정을 다시 요구하지 않는다.

현재 마지막 WAIT_CLEAR·LIVE·메인/보조 정지 출력으로 유지. ApiEnabled0이므로4회차의 DB 저장은 하지 않았다. 다음은 사용자 승인 후 같은 작업3의 새 실제 검사 저장→반환 DB 회차ID로 MFC/Flask·이미지 조회다. 운영 API·DB 연결/작업3 및 Pi Flask 기존 조회는21:39:51에200 확인했다. 새 회차 저장/이미지 검증은 별도다. 소스/설정·Arduino·원본·Git 게시 변경 없음. 아래는 과거 시점 이력이다.

## 현재 실제 통합 결과 — 2026-10-22 18:40 KST

[STEP 1~2 보고 J~K절](FINAL03_STEP12_LIVE_20261022.md)→[STATUS](../PROJECT_STATUS.md)를 먼저 읽는다. 팀원 ESTOP 시험 펌웨어 잔류를 사용자 지시로 기존 v0.3 복원 업로드/실제STATUS 확인까지 해결했다. 최종 MFC 외부SESSION확인1·준비1·IDLE/BENCH·3카메라 수신을10초간 직접 확인했다. 기본 설정을 반복하지 않는다.

현재 차단은 운영 API가 응답하지 않아 작업3 최신 바인딩이 만료된 것이다. 작업3 생성/RUNNING은18:07 완료했지만 현재 상태는 확인 불가. 서버 복구 시 같은 작업3 조회 후 별도 승인 정상 카메라1개 실제 공정으로 간다. HOME/LIVE/START·새 검사/배출·운영 검사 저장·Git 게시 없음. MFC 소스/설정·원본·기존 로컬 미커밋 보존.

## 최신 실물 화면·복구 승인 — 2026-10-22 18:21 KST

화면에서 BENCH·STOPPED/준비정보1·SESSION 확인0 확인. TOP/LEFT 수신·RIGHT 미연결. 현재 비움 확인→복구 승인→회차 정리→IDLE→SESSION의 추가 승인을 받고 사용자 조작 결과 대기다. [실제 보고 I절](FINAL03_STEP12_LIVE_20261022.md)→[STATUS](../PROJECT_STATUS.md). 코드 변경/새 구동·HOME/START·업로드/Git 게시 없음. 기존 완료 개별 시험을 반복하지 않는다.

## 현재 MCU 상태 확인 — 2026-10-22 18:16 KST

사용자 MFC에서 STOPPED·SESSION 확인0 보고. SESSION의 IDLE 조건 때문에 등록이 막힘을 확인했지만 정지 원인·나머지 조건은 미확인이다. [STEP 1~2 보고 H절](FINAL03_STEP12_LIVE_20261022.md)를 읽는다. 다음은 현재 점검·설정 전체 표시 확인 후 최소 복구 계획/필요 승인이다. 기존 개별 시험 반복·무단 리셋/복구/코드 수정은 하지 않는다. 운영 작업3 전환은 성공했고 검사 저장·구동은 미실행이다.

## 현재 차단 확인 — 2026-10-22 18:14 KST

운영 작업3 MIXED_AUTO RUNNING 전환 성공 후 사용자 MFC 상태 수신 확인, SESSION 버튼 비활성 보고. 현재 MCU STATE/MODE/준비값을 요청했으며 세션 접수/장비 준비는 미완료다. [STEP 1~2 보고 G절](FINAL03_STEP12_LIVE_20261022.md)→[STATUS](../PROJECT_STATUS.md). 관련 세션/STATUS 코드 전후 동일 확인은 원인 배제를 위한 일부 근거이며 전체 정상 판정이 아니다. 소스·설정·장비·Git을 추가 변경하지 않았다.

## 최신 실제 검증 — 2026-10-22 18:10 KST

사용자 승인 운영 전환 성공: 작업2 COMPLETED, 새 작업3 MIXED_AUTO@qualified-v2 RUNNING. 기존 최신 검사 응답은 유지됐고 신규 검사 POST는 없다. 최신 MFC 실행 후, 승인된 COM4·SESSION 비구동 시험의 사용자 화면 결과 대기다. [STEP 1~2 보고 F절](FINAL03_STEP12_LIVE_20261022.md) → [STATUS](../PROJECT_STATUS.md)를 읽는다. HOME/START/구동·Git 게시 금지 유지. 아래 승인 대기/미실행 문구는 당시 기록이다.

## 최신 실제 통합 준비 — 2026-10-22 18:06 KST

[STEP 1~2 운영/통신 보고](FINAL03_STEP12_LIVE_20261022.md) → [PROJECT_STATUS](../PROJECT_STATUS.md)를 먼저 읽는다. API-PC SSH 재연결 후 DB health/current200 복구, 현재 카메라 작업2 RUNNING을 확인했다. 혼합 작업 전환 POST는 사용자 승인 대기이며 실제 COM은 열지 않았다. 최신 EXE/설정과 ApiEnabled0의 검사 업로드 전용 의미를 대조했다. 실제 구동/검사 저장·코드 변경·Git 게시는 하지 않았으며 아래는 이전 완료 이력이다.

## 최신 집 인계 — 혼합 자동 인식 복구 완료 (2026-10-22)

먼저 [혼합 복구 보고](MIXED_AUTO_RESTORE_20261022.md) → [PROJECT_STATUS](../PROJECT_STATUS.md) → [변경 파일·해시](MIXED_AUTO_SOURCES_20261022.json)를 읽는다. 현재 영역은 codex/final-integration / 4758be3 기준 로컬 미커밋 통합이다. 아래 이전 준비/단일 품종 선택 안내를 최신 기준으로 사용하지 않는다.

- MFC 기존 작업 화면의 기본은 혼합 자동 인식/MIXED_AUTO@qualified-v2다. 실제 제품은 TOP YOLO가 결정하고 기존 CAM_TOP 또는 MCP_TOP_SIDE 기준을 자동 선택한다. 두 품종을 번갈아 처리해도 작업·레시피 재선택 없음.
- 같은 작업·세션 4회차 모의 흐름과 실제 전용 로컬 API/MySQL 저장·MFC/Flask 이미지 조회가 통과했다. Debug/Release 및 기존 운전·STOP·화면·비전 회귀 통과. 상세 개수/로그는 보고서 참조.
- 실제 제품 혼합 운전은 이번에 하지 않았다. 운영 CAM 작업2는 보존했고 MCP 저장 차단. 재개 시 사용자 승인으로 기존 작업 종료/새 혼합 작업 등록이 필요하며 ID는 서버 반환값만 사용한다.
- MCU v0.3과 기존 완료 실물 시험을 보존한다. 회차 비움 확인/CLEAR/새 START를 없애지 않았다. 새 COM·HOME·START·카메라 개방·운영 저장·펌웨어·Git 게시는 하지 않음.
- 라벨 DEFECT+SIDE HOLD는 미확정 최종 정책이다. 배출/원본 원인은 유지하고 최종 저장은 보류하며 로컬 근거를 남긴다. 자동 재전송/다른 작업 재귀속은 없다.
- 현재는 문서에 정리한 실물 재개 조건을 확인할 단계다. 기존 개별 시험부터 반복하거나 소프트웨어 수정을 임의로 계속하지 않는다.

## 지금 읽을 기준 — STEP 1 준비 표시 실물 확인 완료 (2026-10-22 15:09 KST)

사용자 ‘이상 무’로 수정 후 준비정보·버튼 안정성을 확인함. [보고15절](FINAL03_REPORT_20261022.md)→[현재상태](../PROJECT_STATUS.md)가 최신. 정확한 계측 시간/원문 로그는 없음. API는 health200/current404(활성 작업 없음). 다음은 MFC API 연결과 작업·레시피 확인이며, 작업 생성/구동은 각 단계 별도 승인으로 진행. 이미 완료한 Arduino/카메라 시험을 반복하지 않음. Git/소스 변경 없음.

## 지금 이어서 읽을 기준 — FINAL-03 STEP 1 STATUS 보완 완료

갱신: 2026-10-22 15:04 KST. [보고14절](FINAL03_REPORT_20261022.md) → [PROJECT_STATUS](../PROJECT_STATUS.md) → [양승희 검토 초안](FINAL03_STATUS_REVIEW_DRAFT.md).

사용자 최소 수정 승인/MFC 종료 후 CDataManager 두 소스만 변경함. STATUS 조립 중 동일 문맥의 유효한 이전 준비정보를 유지하고 완전 보고를 한 번에 적용함. 실제 변화/오류/STOP/세션·세대 변경과 기존3초 만료는 차단 유지함. Debug/Release·신규 STATUS401 및 운전113/작업46/카메라44/PC43·MFC111·UI41 회귀 통과.

실제 SESSION 확인1은 수정 전 관측 이력이며 수정 후 깜빡임 해소는 아직 확인 전. 사용자가 새 Release를 같은 카메라 INI로 실행해 COM4/세션 표시만 확인하면 됨. HOME/LIVE/START·구동·운영 쓰기·펌웨어·Git 게시 금지 유지. 이번 검증은 실제 장치 개방 없이 수행함. 아래는 과거 시점 이력.

## 지금 이어서 읽을 기준 — FINAL-03 STEP 1 수신 조립 보완 승인 대기

갱신: 2026-10-22 14:44 KST. [현재 조사 13절](FINAL03_REPORT_20261022.md) → [PROJECT_STATUS](../PROJECT_STATUS.md)를 먼저 읽는다.

사용자가 최종 MFC의 실제 SESSION 확인1을 보고했다. HOME0/0은 미실행 상태다. 준비정보/준비 버튼이 주기적으로 깜빡여 다음 구동을 중단했다. STATUS 헤더에서 준비 상태를 지우고 마지막 줄에서 복원하는 경로를 MemoryChannel로 재현했다. 제품 소스는 수정하지 않았고 CDataManager.h/.cpp 임시 조립/원자 반영·기존 만료/오류 차단 유지의 최소 수정안 승인을 기다린다. 실제 약4초 간격의 원문 로그는 없다.

기존 COM/센서/STOP 개별 시험을 반복하지 않는다. Arduino·비전 알고리즘·운영 DB·원본·로컬 미커밋 통합 보존 유지. HOME/LIVE/START·구동·운영 쓰기·Git 게시는 아직 금지다.

아래는 이전 단계 이력이다.

## 지금 이어서 읽을 기준 — FINAL-03 STEP 0-1 기본 카메라 검증 종료

갱신: 2026-10-22 14:28 KST. [실물 결과 11절](FINAL03_REPORT_20261022.md) → [PROJECT_STATUS](../PROJECT_STATUS.md)를 먼저 읽는다.

- 사용자가 최종 MFC를 직접 실행하여 TOP0/LEFT1/RIGHT2의 실제 역할·움직임·프레임 증가,3대 수신 중·MCU 미연결 시 START 비활성을 확인.3대 각각 USB 분리 시 미연결 전환도 확인했다.
- USB 재연결 자동 복구는 되지 않으며 사용자 지시로 보완 보류. MFC 재실행으로 운영하되 이번 재시작 복구 성공·정확한2초 만료 계측까지 성공으로 쓰지 않는다.
- 로컬 INI는 integration/pc/config/mfc.final03-camera.local.ini(Git 제외), MOBLE_PIPELINE_CONFIG 지정 필요. ApiEnabled0, 운영 작업/검사 쓰기 없음. 이번 실물 단계에 제품 소스 수정/빌드/회귀 추가 없음.
- 카메라 단계는 여기서 마친다. STEP 1 Mega COM/SESSION은 별도 승인·직전 점유/포트/비구동 확인 후 진행. HOME/START/구동·펌웨어·운영 쓰기·Git 게시는 금지 유지. 완료한 개별 시험을 반복하지 않는다.

아래는 이전 단계 이력이다.

## 지금 이어서 읽을 기준 — FINAL-03 최소 보완 완료

갱신: 2026-10-22 14:05 KST. [FINAL03 보고 8절](FINAL03_REPORT_20261022.md) → [PROJECT_STATUS](../PROJECT_STATUS.md) → [이번 변경·해시](FINAL03_SOURCES.json).

사용자 승인 최소 보완으로 기존 CameraFrames의 실제 프레임/순번/수신 시각을 MFC 준비 상태에 연결했다. 제품 소스6개·새 시험2개, Debug/Release·장비 없는 회귀 통과. 실제 카메라·COM·HOME/START·구동은 미실행이다. 원본 담당 영역·Arduino v0.3·모델/검사 알고리즘·API/DB 계약·로컬 미커밋 통합 방침을 유지한다.

서버192.168.0.101:5000는 다시 응답하고 MySQL SELECT1 확인. current404 NO_RUNNING_WORK_ORDER로 실제 작업은 없다. 작업 생성/운영 쓰기·live 설정 실행·장비 조작은 별도 승인. Mega는 이 PC 사용 가능이라고 사용자가 확인했으며 현재 전원/제품/정지 수단은 확인 전이다. 기존 개별 시험을 처음부터 반복하지 않는다.

아래는 이전 단계 이력이다.

## 지금 이어서 읽을 기준 — FINAL-02.5 완료

갱신: 2026-10-22 12:36 KST

[FINAL025 보고](FINAL025_REPORT_20261022.md) → [PROJECT_STATUS](../PROJECT_STATUS.md) → [변경·해시](FINAL025_SOURCES.json)를 읽는다. 현재 최종 로컬 영역 codex/final-integration/4758be3. 사용자 승인으로 기존 계약의 실제 작업·레시피 대응과 저장 연결을 완료했다.

- 실제 완료: 기존 MFC 작업 시작/종료·조회 → 기존 WorkOrders HTTP 연결, 실제 서버 작업 ID/상태, 승인된 로컬 품종·레시피 대응, START 제한, TOP/SIDE 회차별 ID 고정·저장/영수증/로컬 추적.
- 유지: FINAL-01 서버/저장·특정 회차 조회, FINAL-02 단일 Serial/MCU FSM·SESSION/HOME/LIVE/START/PING/STOP/복구, YOLO/OpenCV·카메라/알람 기능.
- 검증: MFC Debug/Release x64·일반 Release·API Release 빌드 성공. 새 작업 단위46/실제 로컬 API·DB87(단위포함), 오류 Mock HTTP11, 실제 숨김 작업 UI10, 기존 MFC111·UI41·PC43/구성·운전113, 저장 옵션PC48/MFC123·Flask/이미지23·신규 교차 조회5/로컬 추적3 통과. 포함 관계 합산 금지.
- 미실행: 실제 Mega/COM·실카메라·컨베이어/서보·펌웨어 업로드·운영 API/MySQL/Pi 쓰기·Git stage/commit/push/PR/병합. Mega는 다른 사람이 사용 중.
- 남은 계약 범위: 서버 recipe catalog/품종 필드·목표/완료 수량·취소 API는 없음. 승인된 로컬 ID@version 대응을 사용하고 없는 기능을 완료로 기록하지 않음.
- 다음: 사용자 검토 후 장비 사용 가능/별도 지시 시 FINAL-03 실제 제품 통합 검증. 기존 Arduino·카메라 개별 시험 반복 안 함. FINAL-01~05 로컬 미커밋 통합 유지.

[담당 검토 초안](FINAL025_REVIEW_DRAFT.md)은 아직 보내지 않았다. 과거의 실제 작업 API 미연결/가짜 INI ID 안내는 이전 시점 이력이다.

## 지금 이어서 읽을 기준 — FINAL-02 소프트웨어 완료

갱신: 2026-10-22 11:07 KST.

1. [FINAL-02 보고](FINAL02_REPORT_20261022.md) → [현재 STATUS](../PROJECT_STATUS.md) → [변경 함수/해시](FINAL02_CHANGE_INDEX.md) 순으로 확인한다.
2. 최종 영역 `final-integration-20261022` / `codex/final-integration` / HEAD `4758be3`. FINAL-01 결합에 이어 실제 v0.3 운전 명령 연결·장비 없는 검증까지 완료했다.
3. Mega는 현재 다른 사람이 사용 중이다. 실제 COM 연결·장비 조작·펌웨어 업로드·운영 저장·FINAL-03은 미실행이며 별도 지시를 기다린다. 이전 Arduino·카메라 개별 성공을 원리 시험 전으로 되돌리지 않는다.
4. 실제 START 전 기존 API 활성 작업·레시피 바인딩이 필요하다. 준비/작업/영상 제한을 제거하지 않았다. 모의 START 성공과 실제 전체 시연 준비는 다르다.
5. 정상 메인 완료는 작업자 확인 후 CLEAR, 보조 완료는 VERIFYEMPTY→CLEAR, 취소 복구는 필요 시 BENCH→VERIFYEMPTY→RESUME→CLEAR. 상세 MCU 허용 조건은 [실제 계약](FINAL02_PROTOCOL_V03.md) 참조. 이 문서만 보고 실제 명령을 자동 실행하지 않는다.
6. [양승희 전달 초안](FINAL02_REVIEW_DRAFT.md)은 아직 발송하지 않았다. 원본과 담당 브랜치 보존. FINAL-01~05 미커밋 로컬 통합을 유지하고 사용자 최종 승인 전 Git 게시 금지.

아래는 과거 인계 이력이다.

## 지금 이어서 읽을 기준 — FINAL-01 완료

1. [FINAL01_REPORT_20261022.md](FINAL01_REPORT_20261022.md)를 먼저 읽고 [PROJECT_STATUS.md](../PROJECT_STATUS.md)와 대조한다.
2. 소스 기준은 최신 MFC `4758be3`에서 만든 `codex/final-integration` 로컬 worktree다. 전체 출처·원본 해시는 [FINAL01_SOURCES.json](FINAL01_SOURCES.json)에 있다.
3. FINAL-01의 결합·장비 없는 검증은 완료했다. FINAL-02의 실제 운전 명령 연결은 승인 대기다. 사용자 지시 없이 이어서 구현·COM·구동·운영 저장하지 않는다.
4. Arduino 실물 시험은 담당자 인계와 사용자 관측을 이어받는다. v0.3은 이미 업로드·설정 확인됐다. 카메라 TOP0/LEFT1/RIGHT2·정상 TOP/SIDE·동시60회/재열기 기록도 기존 증거다. 개별 시험을 처음부터 다시 시키지 않는다.
5. FINAL-01~05는 로컬에서 미커밋으로 유지한다. 최종 검증과 사용자 명시 승인 전 commit/push/PR/main 반영 금지다.

아래는 보존한 과거 인계 이력이다. 현재 다음 단계보다 우선하지 않는다.

# 집에서 이어서 작업할 때 먼저 읽을 문서

## 먼저 읽을 최신 MFC 공유 내용 — 2026-10-22

양승희 최신417589f의 화면·작업/알람 관리와 기존 PC 비전·모의 Serial 연결을 결합했다. PC 모드에서 검사 소유권과 currentInspection을 통일해 실제 PASS/검사 ID/사진 표시, UNKNOWN/HOLD와 실행 오류 구분을 수정했다. 기본 MFC 기능과 STOP/회차 제한을 유지하고 통합은 명시 설정으로만 활성화한다. 현재 공유 대상은 feature/mfc이며 main 병합과 실제 장비/운영 서버 검증은 수행하지 않았다.

[파일별 수정·검증/미검증](MFC_INTEGRATION_FIX_20261022.md) → [MFC 작업 보고](../mfc/WORK_REPORT.md) → [빌드·모의 검증](../integration/pc/README.md)

검증은 장비 없는 빌드/모의 시험이며 실제 COM·카메라·서버/API·DB·Pi·모터/서보·업로드는 미실행이다. 아래 과거의 미연결/미공유 기록은 작성 시점의 이력이며 이번 수정 범위는 위 보고를 따른다.

## 양승희 MFC 인계 버전부터 확인 — 2026-10-21 10:54 KST

[양승희 MFC 작업요청](양승희_MFC_작업요청_20261021.md) → [현재 STATUS](../PROJECT_STATUS.md) → [통합 변경/실물 시험 기록](INTEGRATION_CHANGELOG.md) 순서로 읽는다. 이 문서와 함께 제공되는 INT-01 수정본은 기존 main5095e91에 실제 COM/상태·센서/검사 요청 수신·우선 STOP과 기존 화면 표시를 연결했다. 실제 AUTO/MANUAL·AI 결과 송신은 후속이다.

사용자가 feature/mfc에 코드/문서 commit·push를 명시 승인했다. main 병합·다른 feature 게시·별도 비전 시험본 게시·구동/업로드는 이번 범위가 아니다. 실제 공유 커밋은 feature/mfc 이력과 팀장 보고로 확인한다. 사용자 USB 시험의 재연결 실패는 최종 정상 보고와 함께 보존하며, 현 이슈를 다음 개발의 필수 선행 해결로 삼지 않는 방침이다. 아래 이전 미커밋/게시 금지는 당시 이력이다.

## INT-01 비구동 USB 실물 결과·재연결 재시험 정상 — 2026-10-21 10:32 KST

[현재 시험 결과·양승희 전달 보고](INTEGRATION_CHANGELOG.md)를 먼저 읽는다. USB-00~08은 통과했다. USB-09는 처음에 STOP 후 재연결에서 상태 미수신/추가 STOP 기한 초과가 있었고, 이후 COM4 재선택 후 회복 및 STOP→해제→재연결도 정상이라는 사용자 보고를 받았다. **재시험 정상과 초기 실패 이력을 함께 보존하며, COM4 재선택이 근본 해결이라고 확정하지 않는다.**

이번 실물 시험 중 코드/펌웨어를 수정하거나 업로드·커밋·푸시·PR·병합을 하지 않았다. 원본620줄·담당 코드·미커밋 통합 작업을 보존했다. 재발 시 원시 송수신/포트 선택·연결 세대 진단 보완을 검토할 수 있지만 소스 변경 전 사용자 승인이 필요하다. 실제 구동·AI·전체 AUTO·실물 STOP 경합/물리 정지는 미검증이다. 새 진단 코드나 다음 통합을 시작하지 않고 다음 지시를 기다린다. 아래 미시험/사용자 시작 대기 문구는 과거 이력이다.

## INT-01 표시 보완 완료·사용자 실물 시작 대기 — 2026-10-21 02:50 KST

[통합 변경 기록](INTEGRATION_CHANGELOG.md) 최상단의 승인3파일 보완 결과를 먼저 읽는다. TOP/SIDE·요청/송신/HALT를 표시하고 주기 조회와 마지막 STOP 기록을 분리했다. 과거 HALT와 현재 MCU 보고를 구분한다. Debug/Release·숨김UI/조회74 assertion·기존 통신94개·MCU96그룹 통과다. 포트/센서/STOP 실물 시험은 아직 하지 않았다. 사용자 시작 지시 전에는 연결·구동을 하지 않으며 추가 코드 개선을 반복하지 않는다. 누적21파일은 미커밋/미푸시이고 기존620줄·담당 작업물·refs는 보존했다.

## 먼저 읽을 현재 로컬 통합 결과 — 2026-10-21 02:19 KST

[통합 변경 기록](INTEGRATION_CHANGELOG.md)과 [현재 STATUS](../PROJECT_STATUS.md)를 먼저 읽는다. 사용자 승인으로 main5095e91에서 codex/integration-main-mega 하나를 만든 별도 작업 폴더다. 기존 미승인620줄은 원 폴더/보존 사본에 유지하고 이번 통신본에 가져오지 않았다.

MFC 실제 COM 코드·상태/INSPECT 수신·우선 STOP만 구현했다. Debug/Release x64·모의94개(API파서7예시 포함)·기존MCU96그룹 통과다. 실제 COM/UI/장비/AI/서버 시험은 하지 않았다. Mega는 장치 목록에서 현재COM4이며 앞선 미식별은 전원/USB 미연결이었다는 사용자 확인이다.

기존 Arduino·정상 경로 교정값·YOLO/SIDE·보조·서버를 수정하지 않았다. 실행 가능한 송신은 STATUS/HELP/정지뿐이며 START/검사 결과 송신·자동 재개는 미지원이다. 실제 COM 열기는 사용자 시험 시작 후에만 진행한다. 현재 모든 변경은 로컬 미커밋이며 GitHub main에 새 결과가 올라간 상태가 아니다. 양승희 전달문과 실제 시험 순서도 변경 기록에 포함했다.

## 조민경 보조 단독 시험·함수 연결 준비본를 이어볼 때 — 2026-10-20 21:22 KST

ZIP원본4파일을별도보조시험폴더로공유한다. Mega/Uno·호스트15그룹근거이며 현재main성공본을대체하지않는다. 초기화/중복함수/실패반환을정리해최종한Mega펌웨어로합치는작업은후속이다. 실제main반영상태는공유PR을확인한다. [통합 후속 작업](INTEGRATION_FOLLOWUPS.md)에서다음연결과미정정책을먼저읽고 [현재STATUS](../PROJECT_STATUS.md)와대조한다. 아래이전시점의미제출/미검증이력을최신구현전체에적용하지않는다.

## 김승환 Flask 조회 웹·DB 자료를 이어볼 때 — 2026-10-20 21:20 KST

ASP.NET API만 사용하는 조회 웹·기존MySQL자료를 공유한다. 담당자Pi조회/브라우저성공 보고와 독립 구문검증을 구분하며 전체목록/통계/알림·저장/사진은후속이다. 실제main반영상태는공유PR을확인한다. [통합 후속 작업](INTEGRATION_FOLLOWUPS.md)에서다음연결과미정정책을먼저읽고 [현재STATUS](../PROJECT_STATUS.md)와대조한다. 아래이전시점의미제출/미검증이력을최신구현전체에적용하지않는다.

## 양승희 MFC API 조회 화면를 이어볼 때 — 2026-10-20 21:18 KST

API 검사/3이미지 조회 화면을 공유한다. 원본 Debug/Release·계약7건 근거를 유지하며 실제Serial은미구현, pending중STOP거부는실장비연결전수정필수다. 실제main반영상태는공유PR을확인한다. [통합 후속 작업](INTEGRATION_FOLLOWUPS.md)에서다음연결과미정정책을먼저읽고 [현재STATUS](../PROJECT_STATUS.md)와대조한다. 아래이전시점의미제출/미검증이력을최신구현전체에적용하지않는다.

## 우지훈 OpenCV·촬영·ASP.NET API를 이어볼 때 — 2026-10-20 21:14 KST

C++ 촬영/SIDE 검사·ASP.NET 조회/검증 API를 공유한다. 실제 YOLO 콜백·MCU 회차·저장/이미지·Pi 배포는 후속이며 새 로컬 결과 헤더는 제출되지 않았다. 실제main반영상태는공유PR을확인한다. [통합 후속 작업](INTEGRATION_FOLLOWUPS.md)에서다음연결과미정정책을먼저읽고 [현재STATUS](../PROJECT_STATUS.md)와대조한다. 아래이전시점의미제출/미검증이력을최신구현전체에적용하지않는다.

## YOLO 통합본을 GitHub에서 이어볼 때 — 2026-10-20 19:05 KST

[공유 PR #5](https://github.com/smlee11-hash/Moble-2nd-Team-Project/pull/5)에서 실제 main 반영 상태/병합 커밋을 확인하고 [TOP 공동 작업 보고](../vision/top_yolo/WORK_REPORT.md)를 읽는다. 모델·데이터·수동 C++ 예제를 공유하며 자동 연결은 명시한 후속 작업이다. 기존 [Arduino 정상2종 기준](../arduino/WORK_REPORT.md)과 두 담당의 작업 기록을 함께 보존했다. 원본 feature/yolo에는 쓰지 않고 통합 브랜치에서 제출했다. 아래 이력의 미공유/미구현 설명을 현재 공유 범위 전체의 상태로 읽지 않는다.

## TOP YOLO 독립 검사 예제 통합 — 2026-10-20 19:01 KST

검토한44eb2e2의 모델·데이터·수동 C++ 검사 예제를 공유한다. [TOP 작업 보고](../vision/top_yolo/WORK_REPORT.md)에 독립 빌드/저장 사진12장 결과와 사진 입력·회차 결과·공통 카메라·이미지 보존 후속 작업을 남겼다. 기존 [Arduino 정상2종](../arduino/WORK_REPORT.md)은 유지한다. 원본 feature/yolo와 다른 feature는 변경하지 않으며 실제 main 반영은 공유 PR을 기준으로 확인한다.

## GitHub에서 본인 Arduino 작업을 이어갈 때 — 2026-10-20 17:43 KST

[공유 PR #4](https://github.com/smlee11-hash/Moble-2nd-Team-Project/pull/4)에서 실제 병합 상태와 최종 main 커밋을 확인한 뒤 [이성민 Arduino 작업 보고](../arduino/WORK_REPORT.md) → [PROJECT_STATUS](../PROJECT_STATUS.md)를 읽는다. 본인19파일은 feature/arduino에 커밋·푸시했으며 이 문서는 해당 PR에 포함된다. main_sorting_test v1.4의 정상2경로 사용자 확인, 670/900/2500ms·PWM128·FILTER5ms·S1/S2 각도와96그룹 검증을 인계한다. 실제 AI/MFC/보조/DB 전체 통합은 별도다. 아래 과거 로컬전용/미푸시/미검증 문구를 현재 정상2경로 확인 상태로 되돌려 읽지 않는다. 다른 담당 feature는 이번 공유에서 변경하지 않는다.

## 이성민 작업을 이어받을 때 — 2026-10-20 17:33 KST

현재 성공본은 main_sorting_test v1.4다. [Arduino 작업 보고](../arduino/WORK_REPORT.md)에서 정상2종 재현·핀/시간·검사 요청 접점·남은 통합 작업을 먼저 확인한다. Arduino README와 벤치 README도 최신 결과 중심으로 정리했다. .ino는 현장 성공 보고 후 변경하지 않았으며 기존96그룹/Mega 검증본과 일치한다. 이번 정리는 로컬 준비이고 아직 커밋·푸시·PR·main 병합을 하지 않았다.

## 최신 실물 결과 — 2026-10-20 17:20 KST

사용자가 메인 정상품 두 경로(카메라 TOP→S1, MCP TOP→SIDE→추가2500ms→S2)의 START/정상 판정 입력 벤치 시험이 모두 잘 동작했다고 확인했다. 상세는 PROJECT_STATUS.md와 HARDWARE_TEST_LOG.md의 최신 절을 읽는다. 이전 수동 교정 이력과 구분하며 두 정상품을 다시 시험 전 상태로 되돌리지 않는다. 실제 AI/MFC/불량·HOLD 보조/DB 전체 통합과 반복 성능은 별도다. 이번 기록은 로컬 문서에만 반영했고 커밋·푸시는 하지 않았다.

## 로컬 최신 보완 — 2026-10-20 17:11 KST

main_sorting_test v1.4에 센서 감지/CLEAR 필터 통일과 START 조건별 진단을 반영했다. 현재 FILTER5ms·빈 상태100ms이며 과거 FILTER1ms 실물 이력은 보존한다. Mega 컴파일·호스트96그룹만 완료했고 업로드/실물 반복·Git 커밋/푸시는 미수행이다. 집에서 GitHub를 볼 때 이 로컬 수정이 이미 반영됐다고 가정하지 않는다. 상세는 PROJECT_STATUS와 메인 시험 README를 확인한다.

## 로컬 코드 갱신 v1.3 — 2026-10-20 16:50 KST

메인 시험의 초기값을 코드 상단 USER SETTINGS로 옮겼다. HOME1/HOME2 → 준비 확인 → START로 BENCH 정상 시험을 수행하며 SET/SESSION 재입력을 생략한다. [STATUS](../PROJECT_STATUS.md)와 팀 main_sorting_test 사용법을 확인한다. Mega/호스트86그룹만 검증했고 새 펌웨어 실물/원격 반영은 하지 않았다. 앞선 교정값/수거 확인은 유지한다.

## 로컬 최신 현장값 — 2026-10-20 16:33 KST

메인 정상2경로의 상자 수거를 사용자 확인했다. TOP670/SIDE900/추가2500ms, S1 180→0·S2 0→180, V1/V2=220, PWM128·FILTER1ms다. [현재 STATUS](../PROJECT_STATUS.md)·[교정값](HARDWARE_LAYOUT.md)·[실물 기록](HARDWARE_TEST_LOG.md)을 먼저 읽는다. 이번 새 기록은 **로컬 저장만 했고 아직 GitHub에 푸시하지 않았다.** 아래 고정 커밋/이전 미측정 문구는 해당 시점 기록이다.

- 작성 기준: 2026-10-19 23:52 KST. 아래 커밋은 **검토한 자료의 고정 시점**이며 이후 브랜치 HEAD와 다를 수 있다.
- 집에서 "최신 GitHub 진행 내용 확인해봐", "집에서 이어서 하자"라고 요청하면 **이 문서를 먼저 읽고 PROJECT_STATUS.md로 현재 상태를 대조한다.** 이후 범위는 PROJECT_PLAN, 결정은 DECISIONS, 상세 배경은 PROJECT_CONTEXT를 읽는다.
- 공유 이력: [집 인계 PR #3](https://github.com/smlee11-hash/Moble-2nd-Team-Project/pull/3). 실제 main 반영·최종 브랜치 수신 확인은 이 PR의 병합 상태와 마지막 원격 검증 기록에서 확인한다.
- 이번 공유: YOLO 공동 작업·모델 분석·예전 D24 로그 대체 내용을 포함한 최신 문서와 팀원 제출물 검토 현황. 애플리케이션 기능/핀/통신/DB를 새로 확정하지 않는다.
- 팀원의 기능 코드는 각 feature에 남아 있다. **main은 최신 공통 설계/현황·Arduino 시험·인계 문서를 포함하지만 YOLO·Flask·OpenCV/ASP.NET의 고유 소스를 아직 승인 병합한 상태가 아니다.**

## 1. 지금 만드는 것

수동으로 MCP3008 또는 Pi 카메라 모듈1개를 투입하면 Mega가 센서 감지·이송/정지·검사 요청·분류를 관리한다. PC의 TOP YOLO와 MCP 좌우 OpenCV가 검사하고, C++ MFC는 작업·레시피·운전 요청을 관리한다. Pi5의 Flask·DB는 저장·조회·품질 통계/알림을 담당하는 방향이다. 전체 공정의 상태 전이/출력 허용은 Mega 한 곳이 결정한다.

- MCP: TOP 품종/라벨 누락 + LEFT/RIGHT 핀 누락. 카메라 모듈: TOP 품종/렌즈 누락, SIDE NOT_REQUIRED.
- 정상2경로는 메인 서보2개로 품종별 수거. HOLD와 불량3경로는 슈트·보조 벨트·단일 가이드 우선안으로 처리한다. 총3서보이며 상자는 고정한다.
- HOLD는 품질 처분, FAULT는 장비·통신·위치/공정 오류다. 검사 결과·출력 명령·실제 배출·DB/이미지 저장을 구분한다.
- 작업은 아직 정식 전체 AUTO·실시간 검사·MFC·Pi 저장까지 연결된 상태가 아니다.

## 2. 현장 결과와 소프트웨어 검증의 경계

| 항목 | 지금까지 확인 | 집에서 임의로 확정하지 않을 것 |
| --- | --- | --- |
| 메인→보조 | 기존 슈트 설치·실제 제품 전달 사용자 확인 | 두 제품 반복 수량·손상/잔류·전체AUTO 성공 |
| 단일 가이드 | 52° 좌/142° 우 배출·카메라 마찰재 보완 후 배출 사용자 확인 | 최종 실제 신호핀·좌우 불량 매핑·0° 양방향 끝단 경로·장시간 반복 |
| IR2개 | TOP D22·SIDE D24·감지LOW, 제품 검출 사용자 확인 | 신호 계측·정지 정확도·반복/부하 성능 |
| 센서 타이밍 | 사용자는 최신 시험 코드에서 확인한 결과를 기준으로 진행한다고 최신 정정 | 구체적인 지연/PWM·반복 수·위치 오차 수치는 미기록이며 추정값으로 채우지 않음 |
| 시험 코드 | 센서 .ino 기존 Mega컴파일/호스트35그룹, 보조 .ino 두 구성컴파일/유효28그룹·미설정/충돌5구성 각13그룹 기록 | 이번 문서 작업에서 재실행/업로드/장비 운전을 했다는 주장 |
| 예전 개인D24 로그16줄 | 최신 스탑 타이밍 시험으로 대체된 임시 수정 | 미완료 개발/업로드 대기로 다시 올리지 않음 |

현재 사용할 시험은 [센서 타이밍](../arduino/bench/sensor_stop_timing_test/README.md), [보조 단일 가이드](../sorting/bench/aux_guide_manual_test/README.md), 원본 대응/다음 구현은 [조민경 인계](../sorting/CODE_HANDOFF.md)다. 실제 미제공 핀·시간을 과거 예시로 확정하지 않는다.

## 3. 누가 어디까지 공유했는가

검토 시점 main 기준은941a0f3이다. 이후 이번 문서 PR·정상 동기화로 공통 기준이 갱신된다. 브랜치에 추가 푸시가 없다는 것은 담당자의 개인 작업이 없다는 뜻이 아니다.

| 영역·담당 | 제출 자료·검토 기준 | 확인 범위와 남은 일 |
| --- | --- | --- |
| 이성민 MCU/통합 | main의 arduino/·시험/기구 문서 | 벤치와 실제 관찰은 위 표. 정식 전체AUTO·검사/장치/DB 연동 별도 |
| TOP YOLO 이성민·홍석민 공동 | feature/yolo 원본e145fa3, 공통 수신86a3b14 | 데이터·학습 코드·모델 정적 분석 완료. 데이터/경로/독립평가·실시간 검사 보강 |
| 김승환 Flask/DB | feature/flask의 c170a67 | 웹/API·MySQL9테이블 초안·테스트·보고 존재. 이번 독립 검토는 정적 확인이며 팀 규약 차이 해결 전 기능 병합 보류 |
| 조민경 보조 기구 | feature/sorting은 검토 시941a0f3, 공통 인계 코드 존재 | 별도의 추가 기구/코드 푸시는 확인되지 않음. 실제 핀/최종각·0° 경로/반복·준비/비움 근거를 보고받을 것 |
| 양승희 MFC | feature/mfc는 검토 시941a0f3 | 담당 영역에는 안내 README. 별도 구현 제출은 확인되지 않음. 개인 작업을 미진행으로 단정하지 않음 |
| 우지훈 SIDE/수집·추가API 제안 | 검토 중 feature/opencv=8f69fb3 신규 제출 확인 | C++ 측면/상부 수집·ASP.NET API·시험·팀장 검토 문서 존재. 아래6절의 별도 구조/통합 차이를 검토 |

## 4. TOP YOLO — 집에서 논의할 근거

[현재 자료](https://github.com/smlee11-hash/Moble-2nd-Team-Project/tree/feature/yolo/vision/top_yolo) · [학습 코드 고정본](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/e145fa3e50dc10c9fb3362c788824fc294356023/vision/top_yolo/train.py) · [코드 구조/공동 작업 README](../vision/top_yolo/README.md) · [라벨링 방법/사진 짝 문제](YOLO_LABELING_GUIDE.md)

사진120장+정답120개 → data.yaml → train.py → best.pt, 별도 내보내기 결과best.onnx가 있다. Python 실행 소스는 train.py1개다. 학습 전 사진/라벨 존재·행5열/클래스0~3 확인, GPU 가능 시GPU0/아니면CPU, YOLO26n·최대50epoch·640·batch4·patience15·seed42다. 현재 스크립트는 새 학습이며 best.pt 이어 학습/실시간 predict/카메라·MFC/MCU 연동/자동export가 없다.

| 클래스 | 의미 | 정답 수 |
| --- | --- | --- |
| mcp_normal | MCP 상부 정상 | 40 |
| mcp_missing | MCP 상부 라벨 누락 | **0** |
| camera_normal | 카메라 모듈 정상 | 40 |
| camera_lens_missing | 렌즈 누락 샘플 | 40 |

박스는 제품 전체 외곽이며 품종+상부 상태를 함께 학습한다. MCP 상부 정상은 좌우 핀·최종 PASS가 아니다. 정상/누락 샘플 정의와 클래스 순서는 두 공동 작업자가 맞춰야 한다. 실제 개별 촬영·라벨링·학습자의 수량은 기록되지 않아 임의 배정하지 않는다.

정적 모델 메타데이터에서 CPU·Ultralytics8.4.182·epoch1~49의49행·저장 mAP50=0.995/mAP50-95=0.9821을 읽었다. ONNX에는640×640·batch1·같은4클래스·내보내기 기록이 있다. **이는 재실행/독립test·실제 공정 정확도 확인이 아니다.** MCP 라벨 누락0장과 높은 저장 지표는 반드시 함께 설명한다.

먼저 논의할 문제:

1. MCP 라벨 누락 샘플 기준·사진/라벨·별도 평가 표본 확보와 공동 세트 분담.
2. train/val의 MCP 사진2장에 대응하는 라벨이 반대 폴더에 있음. 실제 이름은 라벨링 안내에 보존했다.
3. train.py/YAML은 개인 절대 경로이며 모델 내부 데이터 경로도 다름. 실행한 데이터/모델 버전·환경·명령을 맞춰 재현한다.
4. 사진·프레임을 넣고 품종/TOP 항목 결과·점수·inspection_id/모델 버전을 반환하는 검사 호출 기능은 다음 구현이다. 임계값·검사 정책·통신 형식은 아직 확정하지 않는다.

## 5. Flask·DB — 새로 공유된 제출물

[고정 제출 커밋 c170a67](https://github.com/smlee11-hash/Moble-2nd-Team-Project/commit/c170a6781bb2f3059441340db3d4522250e9cc7f) · [현재 코드](https://github.com/smlee11-hash/Moble-2nd-Team-Project/tree/feature/flask/server) · [실행 안내](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/c170a6781bb2f3059441340db3d4522250e9cc7f/server/flask_app/README.md) · [담당 작업 보고](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/c170a6781bb2f3059441340db3d4522250e9cc7f/server/flask_app/WORK_REPORT.md) · [팀 규약과의 차이](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/c170a6781bb2f3059441340db3d4522250e9cc7f/server/flask_app/TEAM_COMPATIBILITY.md)

### 현재 구조와 실제 코드

Flask 앱 생성 → API/웹/관리 Blueprint 등록 → SQLAlchemy로DB 저장·조회 → Waitress 실행 구조다. run.py는 기본127.0.0.1:5000을 사용한다. 설정은 .env.example, 의존성/시험/실행 스크립트와 별도 사용법/API/Postman 문서가 있다. 실제 Pi·장비가 없어도 가상 데이터로 웹·API를 검토할 수 있게 구성한 초안이다.

| 파일·구역 | 구현된 내용 |
| --- | --- |
| app/api.py | 상태/DB 준비, 작업·회차 생성/조회, 검사 저장/조회, 외부 최종 판정 저장·통계 |
| app/dashboard.py + templates/static | 검사 현황·공정 모니터링·이력·불량 분석·알림/조치·설비 이벤트·기준7개 화면 경로, CSV/가상 시나리오 |
| app/management.py | 작업 수정·분류 결과·설비 이벤트·알림 규칙·요청 시 규칙 평가 |
| app/services.py | request_id와 내용 해시로 동일 재전송 재사용/다른 내용409, 회차 기준 통계 |
| app/models.py + database/schema.sql | 9개 업무 테이블과 관계. MySQL 초안이며 팀 전체 최종 DB 선택은 아님 |
| tests/ + 작은 JSON | 자동 시험과 3회차·검사7건 등 임의20행. 실제 운영 DB 덤프가 아님 |

API 저장 흐름은 작업→확정 품종으로 회차 생성→검사 기록→외부 최종 판정→분류/설비 이벤트 기록·조회다. 서버가 MCU를 대신해 검사·모터/서보 공정을 진행시키지 않는다. 주요 경로는 /api/work-orders, /api/passages, /api/inspections, /api/passages/<id>/finalization, /api/sort-results, /api/equipment-events다. 화면은 /와 /operations·/inspections·/analytics·/alerts·/equipment·/criteria다.

| 테이블 | 목적 |
| --- | --- |
| work_orders / passages | 작업 / 이번 통과 회차 |
| inspection_results / defect_details | 카메라별 검사 / 원본 불량 상세 |
| sort_results / equipment_events | 분류 처리 기록 / 설비 이벤트 |
| alert_rules / alerts / alert_actions | 점검 규칙 / 발생 알림 / 관리자 조치 |

### 검증을 누가 무엇까지 했는가

- **담당 작업 보고:** SQLite53 passed/2 skipped, 격리MySQL8.2에서55 passed, 별도Waitress HTTP 저장/최종 판정/통계 확인. 담당자 보고이며 이 인계 작업에서 재실행한 결과가 아니다.
- **이번 독립 확인:** Python30파일 AST 구문 오류0, 모델/SQL의9테이블 명칭 일치, 실제 라우트·검증/최종 판정·재전송·알림 코드와 호환성 문서 대조. 애플리케이션·DB·브라우저·Pi를 실행하지 않았다.
- **미검증/미연결:** 실제 Pi 설치/실행, YOLO/OpenCV·MCU/MFC 수신, 실물 품질/배출·부하·이미지 업로드와 배포 운영. 알림은 평가 요청 API가 있으며 자동 주기 실행은 확인되지 않았다.

### 집에서 먼저 합의할 차이

| 차이 | 현재 코드에서 확인 | 논의할 방향 — 아직 최종 규약 아님 |
| --- | --- | --- |
| TOP 불량 | TOP 검사에 불량 상세가 있으면 거부 | MCP 라벨/카메라 렌즈 누락을 TOP에서 받도록 카탈로그·입력 검증·웹·시험을 함께 맞출 것 |
| 판정/품종/불량 코드 | OK/NG/UNDECIDABLE, RASPBERRY_PI_CAMERA_MODULE, LABEL/PIN/LENS_MISSING | PASS/DEFECT/HOLD·현재3불량과 의미/원본/호환성을 합의. 일괄 문자열 치환으로 확정하지 않음 |
| 회차 시작/ID | 생성 시 품종 필수·서버 정수ID, request_id 재전송 처리 | MCU 감지 시점의 passage·UNKNOWN과 각 ID/부팅 세션·순번 관계 |
| MCP 필수 검사 | 검사1건만 있어도 외부 최종 판정 저장 가능 | 좌우 필수 정보·기한/미검사·불량/최종정상 일관성 검증 |
| 상태·경로 | NOT_REQUIRED 실행 상태가 없고 A/B/C/D/REJECT/HOLD 등 경로 코드 | 미실행/생략/실패와 판정 분리, 정상2+불량3+HOLD 경로 대응 |
| 통계/알림 | 최종 판정 수량 KPI, 회차 포함 여부로 중복을 줄이는 쿼리 | 실제 배출 확인 수량과 분리, 유효 검사 분모·좌우 핀의 같은회차 중복 제외·표본/창/임계값 합의 |

초안의 MySQL 선택과 담당 문서의 ASP.NET Core 대안 언급은 팀 전체 확정 결정이 아니다. MFC 유지 원칙은 그대로이며 새로운 프레임워크/서비스를 이번 작업에서 선택·설치하지 않는다. 현재는 자료 공유/재현 검토 가능 상태와 **그대로 팀 통합에 병합해도 되는 상태**를 구분한다. 보강·검증 후 팀장이 기능 PR 병합을 판단한다.

## 6. OpenCV/C++·ASP.NET — 검토 중 추가로 올라온 제출물

[검토 커밋8f69fb3](https://github.com/smlee11-hash/Moble-2nd-Team-Project/commit/8f69fb34c88f8f639535c5c5273f4b5f3fa000cc) · [현재 비전 코드](https://github.com/smlee11-hash/Moble-2nd-Team-Project/tree/feature/opencv/vision) · [비전 README](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/8f69fb34c88f8f639535c5c5273f4b5f3fa000cc/vision/README.md) · [서버 README](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/8f69fb34c88f8f639535c5c5273f4b5f3fa000cc/server/README.md) · [통합 검토 요청](https://github.com/smlee11-hash/Moble-2nd-Team-Project/blob/8f69fb34c88f8f639535c5c5273f4b5f3fa000cc/docs/팀장검토_통합방향_20261019.md)

현재 main 대비63파일 변경이며 C++ 소스·독립 ASP.NET API·시험/예제·통합 검토를 포함한다. 개인 문서7개는 공유 대상에서 제외된 상태다. 작성 중 담당자가 제출 이력을 정리해 현재8f69fb3을 기준으로 고정했다. 앞서 검토한 코드와 차이는 공통 결정 문서 정리뿐이며 제외된 개인 자료는 복원하지 않는다.

| 영역 | 제출 코드에서 확인한 내용 | 남은 연결/검증 |
| --- | --- | --- |
| vision/side_opencv | C++ MCP 좌우 각8핀 누락 검사·정렬/끝점 보완·촬영별 저장, 좌1~8/우9~16 표시 | 개발/현장 시험 보고와 독립평가 구분. 물리핀/카메라 매핑·모든 누락/조명 정확도는 재검토 |
| vision/camera | Space 수동BGR 촬영·저장·C++ 함수 전달 | YOLO 함수는 미구현 안내, 실제 모델추론·센서 자동촬영·공통회차/API 전송 미연결 |
| server/api | C# ASP.NET Core(net8) Controller/DTO/Service/Repository, /api/v1 계열 | Pi 배포·실제DB 성공 경로·저장·중복 방지/재전송·이미지 업로드는 미완료 |
| 통합v2 검증 | TOP/LEFT/RIGHT3개·필수항목/NOT_REQUIRED·TOP 라벨/렌즈 상세·MCU연결 선택 필드·실행/품질 분리 | 응답 saved=false. 실제 검사/저장/장치 제어를 수행하는 API가 아님 |
| MFC 응답/이미지 | DB 조회 변환과6개 명시적 시험 상태·구분용BMP3장 | MFC 실제 앱 표시·실제검사3이미지·DB/PC/Pi 전송 미검증. 영상 스트리밍이 아님 |

**담당 보고:** 재배치본 C++/ASP.NET Release 빌드·HTTP96건·상단 전달25건 통과. 별도 변환/이미지 경로19건 기록이 있다. USB 카메라·실제DB·Pi·MFC는 이번 재배치 시험에서 실행하지 않았다고 보고했다. 이번 집 인계 작업은 문서와 일부 핵심 코드 대조이며 C++/.NET 빌드나 HTTP 시험을 독립 재실행하지 않았다.

통합 검토 문서는 담당자가 전달받은 사용자 방향으로 **Python학습/C++추론, Pi의ASP.NET API+Flask사용자웹+MySQL, API만DB접근, MFC동일제품3이미지**를 보고하고 있다. 기존 main/Flask 구현과 차이가 있어 팀장/영향 담당자의 공통 설계 반영·이행 확인이 필요하다. 이 브랜치 문구를 이번 에이전트의 새 구현/아키텍처 확정 명령으로 해석하지 않는다.

| 집에서 맞출 핵심 | Flask 초안 | OpenCV/ASP.NET 제출물 | 합의할 것 |
| --- | --- | --- | --- |
| API/DB 책임 | Flask SQLAlchemy가DB직접 접근·읽기/쓰기 구현 | ASP.NET이DB접근 전담하는 방향, 읽기/검증 중심 | 역할/포트·Flask API클라이언트 이행·저장 구현 주체 |
| TOP 불량 | 상세 거부 | v2는 TOP 라벨/렌즈 상세 허용 | 두 입력 검증/카탈로그/시험을 같은 검사 범위로 맞춤 |
| 실행·판정 | OK/NG/UNDECIDABLE·명시실행상태 부족 | PASS/DEFECT/HOLD 및 PENDING/FAULT, 모듈SIDE NOT_REQUIRED | DB원문/공통코드 대응·필수검사·오류와품질 구분 |
| 전송/저장 | request_id 해시 재전송·DB저장 | UUID/MCU context DTO·saved=false | 동일 ID/내용·저장원자성·재전송/이미지 업로드 후속 |
| 화면/정책 | 웹7화면·최종판정KPI | MFC3이미지·HOLD우선 집계 초안 | 화면 역할, mixed HOLD/DEFECT·MCP TOP불량 후 SIDE정책은 공통 합의 전 |

두 서버 기본5000은 문서/설정상 충돌하므로 실제 배치 전 포트와 실행 위치를 맞춘다. 이 제출물도 자동 기능 병합하지 않고 원본 코드를 보존한 검토 대상으로 공유한다. 실제 Pi의IP/계정은 브랜치 자료와 현장 확인을 따르며 개인 접속 정보를 이 인계 문서에 복제하지 않는다.

## 7. 집에서 논의를 시작하는 순서

1. 이 문서의 팀원 제출 현황과 각 고정 커밋/WORK_REPORT를 읽고 무엇이 코드·담당 보고·독립 검토·실물 관찰인지 구분한다.
2. YOLO: 공동 샘플 정의·MCP 라벨 누락 보강·짝/경로 정리·평가를 의논한다.
3. Flask와OpenCV/ASP.NET: API/DB단독접근·C++추론·MFC3이미지 방향의 공통 반영부터 확인하고 TOP 불량·필수검사·회차/코드/경로·저장책임을 맞춘다. 각 초안을 전체 통합 완료로 가정하지 않는다.
4. 공통: COM 단일 소유자·PC 검사 호출·MCU 회차/기한·불확실/실행실패 처리·DB/이미지 저장 경계를 합의한다.
5. 다른 담당은 본인 feature에 코드/실행법/검증과 미검증을 올리고 보고한다. 아직 제출되지 않은 개인 작업의 완료/미완료를 추정하지 않는다.

개발/촬영 분담이나 코드 변경은 집에서 다음 요청 범위를 정한 후 진행한다. 팀원에게 대신 메시지를 보내거나 기능 PR을 자동 병합하는 절차가 아니다. 팀원 commit/push·보고 → 팀장 검토/수정 요청 → 팀장 PR·merge commit 원칙은 유지한다.

## 8. 자료 접근·제외·동기화

- main 문서만으로 목적·현재 현황·분석 근거·검토할 차이를 읽을 수 있다. 실제 팀원 소스는 위 각 feature/고정 커밋 링크에 있다. main만 clone했다고 그 고유 소스까지 들어오는 것은 아니다.
- 이번 사용자 요청은 현재 문서 commit/push·main 반영과6개 feature 최신화를 허용한다. 정상merge/fast-forward로 팀원 고유 커밋을 보존한다. 강제push·브랜치삭제·기존 개인 저장소 변경은 하지 않는다.
- 원격 동기화는 각자 PC의 미커밋 작업을 바꾸지 않는다. 본인 변경을 보존/커밋한 뒤 본인 브랜치에서 fetch·pull하고 분기/충돌은 협의한다.
- 참고 원본PDF/영상·tmp ZIP/연습사진/메타데이터 사본·환경·빌드·운영DB·비밀정보는 로컬 제외 자료다. 필요한 사실/한계는 이 문서와 README에 남겼다.
- 로컬LabelImg 연습3장은 기존 자료 사본이며 새 학습 표본으로 중복 추가하지 않는다. 새 라벨 저장은 확인되지 않았다.
- GitHub Private 저장소에 접근할 수 있는 환경에서 이 자료를 이용한다. 집의 계정/클라우드 연결·실행 환경이 자동 인증/설치됐다는 뜻은 아니다.
