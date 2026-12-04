# TOP YOLO 공동 작업 보고 — main 통합 기준

- 담당: 홍석민·이성민 공동. 원본 제출 feature/yolo=44eb2e2.
- 정리 시각: 2026-10-20 19:01 KST. 원본 코드·모델·데이터는 변경하지 않았다.
- 현재 범위: **모델·데이터·독립 수동 C++ 검사 예제**. 실제 자동 검사 호출은 후속 작업이다.
- Git 공유: [PR #5](https://github.com/smlee11-hash/Moble-2nd-Team-Project/pull/5)로 제출한다. 실제 main 반영 여부와 최종 병합 커밋은 PR 상태를 확인한다.

## 이전 요청 반영

| 항목 | 상태 |
| --- | --- |
| 이미지·라벨 분할 위치2건 | 반영, 사진120장/라벨120개 대응 확인 |
| 모델 버전·클래스·입출력·사용법 | README 반영 |
| TOP 정상과 제품 최종 정상 구분 | NORMAL_CANDIDATE와 SIDE 설명으로 구분 |
| 실제 검사 코드 | OpenCV DNN C++ 수동 예제 추가, 빌드/저장 사진 추론 확인 |
| 다른 PC 경로 | 설정 방법 설명 추가. 코드/YAML/모델 경로는 실행 환경에 맞춰 설정 |
| 설치 카메라·MFC/MCU 연결 | 후속 작업 |

## 파일과 동작

- [README](README.md), [best.onnx](best.onnx), [best.pt](best.pt), [data.yaml](dataset/data.yaml), [train.py](train.py), [train2.py](train2.py).
- [C++ 검사 소스](<새 텍스트 문서 (2).txt>): OpenCV DNN CPU, S키 검사/Q키 종료. 텍스트 파일의 내용 그대로 C++ 컴파일 가능하다.
- 비율 유지640×640/RGB 입력, 검출0.35/NMS0.45. 검출1개·점수0.60 이상에서 정상/불량 후보를 표시하고 그 외 HOLD 후보를 표시한다.
- MODEL_PATH=D:/yolo/best.onnx, CAMERA_ID=0이므로 실제 환경에서 설정해야 한다. 기존 함수명/알고리즘/파일명을 바꾸는 것을 병합 조건으로 만들지 않는다.

## 독립 검증

- 데이터: train84·val24·test12, 사진/라벨120쌍 대응 및 라벨 형식/좌표 확인.
- MSVC14.44/C++17·OpenCV4.13.0으로 원본을 그대로.cpp 사본으로 컴파일/링크했다. OpenCV 헤더 C4127 경고 외 제출 소스 오류는 없었다.
- 제출 ONNX·원본 runYOLO에 저장소 test사진12장을 입력해 모두 검출1개·정답 클래스 일치, 점수0.914234~0.950055를 확인했다.
- 카메라 main을 실행하지 않고 저장 사진만 입력했다. 실제 촬영/장비·MFC/MCU·DB 통합 성공을 의미하지 않는다. 학습·재변환·추가 설치를 하지 않았다.

## 후속 연결 작업

| 담당 | 해야 할 작업 | 확인 기준 |
| --- | --- | --- |
| TOP 공동·우지훈 | TopImageHandler/TopCapture.image를 runYOLO에 연결하고 TOP 결과를 반환해야 함 | 같은 사진의 품종·TOP 결과·점수/모델 버전·이미지 참조 반환 |
| 우지훈·양승희·이성민 | MFC가 MCU INSPECT에 맞춰 촬영/검사를 호출하고 SESSION/PASSAGE/REQUEST에 맞춰 반환해야 함 | 이전/다른 요청 결과 거부, MCU가 다음 공정 결정 |
| TOP 공동·우지훈 | 카메라 번호·해상도를 공통화해야 함. 데모0과 촬영 예시 TOP2/RIGHT0을 실영상으로 대조해야 함 | TOP/LEFT/RIGHT 역할 일치·중복 장치 사용 방지 |
| TOP 공동·우지훈 | 고정 last_capture/last_result 대신 회차별 원본/결과 경로와 저장 실패 반환을 연결해야 함 | 이전 회차 이미지 보존·실패 구분 |
| TOP 공동·이성민 | 후보·점수와 공통 판정/레시피·실행 오류 경계를 맞춰야 함 | MCP TOP 정상 후 SIDE 유지, 실행 오류와 품질 결과 구분 |

Python 학습/Windows C++ 추론 구조를 유지한다. 독립 데모 main은 예제로 보존하고 검사 함수를 재사용하면 된다. 추가 서비스/MCU를 새로 정하지 않는다.

## main 통합 경계

기존 Arduino 정상2종/호스트96그룹·실물 기록을 유지했다. PROJECT_STATUS는 최신 main 본문 전체와 YOLO 추가 기록6개를 함께 보존해 해결했다. 원본 feature/yolo와 다른 담당 feature는 바꾸지 않으며 통합용 브랜치에서 PR/merge commit으로 main에 반영한다.
