# 2026-10-23 TOP YOLO 비교 실험 후보

홍석민 `feature/yolo`의 고정 커밋 `d8a73329928a91f57b7cd0f8e64f2261d0bb163f`에서 모델 두 파일만 반입했다. 데이터셋·학습 스크립트·다른 담당 코드는 가져오지 않았다. SHA256과 원본 경로는 `MODEL_SOURCE.json`에 기록했다.

| 파일 | 용도 |
| --- | --- |
| `best.onnx` | 이후 MFC/OpenCV 검사에 사용할 새 후보 모델 |
| `best.pt` | 대응 학습 체크포인트 보존. 현재 MFC가 직접 읽는 파일은 아님 |
| `yolo.yml` | 이 후보 모델을 지정하는 비활성 설정 |
| `work_recipes.ini` | 후보 모델 버전과 대응하는 별도 로컬 레시피 목록 |

현재 MFC는 이 폴더를 선택하지 않았다. 기존 `integration/pc/assets/top_yolo_46fd595.onnx`와 기본 설정을 유지한다. 단순히 이 폴더를 반입했다고 현재 검사가 바뀌지는 않는다.

새 모델 ID는 `YOLO26n-d8a7332-20261023-candidate`, 후보 레시피 버전은 `candidate-d8a7332`다. 검출/판정/NMS 수치와 혼합 자동 인식·SIDE 정책은 기존 그대로다. `criteria_version`의 `qualified-v2`는 기존 판정 규칙 이름이며 새 모델 정확도가 검증됐다는 뜻이 아니다. 실제 추론/성능 비교는 아직 하지 않았다.

적용/복귀와 기존 작업 보존 방법은 저장소 루트의 `docs/YOLO_MODEL_SWITCH_20261023.md`를 읽는다. 운영 INI·작업·장비는 자동 변경하지 않는다.
