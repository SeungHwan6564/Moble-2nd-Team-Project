from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy

import pytest
from sqlalchemy import func

from app.extensions import db
from app.models import DefectDetail, InspectionResult, Passage


def finalize(client, passage_id, judgment="NG", suffix=""):
    return client.post(f"/api/passages/{passage_id}/finalization", json={
        "request_id": f"final-{passage_id}{suffix}", "final_judgment": judgment,
        "policy_version": "test-manual-v1", "source": "SIMULATOR"})


def test_health_ready_catalog(client):
    assert client.get("/api/health").status_code == 200
    assert client.get("/api/ready").json["data"]["schema"] == "available"
    for path in ("/api/health", "/api/ready", "/api/catalog", "/api/passages", "/api/inspections"):
        original = client.get(path)
        trailing_slash = client.get(path + "/")
        assert trailing_slash.status_code == 200
        assert trailing_slash.json == original.json
    catalog = client.get("/api/catalog").json["data"]
    assert len(catalog["components"]) == 2
    assert set(catalog["components"]["MCP3008"]) == {"LABEL_MISSING", "PIN_MISSING"}
    assert set(catalog["components"]["RASPBERRY_PI_CAMERA_MODULE"]) == {"LENS_MISSING"}


def test_full_flow_multiple_defects_and_utc(client, inspection):
    response = client.post("/api/inspections", json=inspection)
    assert response.status_code == 201, response.json
    data = response.json["data"]
    assert len(data["defects"]) == 2
    assert data["inspected_at"] == "2026-10-16T01:00:00.000000Z"
    assert client.get(f"/api/inspections/{data['id']}").json["data"] == data
    assert client.get("/api/inspections?passage_id=" + str(inspection["passage_id"])).json["pagination"]["total"] == 1
    assert finalize(client, inspection["passage_id"]).status_code == 201
    stats = client.get("/api/statistics?undecidable_policy=exclude").json["data"]["overall"]
    assert stats["ng_count"] == 1  # 불량 상세 2개를 불량 소자 2개로 세지 않는다.
    assert stats["defect_rate_percent"] == 100


@pytest.mark.parametrize("endpoint,payload", [
    ("/api/work-orders", {"request_id": "same", "name": "작업"}),
])
def test_idempotent_order(client, endpoint, payload):
    first = client.post(endpoint, json=payload)
    again = client.post(endpoint, json=payload)
    assert first.status_code == 201 and again.status_code == 200
    assert first.json["data"]["id"] == again.json["data"]["id"]
    assert again.json["replayed"] is True
    changed = dict(payload, name="다른 작업")
    assert client.post(endpoint, json=changed).status_code == 409


def test_passage_idempotency(client, passage):
    body = {"request_id": "test-passage", "work_order_id": passage["work_order_id"], "component_type": "MCP3008"}
    assert client.post("/api/passages", json=body).json["data"]["id"] == passage["id"]
    body["component_type"] = "RASPBERRY_PI_CAMERA_MODULE"
    assert client.post("/api/passages", json=body).status_code == 409


def test_inspection_replay_conflict_and_after_finalization(client, inspection, app):
    first = client.post("/api/inspections", json=inspection)
    assert finalize(client, inspection["passage_id"]).status_code == 201
    again = client.post("/api/inspections", json=inspection)
    assert again.status_code == 200 and again.json["data"]["id"] == first.json["data"]["id"]
    assert client.post("/api/inspections", json=dict(inspection, criteria_version="other")).status_code == 409
    assert client.post("/api/inspections", json=dict(inspection, request_id="new")).status_code == 409
    with app.app_context():
        assert db.session.scalar(db.select(func.count(InspectionResult.id))) == 1
        assert db.session.scalar(db.select(func.count(DefectDetail.id))) == 2


@pytest.mark.parametrize("field,value", [
    ("confidence", True), ("confidence", -0.1), ("confidence", 1.1), ("confidence", float("nan")),
    ("position", "BOTTOM"), ("judgment", "PASS"), ("inspected_at", "2026-10-16T10:00:00"),
    ("passage_id", True), ("source", ""), ("measurements", []), ("request_id", "한글"),
])
def test_invalid_fields(client, inspection, field, value):
    response = client.post("/api/inspections", json=dict(inspection, **{field: value}))
    assert response.status_code == 400, response.json


def test_invalid_defect_rolls_back_whole_request(client, inspection, app):
    invalid = deepcopy(inspection)
    invalid["defects"].append({"defect_type": "LENS_MISSING"})
    assert client.post("/api/inspections", json=invalid).status_code == 400
    with app.app_context():
        assert db.session.scalar(db.select(func.count(InspectionResult.id))) == 0
        assert db.session.scalar(db.select(func.count(DefectDetail.id))) == 0


def test_json_errors_missing_unknown_and_not_found(client, inspection):
    assert client.post("/api/inspections", data="text").status_code == 415
    assert client.post("/api/inspections", data="{", content_type="application/json").status_code == 400
    assert client.post("/api/inspections", json=[]).status_code == 400
    assert client.post("/api/inspections", json={}).status_code == 400
    assert client.post("/api/inspections", json=dict(inspection, unexpected=1)).status_code == 400
    assert client.post("/api/inspections", json=dict(inspection, passage_id=2_147_483_647)).status_code == 404
    assert client.get("/api/inspections/2147483647").status_code == 404
    assert client.get("/api/not-found").is_json


def test_finalization_is_explicit_and_immutable(client, inspection, passage):
    assert finalize(client, passage["id"]).json["error"]["code"] == "NO_INSPECTIONS"
    client.post("/api/inspections", json=inspection)
    assert client.get(f"/api/passages/{passage['id']}").json["data"]["final_judgment"] is None
    assert finalize(client, passage["id"]).status_code == 201
    assert finalize(client, passage["id"]).json["replayed"] is True
    assert finalize(client, passage["id"], "OK").status_code == 409


def test_statistics_policies_filters_and_pending(client, passage, inspection):
    order_id = passage["work_order_id"]
    for index, judgment in enumerate(("NG", "OK", "UNDECIDABLE", None)):
        record = passage if index == 0 else client.post("/api/passages", json={
            "request_id": f"passage-{index}", "work_order_id": order_id, "component_type": "MCP3008"}).json["data"]
        if judgment:
            data = dict(inspection, request_id=f"inspection-{index}", passage_id=record["id"], judgment=judgment,
                        defects=inspection["defects"] if judgment == "NG" else [])
            assert client.post("/api/inspections", json=data).status_code == 201
            assert finalize(client, record["id"], judgment).status_code == 201
    unspecified = client.get("/api/statistics").json["data"]["overall"]
    assert unspecified["defect_rate_percent"] is None and unspecified["denominator"] is None
    excluded = client.get("/api/statistics?undecidable_policy=exclude").json["data"]["overall"]
    included = client.get("/api/statistics?undecidable_policy=include").json["data"]["overall"]
    assert excluded["defect_rate_percent"] == 50 and excluded["denominator"] == 2
    assert included["defect_rate_percent"] == 33.3333 and included["denominator"] == 3
    assert excluded["total_count"] == 4 and excluded["in_progress_count"] == 1
    filtered = client.get("/api/statistics/components?component_type=RASPBERRY_PI_CAMERA_MODULE&undecidable_policy=exclude").json["data"]
    assert len(filtered["components"]) == 1 and filtered["overall"]["total_count"] == 0
    assert client.get("/api/statistics?work_order_id=2147483647").json["data"]["overall"]["total_count"] == 0


def test_time_filters_and_pagination(client, inspection):
    client.post("/api/inspections", json=inspection)
    assert client.get("/api/inspections?from=2026-10-16T01:00:00Z&to=2026-10-16T01:00:01Z").json["pagination"]["total"] == 1
    assert client.get("/api/inspections?to=2026-10-16T01:00:00Z").json["pagination"]["total"] == 0
    for query in ("per_page=101", "page=0", "page=no", "from=wrong", "from=2026-10-17T00:00:00Z&to=2026-10-16T00:00:00Z"):
        assert client.get("/api/inspections?" + query).status_code == 400


def test_retransmission_race_mysql(app, inspection):
    with app.app_context():
        if db.engine.dialect.name != "mysql":
            pytest.skip("행 잠금과 동시 삽입은 MySQL에서 검증한다")

    def send(_):
        with app.test_client() as test_client:
            result = test_client.post("/api/inspections", json=inspection)
            return result.status_code, result.json
    with ThreadPoolExecutor(max_workers=4) as executor:
        results = list(executor.map(send, range(4)))
    assert sorted(status for status, _ in results) == [200, 200, 200, 201], results
    assert len({body["data"]["id"] for _, body in results}) == 1
