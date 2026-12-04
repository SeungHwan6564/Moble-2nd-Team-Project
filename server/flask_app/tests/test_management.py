import pytest


def test_sort_result_event_and_retransmission(client, inspection):
    passage_id = inspection["passage_id"]
    payload = {"request_id": "sort-001", "passage_id": passage_id, "target_route": "REJECT",
               "actual_route": "HOLD", "discharge_confirmed": True, "source": "SIMULATOR"}
    assert client.post("/api/sort-results", json=payload).status_code == 409
    client.post("/api/inspections", json=inspection)
    client.post(f"/api/passages/{passage_id}/finalization", json={"request_id": "final", "final_judgment": "NG", "policy_version": "test", "source": "SIMULATOR"})
    assert client.post("/api/sort-results", json=payload).status_code == 201
    assert client.post("/api/sort-results", json=payload).json["replayed"] is True
    assert client.get("/api/sort-results").json["pagination"]["total"] == 1
    event = {"request_id": "event-001", "device": "공정 모니터", "event_type": "TELEMETRY", "level": "INFO",
        "message": "가상 입력", "source": "SIMULATOR", "occurred_at": "2026-10-16T10:00:00+09:00",
        "sensor_state": {"temperature_c": 26.4, "humidity_percent": 48.2},
        "motor_state": {"main": {"state": "RUN", "rpm": 120}}}
    assert client.post("/api/equipment-events", json=event).status_code == 201
    assert client.post("/api/equipment-events", json=event).json["replayed"] is True
    assert client.post("/api/equipment-events", json=dict(event, request_id="bad", sensor_state={"humidity_percent": 101})).status_code == 400
    assert client.get("/api/equipment-events").json["pagination"]["total"] == 1


def test_alert_rule_creation_validation_and_minimum_count(client):
    rule = {"request_id": "rule-001", "name": "가상 핀 점검", "component_type": "MCP3008", "defect_type": "PIN_MISSING",
        "window_minutes": 60, "minimum_count": 10, "threshold_percent": 5, "undecidable_policy": "exclude", "position": "LEFT"}
    created = client.post("/api/alert-rules", json=rule)
    assert created.status_code == 201
    identifier = created.json["data"]["id"]
    assert client.post("/api/alert-rules", json=rule).json["replayed"] is True
    assert client.post("/api/alert-rules", json=dict(rule, request_id="bad", defect_type="LENS_MISSING")).status_code == 400
    evaluated = client.post(f"/api/alert-rules/{identifier}/evaluate", json={})
    assert evaluated.json["data"]["status"] == "INSUFFICIENT_DATA"
    assert client.patch(f"/api/alert-rules/{identifier}", json={"enabled": False}).status_code == 200
    assert client.post(f"/api/alert-rules/{identifier}/evaluate", json={}).json["data"]["status"] == "DISABLED"


def test_work_order_completion_requires_no_pending_passage(client, passage):
    path = f"/api/work-orders/{passage['work_order_id']}"
    assert client.patch(path, json={"status": "COMPLETED"}).status_code == 409
    cancelled = client.patch(path, json={"status": "CANCELLED"})
    assert cancelled.status_code == 200 and cancelled.json["data"]["ended_at"]
    assert client.patch(path, json={"status": "RUNNING"}).status_code == 409
