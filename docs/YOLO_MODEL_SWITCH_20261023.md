# 기존·신규 YOLO 모델 비교 준비 — 2026-10-23

사용자가 홍석민 새 모델 부분만 가져와 나중에 바꿔 가며 실험할 수 있는지 요청했다. 현재 사용 모델은 보존하고 새 ONNX/PT와 비활성 후보 설정만 준비했다. 이번에는 실제 모델 전환·MFC 재실행·카메라/COM·구동·운영 작업/검사 저장·Git 게시를 하지 않았다.

## 현재 상태

| 구분 | 현재 사용하는 기존 모델 | 새 비교 후보 |
| --- | --- | --- |
| 모델 파일 | `integration/pc/assets/top_yolo_46fd595.onnx` | `integration/pc/assets/candidates/yolo_d8a7332_20261023/best.onnx` |
| 대응 PT | 기존 학습 자료 보존 | 후보 폴더의 `best.pt` |
| 모델 ID | `YOLO26n-28aeacd-20261021` | `YOLO26n-d8a7332-20261023-candidate` |
| 모델 설정 | `integration/pc/config/yolo.yml` | 후보 폴더의 `yolo.yml` |
| 레시피 목록 | `integration/pc/config/work_recipes.ini` | 후보 폴더의 `work_recipes.ini` |
| 로컬 레시피 버전 | `qualified-v2` | `candidate-d8a7332` |
| 현재 선택 | 선택됨, 기존 Release INI 유지 | 선택 안 됨 |

새 모델 출처는 `feature/yolo` 커밋 `d8a73329928a91f57b7cd0f8e64f2261d0bb163f`다. 최신 브랜치가 나중에 바뀌어도 이 후보는 이 커밋의 파일을 사용한다. 이미지600장·학습 코드·다른 담당 소스를 통합하지 않았다.

## 실제 반입·검증

- ONNX9,855,247B, SHA256 `207b040d0ddfd58741e89354d20e1cfbe2582f9355f3c35d7f5affbe9b6bf337`.
- PT5,437,445B, SHA256 `38171f2044b56c84d09d8ebdbd8634be776a8397f234fa58c7a48a168d270a8c`.
- Git 고정 커밋에서 읽은 파일과 반입 파일의 해시 일치를 확인했다. ONNX float32입력[1,3,640,640]/출력[1,8,8400]과 클래스 순서가 기존 추론 계약에 정적으로 맞는다.
- 후보 YAML의 모델 경로가 같은 폴더 best.onnx를 가리키고 세 로컬 레시피의 모델/기준/자식 토큰이 모두 일치하는지 검사했다. 토큰64자 제한도 만족한다.
- 기존 assets모델·기본YAML/레시피·Release/Debug 실제INI·기존TOP모델자료7파일은 전후SHA가 같다. 새 후보 파일만 추가했다.
- 제품 코드 변경이 없어 MFC를 재빌드하지 않았다. 새 모델 실제 추론·정확도·실물/장시간 시험은 아직 하지 않았다. PT는 역직렬화하거나 실행하지 않았다.

새 모델 정확도가 더 좋다는 의미가 아니다. 기존 검출0.35/판정0.60/NMS0.45·640 letterbox·4클래스·qualified-v2 판정 규칙과 MCU 공정/라벨SIDE 정책을 바꾸지 않고 모델 가중치만 비교할 준비다.

## 나중에 새 모델로 바꿀 때

이 절차는 향후 적용 안내다. 이번에 자동 실행하지 않았다.

1. 진행 중 검사/회차와 출력을 끝내고 MFC를 종료한다. 실행 중 작업 기준이나 검사 중 모델을 덮어쓰지 않는다.
2. EXE 옆 `ManufacturingHMI.ini`를 보존한 뒤 `[Integration]`의 두 항목을 함께 아래로 바꾼다. Root·카메라·서버 주소·업로드 설정 등 다른 항목은 유지한다.

```ini
ModelConfig=integration/pc/assets/candidates/yolo_d8a7332_20261023/yolo.yml
RecipeCatalog=integration/pc/assets/candidates/yolo_d8a7332_20261023/work_recipes.ini
```

3. MFC를 다시 실행해야 새 모델과 목록을 읽는다. 작업·레시피 화면에서 선택하는 것만으로 ONNX가 바뀌지는 않는다.
4. 실제 운전/저장을 할 때는 후보 목록의 별도 `MIXED_AUTO@candidate-d8a7332` 작업을 사용한다. 기존 작업3의 `MIXED_AUTO@qualified-v2`를 새 모델로 재해석하지 않는다. 운영 작업 종료/생성·저장은 실제 비교 시험을 승인한 시점에 별도로 진행한다. 현재 작업3은 변경하지 않았다.
5. 두 품종은 여전히 TOP YOLO가 자동 인식한다. 제품을 바꿀 때마다 모델/레시피를 다시 고르는 구조를 추가하지 않았다.

후보 목록에서 기존 작업3의 토큰이 일치하지 않아 START가 차단되면, 제한을 우회하지 않고 작업과 선택한 후보 프로필을 맞춘다. 모델·목록 중 하나만 바꾸거나 새 모델을 옛 파일 이름에 덮어쓰지 않는다.

## 기존 모델로 돌아갈 때

회차/출력을 끝내고 MFC를 종료한 뒤 두 설정을 함께 복구한다.

```ini
ModelConfig=integration/pc/config/yolo.yml
RecipeCatalog=integration/pc/config/work_recipes.ini
```

재실행 후 기존 토큰의 작업을 확인한다. 재실행·재연결만으로 HOME/START/RESUME를 자동 실행하지 않는다. 후보 파일은 그대로 보존해 다음 실험에 다시 사용할 수 있다.

원본과 후보는 모델 ID와 레시피 토큰을 달리 기록하므로, 결과 비교 시 사진·실제 정답·모델·판정·물리 배출·DB 저장 성공을 각각 구분한다. 준비 근거는 로컬 `build/verification/yolo-model-staging-20261023/`에 보존했다.
