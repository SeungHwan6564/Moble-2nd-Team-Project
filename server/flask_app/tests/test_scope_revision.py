import json
from pathlib import Path

import pytest
from sqlalchemy import func

from app.demo_upgrade import retire_legacy_demo
from app.extensions import db
from app.models import DefectDetail, InspectionResult, Passage, WorkOrder


@pytest.mark.parametrize("component", ["WIFI_MODULE", "CAPACITOR"])
def test_removed_components_are_rejected(client, passage, component):
    response = client.post("/api/passages", json={"request_id": "removed-component", "work_order_id": passage["work_order_id"], "component_type": component})
    assert response.status_code == 400


@pytest.mark.parametrize("defect", ["PIN_BENT", "LABEL_MISALIGNED", "CHIP_MISSING", "LENS_MISALIGNED", "TERMINAL_MISSING"])
def test_removed_defects_are_rejected(client, inspection, defect):
    assert client.post("/api/inspections", json=dict(inspection, defects=[{"defect_type": defect}])).status_code == 400


def test_top_classification_cannot_record_missing_defects(client, inspection):
    response = client.post("/api/inspections", json=dict(inspection, position="TOP"))
    assert response.status_code == 400
    classification = dict(inspection, position="TOP", inspection_item="COMPONENT_CLASSIFICATION", judgment="OK", defects=[],
                          measurements={"simulated": True, "planned_method": "YOLO", "predicted_component": "MCP3008"})
    assert client.post("/api/inspections", json=classification).status_code == 201


def test_demo_only_contains_new_scope_and_distinct_stage_roles(client, app):
    client.get("/")
    with client.session_transaction() as session:
        headers = {"X-CSRF-Token": session["csrf_token"]}
    assert client.post("/api/dashboard/demo", json={}, headers=headers).status_code == 200
    with app.app_context():
        assert set(db.session.scalars(db.select(Passage.component_type).distinct())) == {"MCP3008", "RASPBERRY_PI_CAMERA_MODULE"}
        assert set(db.session.scalars(db.select(DefectDetail.defect_type).distinct())) == {"LABEL_MISSING", "PIN_MISSING", "LENS_MISSING"}
        top = list(db.session.scalars(db.select(InspectionResult).where(InspectionResult.position == "TOP")))
        assert len(top) == 168
        assert all(i.inspection_item == "COMPONENT_CLASSIFICATION" and not i.defects and i.measurements["planned_method"] == "YOLO" for i in top)
        sides = list(db.session.scalars(db.select(InspectionResult).where(InspectionResult.position != "TOP")))
        assert all(i.inspection_item == "MISSING_CHECK" and i.measurements["planned_method"] == "OpenCV" for i in sides)
        assert any(len(i.defects) > 1 and {d.defect_type for d in i.defects} == {"PIN_MISSING"} for i in sides)
    assert client.get("/api/dashboard/operations").json["data"]["inspection_plan"]["status"] == "PLANNED_NOT_CONNECTED"


def test_legacy_demo_retirement_backs_up_and_is_idempotent(app, tmp_path):
    with app.app_context():
        app.config["DEMO_ARCHIVE_DIR"] = str(tmp_path)
        order = WorkOrder(request_id="web-demo-v2", payload_hash="old", name="[가상] 이전 기준")
        db.session.add(order)
        db.session.flush()
        db.session.add(Passage(request_id="old-wifi", payload_hash="old", work_order_id=order.id, component_type="WIFI_MODULE"))
        db.session.commit()
        archive = retire_legacy_demo()
        backup = json.loads(Path(archive).read_text(encoding="utf-8"))
        assert backup["tables"]["passages"][0]["component_type"] == "WIFI_MODULE"
        assert db.session.scalar(db.select(func.count(WorkOrder.id))) == 0
        assert retire_legacy_demo() is None


def test_retirement_preserves_non_simulator_records(app, tmp_path):
    with app.app_context():
        app.config["DEMO_ARCHIVE_DIR"] = str(tmp_path)
        order = WorkOrder(request_id="web-demo-v2", payload_hash="old", name="보존할 기록")
        db.session.add(order)
        db.session.flush()
        passage = Passage(request_id="old-camera", payload_hash="old", work_order_id=order.id, component_type="CAPACITOR", finalization_source="EXTERNAL_INPUT")
        db.session.add(passage)
        db.session.commit()
        with pytest.raises(RuntimeError, match="자동 삭제하지 않습니다"):
            retire_legacy_demo()
        assert db.session.get(Passage, passage.id) is not None
