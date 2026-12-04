from collections import Counter

import pytest
from sqlalchemy import func

from app.extensions import db
from app.models import (Alert, AlertAction, AlertRule, DefectDetail, EquipmentEvent,
                       InspectionResult, Passage, SortResult, WorkOrder)


def browser_headers(client):
    assert client.get("/").status_code == 200
    with client.session_transaction() as session:
        return {"X-CSRF-Token": session["csrf_token"]}


def seed(client):
    headers = browser_headers(client)
    response = client.post("/api/dashboard/demo", json={}, headers=headers)
    assert response.status_code == 200, response.json
    return headers, response.json["data"]


@pytest.mark.parametrize("path", ["/", "/operations", "/inspections", "/analytics", "/alerts", "/equipment", "/criteria"])
def test_real_flask_pages(client, path):
    response = client.get(path)
    assert response.status_code == 200
    assert response.content_type.startswith("text/html")
    assert "실제 측정값이 아닙니다" in response.text
    assert "dashboard.js" in response.text


def test_csrf_and_empty_dashboard(client):
    assert client.post("/api/dashboard/demo", json={}).status_code == 403
    snapshot = client.get("/api/dashboard/snapshot").json["data"]
    assert snapshot["overall"]["total_count"] == 0
    assert snapshot["overall"]["defect_rate_percent"] is None
    assert snapshot["hardware_connected"] is False
    assert client.get("/api/dashboard/operations").json["data"]["telemetry"] is None


def test_seed_all_nine_tables_is_idempotent_and_sourced(client, app):
    headers, result = seed(client)
    assert result["passages_added"] == 170 and result["created"] is True
    with app.app_context():
        for model in (WorkOrder, Passage, InspectionResult, DefectDetail, SortResult, EquipmentEvent, AlertRule, Alert, AlertAction):
            assert db.session.scalar(db.select(func.count(model.id))) > 0, model.__tablename__
        before = db.session.scalar(db.select(func.count(Passage.id)))
    again = client.post("/api/dashboard/demo", json={}, headers=headers)
    assert again.json["data"]["created"] is False
    with app.app_context():
        assert db.session.scalar(db.select(func.count(Passage.id))) == before
    snapshot = client.get("/api/dashboard/snapshot?range=all&per_page=50").json["data"]
    assert snapshot["overall"]["total_count"] == 170
    assert snapshot["overall"]["in_progress_count"] == 2
    assert snapshot["hardware_connected"] is False
    assert all(item["simulated"] for item in snapshot["passages"])
    assert all(item["source"] == "SIMULATOR" for item in snapshot["events"])
    assert len(snapshot["components"]) == 2
    assert snapshot["alert_counts"] == {"OPEN": 2, "ACKNOWLEDGED": 1}
    assert sum(item["total_count"] for item in snapshot["trend"]) == 170
    for component in snapshot["components"]:
        assert component["total_count"] == 85


def test_detail_filters_and_csv_export(client):
    seed(client)
    filtered = client.get("/api/dashboard/snapshot?component=MCP3008&range=all&judgment=NG").json["data"]
    assert len(filtered["components"]) == 1
    assert filtered["overall"]["total_count"] == 85
    assert filtered["overall"]["defect_rate_percent"] < 100
    assert filtered["pagination"]["total"] == filtered["overall"]["ng_count"]
    assert filtered["passages"] and all(item["final_judgment"] == "NG" for item in filtered["passages"])
    record = client.get("/api/dashboard/passages/" + str(filtered["passages"][0]["id"])).json["data"]
    assert record["inspections"] and record["defects"] and record["sort_result"]
    assert record["sort_results"][-1] == record["sort_result"]
    export = client.get("/api/dashboard/export.csv?component=MCP3008&range=all")
    assert export.status_code == 200 and export.content_type.startswith("text/csv")
    assert len(export.text.splitlines()) == 86
    for query in ("component=BAD", "policy=unknown", "range=custom&start=bad&end=bad", "range=custom&start=2026-10-20&end=2026-10-16"):
        assert client.get("/api/dashboard/snapshot?" + query).status_code == 400


def test_alert_action_history_snapshot_and_rule_evaluation(client):
    headers, _ = seed(client)
    alerts = client.get("/api/alerts?status=OPEN").json["data"]
    alert = alerts[0]
    payload = {"request_id": "acknowledge-one", "action_type": "ACKNOWLEDGE", "actor": "관리자", "note": "가상 점검을 시작합니다."}
    path = f"/api/dashboard/alerts/{alert['id']}/actions"
    assert client.post(path, json=payload).status_code == 403
    assert client.post(path, json=payload, headers=headers).status_code == 201
    assert client.post(path, json=payload, headers=headers).status_code == 200
    assert client.post(path, json=dict(payload, request_id="resolve-one", action_type="RESOLVE"), headers=headers).status_code == 201
    actions = client.get(f"/api/alerts/{alert['id']}/actions").json["data"]
    assert len(actions) == 2 and actions[-1]["action_type"] == "RESOLVE"
    resolved = client.get("/api/alerts?status=RESOLVED").json["data"][0]
    assert resolved["acknowledged_at"] and resolved["resolved_at"]
    assert resolved["rule_snapshot"]["threshold_percent"] == alert["threshold_percent"]
    result = client.post("/api/dashboard/alerts/evaluate", json={}, headers=headers)
    assert result.status_code == 200 and result.json["data"]["created_count"] == 1
    again = client.post("/api/dashboard/alerts/evaluate", json={}, headers=headers)
    assert again.json["data"]["created_count"] == 0


def test_environment_settings_and_virtual_scenarios(client):
    headers = browser_headers(client)
    limits = {"temperature_min": 18, "temperature_max": 32, "humidity_min": 30, "humidity_max": 65}
    assert client.post("/api/dashboard/monitoring/limits", json=limits, headers=headers).status_code == 200
    assert client.post("/api/dashboard/monitoring/limits", json=dict(limits, temperature_min=40), headers=headers).status_code == 400
    assert client.post("/api/dashboard/monitoring/limits", json=dict(limits, humidity_max=101), headers=headers).status_code == 400
    for scenario in ("normal", "temperature", "humidity", "motor", "sensor"):
        result = client.post("/api/dashboard/monitoring/scenario", json={"scenario": scenario}, headers=headers)
        assert result.status_code == 201 and result.json["data"]["source"] == "SIMULATOR"
    data = client.get("/api/dashboard/operations").json["data"]
    assert data["limits"] == limits and data["hardware_connected"] is False
    assert data["telemetry"]["sensor_state"]["inspection_sensor"] is None
    assert len(data["history"]) == 5
