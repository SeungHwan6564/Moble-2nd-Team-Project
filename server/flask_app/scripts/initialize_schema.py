"""Create nine tables only in an empty database, or validate existing tables."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from app.database_tools import create_database_tool_app
from app.schema import initialize_schema


def main():
    app = create_database_tool_app()
    with app.app_context():
        print("Schema:", initialize_schema())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
