
from pathlib import Path
from ultralytics import YOLO
import torch

# ==================================
# 1. 프로젝트 경로 설정
# ==================================
BASE_DIR = Path(r"C:\Users\moble\windows_v1.8.1")

DATASET_DIR = BASE_DIR / "dataset"
DATA_YAML = DATASET_DIR / "data.yaml"

# ==================================
# 2. 데이터셋 확인
# ==================================
if not DATA_YAML.exists():
    raise FileNotFoundError(
        f"data.yaml 파일이 없습니다: {DATA_YAML}"
    )

for split in ["train", "val", "test"]:

    image_dir = DATASET_DIR / "images" / split
    label_dir = DATASET_DIR / "labels" / split

    if not image_dir.exists() or not label_dir.exists():
        raise FileNotFoundError(
            f"{split} 이미지/라벨 폴더를 확인하세요."
        )

    images = sorted(
        p for p in image_dir.iterdir()
        if p.suffix.lower() in [".jpg", ".jpeg", ".png"]
    )

    print(f"{split}: {len(images)}장")

    if not images:
        raise ValueError(f"{split} 사진이 없습니다.")

    for image in images:
        label = label_dir / (image.stem + ".txt")

        if not label.exists():
            raise FileNotFoundError(
                f"라벨 누락: {label}"
            )

        for line in label.read_text(
            encoding="utf-8-sig"
        ).splitlines():

            if not line.strip():
                continue

            parts = line.split()

            if len(parts) != 5:
                raise ValueError(
                    f"라벨 형식 오류: {label}"
                )

            class_id = int(parts[0])

            if class_id not in range(4):
                raise ValueError(
                    f"클래스 번호 오류: {label}"
                )

# ==================================
# 3. GPU 사용 여부 확인
# ==================================
if torch.cuda.is_available():
    device = 0
    print("NVIDIA GPU 학습")
else:
    device = "cpu"
    print("CPU 학습")

# ==================================
# 4. YOLO 모델 불러오기
# ==================================
model = YOLO("yolo26n.pt")

# ==================================
# 5. YOLO 학습 실행
# ==================================
model.train(
    data=str(DATA_YAML),

    epochs=50,
    imgsz=640,
    batch=4,

    device=device,
    workers=0,

    patience=15,

    project=str(BASE_DIR / "runs" / "detect"),
    name="top_yolo_4classes",

    seed=42
)

# ==================================
# 6. 학습 완료
# ==================================
print("========================")
print("YOLO 학습 완료!")
print("모델 저장 위치:")
print(model.trainer.best)
print("========================")
