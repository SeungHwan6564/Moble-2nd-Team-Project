# 홍석민 feature/yolo 새 푸시 검토 — 2026-10-23

사용자 요청은 새 푸시 내용 확인이다. 원격 읽기와 별도 조사 캐시의 모델/문서·데이터 정적 검토만 수행했다. 기존 실행 모델·설정·제품 코드·원본 작업 폴더·Git 작업 브랜치/원격은 바꾸지 않았다. 카메라·COM·운영 API/DB도 사용하지 않았다. 환경 부저 무음 조사는 미해결 상태로 보류하며 이 검토와 섞지 않는다.

## 정확한 기준

- 저장소: `smlee11-hash/Moble-2nd-Team-Project`
- 현재 main: `dd454dc0676ff098db5fd238aabba20f71fb2631`
- 이전 feature/yolo 공통화 기준: `afe6ff0d7100c3e8959cd594fb8c5d042cc77ed5`
- 새 HEAD: `d8a73329928a91f57b7cd0f8e64f2261d0bb163f`
- 홍석민의 새 커밋2개: [196c988](https://github.com/smlee11-hash/Moble-2nd-Team-Project/commit/196c988b2cd50c484d004c4bd6f67cb5dd2cc9b5), 10/23 14:10:44 KST / [d8a7332](https://github.com/smlee11-hash/Moble-2nd-Team-Project/commit/d8a73329928a91f57b7cd0f8e64f2261d0bb163f), 15:34:02 KST.

GitHub 커넥터는404를 반환했으나 기존 Git/gh의 읽기 권한으로 원격 SHA·전체 Git tree·파일 내용을 확인했다. GitHub compare 응답은 파일300개 제한이 있어 전체 변경 수로 쓰지 않았다. 이전/새 전체 tree를 대조하고 Git 객체에서도 확인했다. 기존 checkout을 pull/reset하지 않고 로컬 build 아래 분리된 읽기용 bare cache만 사용했다.

## 실제 변경

총964파일: 수정4·추가960·삭제0. 텍스트530줄 추가/24줄 삭제이며 모델·사진은 바이너리다.

| 범위 | 실제 변경 |
| --- | --- |
| `vision/top_yolo/best.pt` | 새 학습 체크포인트로 교체 |
| `vision/top_yolo/best.onnx` | 새 추론 모델로 교체, 실제 초기화 텐서 내용도 이전 모델과 다름 |
| `vision/top_yolo/dataset/images/` | 사진480장 추가 |
| `vision/top_yolo/dataset/labels/` | 대응 라벨480개 추가 |
| `vision/top_yolo/README.md`, `PROJECT_STATUS.md` | 새600장·모델 정보 갱신 |

`vision/runtime/`, `integration/pc/`, MFC·Arduino·서버·학습 스크립트·data.yaml은 이번 두 커밋에서 변경하지 않았다. 기존120사진/라벨쌍도 바이트 동일하게 유지됐다.

## 데이터 정적 확인

사진600·라벨600, train420/val120/test60이다. 클래스4개는 각각150개이며 클래스별105/30/15다. 파일명 기준 원본160장·증강440장으로, 기존 원본120장에 원본40장과 증강440장이 추가됐다.

라벨600개 모두 객체1개·5열·클래스0~3·유한한 정규화 좌표·박스 경계 검사를 통과했다. 동일 원본 basename 또는 동일 이미지 blob의 분할 간 중복은0이었다. 비슷한 촬영 조건/같은 실물의 다른 사진 여부와 일반화 성능까지 증명하지 않는다. 원시 집계는 로컬 조사 캐시의 `dataset-audit.json`이다.

## 모델 정적 확인과 현재 실행 모델

| 항목 | 새 공유 모델 | 현재 통합 MFC 모델 |
| --- | --- | --- |
| 파일 | `vision/top_yolo/best.onnx` | `integration/pc/assets/top_yolo_46fd595.onnx` |
| SHA256 | `207b040d0ddfd58741e89354d20e1cfbe2582f9355f3c35d7f5affbe9b6bf337` | `df02da395c9999cc0e1a981318ed96474059c93885712da283b8c6b9336f62a0` |
| ONNX 메타데이터 시각 | 2026-10-23 15:11 KST | 2026-10-21 14:12 KST |
| Ultralytics 기록 | 8.4.184 | 8.4.183 |
| 입력/출력 | float32 `[1,3,640,640]` / `[1,8,8400]` | 동일 |
| 클래스 순서 | MCP정상·라벨누락·카메라정상·렌즈누락 | 동일 |
| 그래프 | opset18·노드368·initializer222·end2endFalse | 동일 구조 |

이전 브랜치best.onnx의SHA는 `d71e7bcd6674afb1875edee332fca68161ad528a672afa15149f496d0edb596a`이며 현재 실행 모델과도 구분한다. 새PT의SHA는 `38171f2044b56c84d09d8ebdbd8634be776a8397f234fa58c7a48a168d270a8c`다. PT는 실행하거나 역직렬화하지 않았다. ONNX는 protobuf 메타데이터/구조만 읽었다.

입출력·클래스·내장NMS 없음은 현재 `vision/runtime/automatic/yolo_top_inspector.cpp`의 요구 형식과 정적으로 일치한다. 그러나 이번에 새 ONNX를 OpenCV로 실행하거나 정확도·PT/ONNX 결과 일치를 시험하지 않았다.

**현재 MFC에는 새 모델이 자동 적용되지 않는다.** 실제 Release INI의 ModelConfig → `integration/pc/config/yolo.yml` → 고정 assets 파일을 사용한다. 현재 버전은 `YOLO26n-28aeacd-20261021`, 기준은 `whole-product-4classes-conf060-qualified-v2`다. 모델을 실제 적용할 때는 이전 모델 보존·새 파일/모델 식별자·YAML·`work_recipes.ini` 세 대응 목록을 함께 확인해야 한다. 파일만 덮어쓰면 새 결과에 옛 버전명을 붙일 수 있으므로 이번에는 바꾸지 않았다.

## 문서와 검토 판단

README/PROJECT_STATUS는 새600장과10/23 모델 정보를 반영했다. `WORK_REPORT.md`는10/20의120장·이전 모델12장 추론 시험 기록으로 그대로다. 새README의 일부 독립 수동 프로그램·아직 미연동 설명도 과거 제출물 맥락이며 현재 통합 MFC의 기능 유무를 뜻하지 않는다. 이전12장 정답 일치를 새 모델 성능으로 사용하지 않는다.

데이터 형식·클래스/모델 구조에서 현재 통합을 즉시 막는 변경은 발견하지 못했다. 새 학습 모델·데이터를 공유하는 변경으로 기존 공정/연결 코드를 바꾸지 않는다. 새 모델의 정확도 향상이나 실물 분류 성공은 확인 불가다. 실제 적용은 별도 지시 뒤 저장 사진 비교/실제 제품 확인으로 검증할 항목이며 이미 완료한 카메라/Arduino 개별 개발을 되돌리는 작업은 아니다.

조사 근거는 로컬 `build/verification/yolo-review-20261023/`의 `all-changes.json`, `remote-tree.json`, `model-metadata.json`, `weights-comparison.json`, `dataset-audit.json`, 커밋 고정 snapshot에 보존한다. Git 커밋·푸시·PR·병합·기존 작업 브랜치 갱신은 하지 않았다.
