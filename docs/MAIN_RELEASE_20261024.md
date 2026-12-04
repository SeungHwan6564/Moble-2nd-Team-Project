> 이 문서는 2026-10-24 게시 이력이다. 2026-10-25의 연속 운전·온습도 단일 저장·확대/UNKNOWN/현재 회차·LEFT1280·검증 도구 보완은 루트 README와 PROJECT_STATUS의 최신 기준을 따른다. 아래640×480 수집·단일회차·미정 정책은 당시 상태로 보존한다.

# 현재 통합본 main 게시 기준 — 2026-10-24

기록: 2026-10-24 22:11 KST. 사용자가 현재 통합본을 GitHub main에 반영하도록 명시 승인했다. 기존 미커밋·팀원 브랜치·장비/운영 데이터를 보존하고 별도 게시 폴더에서 작업한다. main 기존 이력과 우지훈 최신 커밋을 병합 부모로 남기며 강제 푸시·리베이스·브랜치 삭제는 하지 않는다.

## 게시 구성

| 영역 | 기준 |
| --- | --- |
| 최신 API·Flask·DB·Pi 이전 도구 | `feature/opencv@ad11797349af51f372f5e67d8c83930572d7ef68` 그대로. 구 통합 후보의 server 폴더로 덮어쓰지 않음 |
| MFC·운전/복구·환경/NC·저장 복원 | `final-mfc-merged-20261024`에서 결합/검증한 소스. 최신 UI와 기존 제어를 함께 유지 |
| PC 비전 | 현재640×480 수집·기존 qualified-v2 판단·혼합 자동 검사·단일 카메라/Serial 소유 유지. 새 브랜치의1600×1200 촬영 변경을 자동 적용하지 않음 |
| Mega | 환경 D18·부저 D8·NC D26, 라벨 SIDE 필수, S3 우157°·보조9500ms·기존 메인670/900/2500ms를 포함한 현재 소스 |
| 활성 YOLO | 이전 모델 `integration/pc/assets/top_yolo_46fd595.onnx`, ID `YOLO26n-28aeacd-20261021` |
| 새 YOLO | `assets/candidates/yolo_d8a7332_20261023/`의 전체 비교 묶음. ONNX/PT/설정/출처를 명시적으로 포함하되 **비활성**. 기존 설정/작업은 바꾸지 않음 |

배포 구성의 제품 코드·설정·모델 140파일이 현재 로컬 후보와 줄바꿈 정규화 후 동일함을 확인했다. 원본 로컬 후보·실행 중 MFC·사용자 INI·outbox·펌웨어 백업은 수정하지 않는다. 게시 소스에서 서버는 위 upstream과 동일하다.

## 새로 내려받은 PC에서 실행

1. MFC 빌드: `powershell -ExecutionPolicy Bypass -File integration/pc/build.ps1 -Configuration Release`.
2. 실행: `mfc/x64/Release/ManufacturingHMI.exe`. 기존 INI가 있으면 덮어쓰지 않음. 다른 PC의 카메라 역할 번호는 실제 구성에 맞게 확인.
3. MFC 서버 URL: 현재 Pi는 `http://192.168.0.204:5000`. Flask 웹은 `http://192.168.0.204:5001`. IP 변경 시 실제 주소 사용.
4. 저장 설정: Git 기본 `mfc.default.ini`는 ApiEnabled=0/validate로 신규 실제 저장을 자동 활성화하지 않음. 현재 운전 PC의 기존 개인 INI(ApiEnabled=1/store)는 로컬에 보존되어 있으며 Git에 포함하지 않음. 실제 저장 사용 시 해당 PC의 INI와 서버 URL/작업을 명시적으로 설정.
5. 운전: 기존 작업 확인 → 운전 준비 → 별도 운전 시작 → 제품1개 → 배출/비움 확인·다음 검사 준비. [간단 사용법](MFC_통합본_간단사용법_20261024.md).
6. MCU 수정 위치: `arduino/integration/main_aux_sorting/`, `arduino/bench/main_sorting_test/`, `sorting/bench/aux_sensorless_main_bridge_D11/`. 이번 게시에서는 업로드·COM·실제 구동을 하지 않음.

## 검증 결과

이번 게시 폴더에서 MFC Release·API Release 빌드 성공, API 변환24·품질26·저장19(가짜 DB 세션+실제 임시 파일), PC43·MFC111, Mega64,058B/SRAM6,702B·실제 참조 소스 검증, 환경/AVR 경계/NC/smoke/라벨/수동 회귀, 경로66, Flask Python 구문 검사·브라우저 스크립트 검증을 실행했다. MCU의 기존 SRAM81% 경고는 유지되며 새 장시간 안정성 성공으로 바꾸지 않는다.

Flask Python 기능 시험은 사용 가능한 Python에 Flask/pytest가 없어 이번 게시 폴더에서 재실행하지 않았다. 새 패키지는 설치하지 않았고 Flask 소스는 이미 공유된 ad11797을 그대로 보존했다. 기존 통합 후보의 Debug/Release·ENV/NC/STOP/운전·회차 조회·품질·최근50·재전송·네이티브UI 검증은 [기존 보고](MFC_MERGE_REPORT_20261024.md)의 별도 실행 기록이다. 이번 게시 폴더의 실행 결과와 혼동하지 않는다.

처음 MemoryChannel 검사 때 선행 PC 시험 사진 폴더가 없어 실패했으나, PC43을 먼저 실행해 사진을 만든 뒤 동일 검사111을 통과했다. 경로 시험의9개 원시 해시는 과거 파일 이동 당시 값이어서 현재 승인된 환경/NC·우157°·저장 재시도 소스와 달랐다. `source_layout_20261023.json`에 원래 해시를 보존하고 현재 승인 소스 해시를 별도로 기록했으며 경로66을 다시 통과했다. 제품 알고리즘·시간·안전 조건을 시험에 맞춰 바꾸지 않았다.

## 남은 사항

- **DEFECT+HOLD 정책:** 최신 API는 DEFECT 우선이고 현재 MFC는 이 조합의 최종화/업로드를 보류함. 기존 미정 정책을 임의로 확정하거나 MFC로 새 우선순위를 강제하지 않음.
- 사용자 Pi 이전 완료·MFC 주소 전환 성공과 API/DB/최근37건·작업3 RUNNING 조회를 확인함. Pi에서 새 검사 결과/이미지를 저장하는 전체 회차는 별도 실물 확인 필요.
- 기존 S2 배출 여유·S3 반복 분류·부저 무음·USER_BANG 재현·NC 실제 반복 검증의 기록은 유지함. Git 게시를 실물 성공/100% 신뢰성으로 표시하지 않음.
- 촬영 해상도/새 YOLO 실제 성능 비교는 이번 main 게시에서 전환하지 않음.

## 제외·보존

검사 사진/outbox·DB 데이터/백업·비밀번호/로컬 appsettings·개인 INI·실제 flash/EEPROM·컴파일 실행 파일/라이브러리/build·개인 Project2 문서/사용자 CSV는 게시하지 않는다. 이미 추적된 학습 데이터·기존 모델·공개 예제는 보존한다. 이번에는 main만 갱신하며 다른 원격 feature 브랜치는 변경하지 않는다.

파일별 출처/해시·실행 검증 목록은 [게시 소스 기록](MAIN_RELEASE_SOURCES_20261024.json)에 남긴다. raw 로그와 실제 운영 자료는 로컬 build 경로에 보존한다. 과거 보고서의 'Git 미게시/구 server 유지'는 작성 당시 후보 설명이며 현재 main 구성은 이 문서가 우선한다.
