"""Load the small synthetic fixture only into nine EMPTY business tables."""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from sqlalchemy import DateTime, func
from app.database_tools import create_database_tool_app
from app.extensions import db
from app.schema import BUSINESS_TABLES, validate_schema


def load_test_data(path):
    validate_schema()
    dataset = json.loads(Path(path).read_text(encoding="utf-8"))
    if dataset.get("schema_version") != "nine-business-tables-v1" or set(dataset.get("tables", {})) != set(BUSINESS_TABLES):
        raise ValueError("Fixture must describe exactly the 9 approved business tables.")
    counts = {}
    with db.session.begin():
        for name in BUSINESS_TABLES:
            count = db.session.scalar(db.select(func.count()).select_from(db.metadata.tables[name]))
            if count:
                raise RuntimeError("Existing records found. Nothing was added, replaced or deleted.")
        for table in db.metadata.sorted_tables:
            rows = dataset["tables"][table.name]
            if not isinstance(rows, list) or len(rows) > 100:
                raise ValueError("Only a small test fixture is allowed.")
            values = []
            for original in rows:
                if not isinstance(original, dict) or set(original) - set(table.columns.keys()):
                    raise ValueError("Unknown fixture fields.")
                row = dict(original)
                for column in table.columns:
                    if isinstance(column.type, DateTime) and row.get(column.name) is not None:
                        value = datetime.fromisoformat(row[column.name].replace("Z", "+00:00"))
                        if value.tzinfo is None:
                            raise ValueError("Fixture times require a timezone.")
                        row[column.name] = value.astimezone(timezone.utc).replace(tzinfo=None)
                values.append(row)
            if values:
                db.session.execute(table.insert(), values)
            counts[table.name] = len(values)
    return counts


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", type=Path, default=ROOT.parent / "database" / "seed_test_data.json")
    args = parser.parse_args()
    app = create_database_tool_app()
    with app.app_context():
        try:
            result = load_test_data(args.data)
        except (ValueError, RuntimeError) as error:
            print(error)
            return 1
        print("Synthetic fixture loaded:", result)
        print("3 passages: OK 1 / NG 1 / UNDECIDABLE 1. All values are simulated.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
