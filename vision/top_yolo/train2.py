
from pathlib import Path
from ultralytics import YOLO
import torch

def main():
    if not torch.cuda.is_available():
        raise RuntimeError(
            "CUDA GPU를 사용할 수 없습니다."
        )

    print("GPU 학습 시작!")
    print("GPU 이름:", torch.cuda.get_device_name(0))

    BASE_DIR = Path(__file__).resolve().parent

    model = YOLO("yolo26n.pt")

    model.train(
        data=str(BASE_DIR / "dataset" / "data.yaml"),
        epochs=50,
        imgsz=640,
        batch=4,
        device=0,
        workers=0,
        patience=15,
        project=str(BASE_DIR / "runs" / "detect"),
        name="top_yolo_gpu"
    )

    print("GPU 학습 완료!")

if __name__ == "__main__":
    main()