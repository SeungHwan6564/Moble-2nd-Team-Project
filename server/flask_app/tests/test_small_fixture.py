import json
from pathlib import Path

import pytest
from sqlalchemy import func
from sqlalchemy.exc import IntegrityError

from app.extensions import db
from app.models import Passage
from scripts.load_test_data import load_test_data

FIXTURE = Path(__file__).resolve().parents[2] / "database" / "seed_test_data.json"


def test_small_fixture_and_repeat_refusal(app, client):
    with app.app_context():
        counts = load_test_data(FIXTURE)
        assert counts["passages"] == 3 and counts["inspection_results"] == 7
        assert sum(counts.values()) == 20
        with pytest.raises(RuntimeError, match="Existing records"):
            load_test_data(FIXTURE)
        assert db.session.scalar(db.select(func.count(Passage.id))) == 3
    overall = client.get("/api/statistics?undecidable_policy=exclude").json["data"]["overall"]
    assert overall["ok_count"] == overall["ng_count"] == overall["undecidable_count"] == 1
    assert overall["defect_rate_percent"] == 50
    assert client.get("/api/dashboard/snapshot?range=all").status_code == 200
    for pid in (1, 2, 3):
        assert client.get(f"/api/dashboard/passages/{pid}").status_code == 200
    camera = client.get('/api/dashboard/passages/3').json['data']
    assert [item['position'] for item in camera['inspections']] == ['TOP']
    assert camera['inspections'][0]['judgment'] == 'UNDECIDABLE'


def test_bad_fixture_rolls_back_every_table(app, tmp_path):
    data = json.loads(FIXTURE.read_text(encoding="utf-8"))
    data["tables"]["defect_details"][0]["inspection_result_id"] = 999999
    path = tmp_path / "bad.json"
    path.write_text(json.dumps(data), encoding="utf-8")
    with app.app_context():
        with pytest.raises(IntegrityError):
            load_test_data(path)
        for table in db.metadata.sorted_tables:
            assert db.session.scalar(db.select(func.count()).select_from(table)) == 0
