"""폐기된 가상 예제를 백업한 다음 새 검사 범위로 교체한다. 실제 수신 기록은 삭제하지 않는다."""

from datetime import datetime
import json
from pathlib import Path
import secrets

from flask import current_app

from .catalog import COMPONENT_DEFECTS
from .extensions import db
from .models import (Alert, AlertAction, AlertRule, DefectDetail, EquipmentEvent,
                     InspectionResult, Passage, SortResult, WorkOrder)


def retire_legacy_demo():
    legacy_orders = set(db.session.scalars(db.select(WorkOrder.id).where(WorkOrder.request_id == "web-demo-v2")))
    passages = list(db.session.scalars(db.select(Passage)))
    invalid = {p.id for p in passages if p.component_type not in COMPONENT_DEFECTS}
    for order_id, passage_id, component, defect in db.session.execute(
        db.select(Passage.work_order_id, Passage.id, Passage.component_type, DefectDetail.defect_type)
        .join(InspectionResult, InspectionResult.passage_id == Passage.id)
        .join(DefectDetail, DefectDetail.inspection_result_id == InspectionResult.id)
    ):
        if defect not in COMPONENT_DEFECTS.get(component, {}):
            invalid.add(passage_id)
    legacy_orders.update(p.work_order_id for p in passages if p.id in invalid)
    rules = [rule for rule in db.session.scalars(db.select(AlertRule))
             if rule.request_id.startswith("web-demo-v2-") or rule.defect_type not in COMPONENT_DEFECTS.get(rule.component_type, {})]
    if not legacy_orders and not rules:
        return None

    records = [p for p in passages if p.work_order_id in legacy_orders]
    ids = [p.id for p in records]
    inspections = list(db.session.scalars(db.select(InspectionResult).where(InspectionResult.passage_id.in_(ids))))
    sorts = list(db.session.scalars(db.select(SortResult).where(SortResult.passage_id.in_(ids))))
    alerts = list(db.session.scalars(db.select(Alert).where(Alert.rule_id.in_([rule.id for rule in rules]))))
    allowed = {"SIMULATOR", "POSTMAN_SIMULATOR"}
    orders = list(db.session.scalars(db.select(WorkOrder).where(WorkOrder.id.in_(legacy_orders))))
    if (any(not (order.request_id == "web-demo-v2" or order.request_id.startswith("demo-") or order.name.startswith("[가상]")) for order in orders)
        or any(p.finalization_source not in allowed | {None} for p in records)
        or any(item.source not in allowed for item in inspections + sorts + alerts)
        or any(not rule.request_id.startswith("web-demo-v2-") for rule in rules)):
        raise RuntimeError("폐기 기준에 시뮬레이터 이외의 기록 또는 사용자 규칙이 있습니다. 자동 삭제하지 않습니다.")

    # ORM 관계를 통한 삭제 대신 FK의 자식→부모 순서를 명시한다. 전체 업무 데이터 백업을 먼저 확정한다.
    folder = Path(current_app.config.get("DEMO_ARCHIVE_DIR") or Path(current_app.instance_path) / "archives")
    folder.mkdir(parents=True, exist_ok=True)
    archive = folder / ("before-two-component-scope-" + datetime.now().strftime("%Y%m%d-%H%M%S") + "-" + secrets.token_hex(3) + ".json")
    backup = {table.name: [dict(row) for row in db.session.execute(table.select()).mappings()]
              for table in db.metadata.sorted_tables}
    with archive.open("x", encoding="utf-8") as stream:
        json.dump({"reason": "가상 검사 범위를 MCP3008·카메라 모듈의 누락 검사로 축소",
                   "datetime_encoding": "ISO8601 UTC (naive database values)", "tables": backup},
                  stream, ensure_ascii=False, indent=2,
                  default=lambda value: value.isoformat() if isinstance(value, datetime) else value)
    inspection_ids = [item.id for item in inspections]
    alert_ids = [item.id for item in alerts]
    db.session.execute(db.delete(AlertAction).where(AlertAction.alert_id.in_(alert_ids)))
    db.session.execute(db.delete(Alert).where(Alert.id.in_(alert_ids)))
    db.session.execute(db.delete(AlertRule).where(AlertRule.id.in_([rule.id for rule in rules])))
    db.session.execute(db.delete(DefectDetail).where(DefectDetail.inspection_result_id.in_(inspection_ids)))
    db.session.execute(db.delete(InspectionResult).where(InspectionResult.id.in_(inspection_ids)))
    db.session.execute(db.delete(SortResult).where(SortResult.passage_id.in_(ids)))
    db.session.execute(db.delete(Passage).where(Passage.id.in_(ids)))
    db.session.execute(db.delete(WorkOrder).where(WorkOrder.id.in_(legacy_orders)))
    db.session.execute(db.delete(EquipmentEvent).where(EquipmentEvent.source == "SIMULATOR",
        db.or_(EquipmentEvent.request_id.startswith("web-demo-v2-"), EquipmentEvent.request_id.startswith("telemetry-demo-"))))
    db.session.commit()
    return str(archive)
