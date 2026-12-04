"""Check the API read connection; never initialize or query MySQL directly."""
from pathlib import Path
import sys
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from app import create_app


def main():
    app = create_app()
    response = app.test_client().get("/api/ready")
    if response.status_code != 200:
        print(response.json["error"]["message"])
        return 1
    print("API database read connection confirmed. Storage and schema readiness are separate.")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
