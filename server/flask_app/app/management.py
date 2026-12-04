"""9개 초안 테이블의 설비·분류·알림 인터페이스. 개발 단계의 로컬 API."""

from datetime import timedelta
import math

from flask import Blueprint, jsonify, request
from sqlalchemy import func
from sqlalchemy.exc import IntegrityError

from . import validation as v
from .catalog import COMPONENT_DEFECTS, POSITIONS
from .dashboard import dashboard_api, record_alert_action
from .extensions import db
from .models import (Alert, AlertRule, DefectDetail, EquipmentEvent, InspectionResult,
                     Passage, SortResult, WorkOrder, utcnow)
from .presentation import COMPONENT_LABELS, DEFECT_LABELS
from .services import get_record, save_once

management_api = Blueprint("management_api", __name__, url_prefix="/api")


def boolean(value, name):
    if type(value) is not bool:
        raise v.ApiError(name + ": true 또는 false여야 합니다.")
    return value


def numeric(value, name, minimum=None, maximum=None):
    if type(value) not in (float, int) or not math.isfinite(value):
        raise v.ApiError(name + ": 유한한 숫자여야 합니다.")
    if (minimum is not None and value < minimum) or (maximum is not None and value > maximum):
        raise v.ApiError(name + ": 허용 범위를 벗어났습니다.")
    return float(value)


def listed(statement):
    page, per_page = v.pagination()
    result = db.paginate(statement, page=page, per_page=per_page, error_out=False)
    return jsonify(data=[item.to_dict() for item in result.items],
                   pagination={"page": page, "per_page": per_page, "total": result.total, "pages": result.pages})


@management_api.patch("/work-orders/<int:order_id>")
def update_order(order_id):
    body = v.json_body(("status",), ("ended_at",))
    status = v.choice(body["status"], "status", ("RUNNING", "COMPLETED", "CANCELLED"))
    ended = v.timestamp(body.get("ended_at"), "ended_at", optional=True)
    order = db.session.execute(db.select(WorkOrder).where(WorkOrder.id == order_id).with_for_update()).scalar_one_or_none()
    if order is None:
        raise v.ApiError("작업을 찾을 수 없습니다.", 404, "NOT_FOUND")
    if order.status == status:
        if ended is not None and ended != order.ended_at:
            raise v.ApiError("동일 상태의 종료 시각을 덮어쓰지 않습니다.", 409, "ORDER_STATE_CONFLICT")
        return jsonify(data=order.to_dict())
    if order.status != "RUNNING" or status == "RUNNING":
        raise v.ApiError("종료된 작업의 상태는 변경할 수 없습니다.", 409, "ORDER_STATE_CONFLICT")
    ended = ended or utcnow()
    if ended < order.started_at:
        raise v.ApiError("종료 시각은 시작 시각보다 이전일 수 없습니다.")
    pending = db.session.scalar(db.select(func.count(Passage.id)).where(Passage.work_order_id == order_id, Passage.final_judgment.is_(None)))
    if status == "COMPLETED" and pending:
        raise v.ApiError("검사 중인 회차가 있어 작업을 완료할 수 없습니다.", 409, "PASSAGES_IN_PROGRESS")
    order.status, order.ended_at = status, ended
    db.session.commit()
    return jsonify(data=order.to_dict())


@management_api.post("/sort-results")
def create_sort_result():
    body = v.json_body(("request_id", "passage_id", "target_route", "discharge_confirmed", "source"), ("actual_route", "completed_at"))
    routes = ("A", "B", "C", "D", "REJECT", "HOLD", "UNASSIGNED")
    data = {"request_id": v.request_id(body["request_id"]), "passage_id": v.integer(body["passage_id"], "passage_id"),
            "target_route": v.choice(body["target_route"], "target_route", routes),
            "actual_route": v.choice(body["actual_route"], "actual_route", routes) if body.get("actual_route") is not None else None,
            "discharge_confirmed": boolean(body["discharge_confirmed"], "discharge_confirmed"),
            "source": v.text(body["source"], "source"),
            "completed_at": v.timestamp(body.get("completed_at"), "completed_at", optional=True)}
    if data["discharge_confirmed"] and data["actual_route"] is None:
        raise v.ApiError("실제 배출이 확인되면 actual_route가 필요합니다.")

    def build():
        passage = get_record(Passage, data["passage_id"])
        if passage.final_judgment is None:
            raise v.ApiError("최종 판정 후 분류 결과를 기록해 주세요.", 409, "PASSAGE_IN_PROGRESS")
        return SortResult(**{key: value for key, value in data.items() if value is not None})
    item, created = save_once(SortResult, data, build)
    return jsonify(data=item.to_dict(), replayed=not created), 201 if created else 200


@management_api.get("/sort-results")
def sort_results():
    statement = v.time_filter(db.select(SortResult), SortResult.completed_at)
    passage = v.query_integer("passage_id")
    if passage:
        statement = statement.where(SortResult.passage_id == passage)
    return listed(statement.order_by(SortResult.completed_at.desc()))


@management_api.post("/equipment-events")
def create_equipment_event():
    body = v.json_body(("request_id", "device", "event_type", "level", "message", "source", "occurred_at"),
                       ("process_stage", "sensor_state", "motor_state", "servo_state", "error_code"))
    data = {"request_id": v.request_id(body["request_id"]), "device": v.text(body["device"], "device"),
        "event_type": v.text(body["event_type"], "event_type", 40),
        "level": v.choice(body["level"], "level", ("INFO", "WARNING", "ERROR")),
        "message": v.text(body["message"], "message", 500), "source": v.text(body["source"], "source"),
        "occurred_at": v.timestamp(body["occurred_at"], "occurred_at"),
        "process_stage": v.text(body.get("process_stage"), "process_stage", optional=True),
        "error_code": v.text(body.get("error_code"), "error_code", optional=True),
        **{key: v.measurements(body.get(key)) for key in ("sensor_state", "motor_state", "servo_state")}}
    if data["event_type"] == "TELEMETRY":
        sensors = data["sensor_state"] or {}
        for key in ("temperature_c", "humidity_percent"):
            if sensors.get(key) is not None:
                numeric(sensors[key], key, 0 if key == "humidity_percent" else None, 100 if key == "humidity_percent" else None)
        for key in ("entry_sensor", "inspection_sensor", "discharge_sensor", "fault_active"):
            if sensors.get(key) is not None:
                boolean(sensors[key], key)
        for motor in (data["motor_state"] or {}).values():
            if not isinstance(motor, dict):
                raise v.ApiError("각 모터 상태는 JSON 객체여야 합니다.")
            if "state" in motor:
                v.choice(motor["state"], "state", ("RUN", "STOP", "FAULT", "UNKNOWN"))
            for key in ("rpm", "current_a"):
                if motor.get(key) is not None:
                    numeric(motor[key], key, 0)
        for value in (data["servo_state"] or {}).values():
            if value is not None:
                numeric(value, "servo angle")
    item, created = save_once(EquipmentEvent, data, lambda: EquipmentEvent(**data))
    return jsonify(data=item.to_dict(), replayed=not created), 201 if created else 200


@management_api.get("/equipment-events")
def equipment_events():
    statement = v.time_filter(db.select(EquipmentEvent), EquipmentEvent.occurred_at)
    if "level" in request.args:
        statement = statement.where(EquipmentEvent.level == v.choice(request.args["level"], "level", ("INFO", "WARNING", "ERROR")))
    return listed(statement.order_by(EquipmentEvent.occurred_at.desc()))


@management_api.get("/alert-rules")
def alert_rules():
    return listed(db.select(AlertRule).order_by(AlertRule.id))


@management_api.post("/alert-rules")
def create_alert_rule():
    body = v.json_body(("request_id", "name", "component_type", "defect_type", "window_minutes", "minimum_count", "threshold_percent", "undecidable_policy"),
                       ("code", "enabled", "inspection_item", "position"))
    component = v.choice(body["component_type"], "component_type", COMPONENT_DEFECTS)
    data = {"request_id": v.request_id(body["request_id"]), "code": v.text(body.get("code", body["request_id"]), "code"),
        "name": v.text(body["name"], "name", 100), "component_type": component,
        "defect_type": v.choice(body["defect_type"], "defect_type", COMPONENT_DEFECTS[component]),
        "window_minutes": v.integer(body["window_minutes"], "window_minutes", 525600),
        "minimum_count": v.integer(body["minimum_count"], "minimum_count"),
        "threshold_percent": numeric(body["threshold_percent"], "threshold_percent", 0, 100),
        "undecidable_policy": v.choice(body["undecidable_policy"], "undecidable_policy", ("exclude", "include")),
        "enabled": boolean(body.get("enabled", True), "enabled"),
        "inspection_item": v.text(body.get("inspection_item"), "inspection_item", optional=True),
        "position": v.choice(body["position"], "position", POSITIONS) if body.get("position") is not None else None}
    item, created = save_once(AlertRule, data, lambda: AlertRule(**data))
    return jsonify(data=item.to_dict(), replayed=not created), 201 if created else 200


@management_api.patch("/alert-rules/<int:rule_id>")
def toggle_rule(rule_id):
    body = v.json_body(("enabled",))
    item = get_record(AlertRule, rule_id)
    item.enabled = boolean(body["enabled"], "enabled")
    db.session.commit()
    return jsonify(data=item.to_dict())


@management_api.get("/alerts")
def list_alerts():
    statement = v.time_filter(db.select(Alert), Alert.occurred_at)
    if "status" in request.args:
        statement = statement.where(Alert.status == v.choice(request.args["status"], "status", ("OPEN", "ACKNOWLEDGED", "RESOLVED")))
    return listed(statement.order_by(Alert.occurred_at.desc()))


management_api.add_url_rule("/alerts/<int:alert_id>/actions", view_func=record_alert_action, methods=["POST"])


@management_api.get("/alerts/<int:alert_id>/actions")
def alert_actions(alert_id):
    return jsonify(data=[action.to_dict() for action in get_record(Alert, alert_id).actions])


def evaluate_rule(rule_id):
    rule = db.session.execute(db.select(AlertRule).where(AlertRule.id == rule_id).with_for_update()).scalar_one_or_none()
    if rule is None:
        raise v.ApiError("알림 규칙을 찾을 수 없습니다.", 404, "NOT_FOUND")
    if not rule.enabled:
        return {"rule_id": rule.id, "status": "DISABLED", "created": False}
    now = utcnow()
    start = now - timedelta(minutes=rule.window_minutes)
    eligible_inspections = db.select(InspectionResult.passage_id)
    if rule.inspection_item:
        eligible_inspections = eligible_inspections.where(InspectionResult.inspection_item == rule.inspection_item)
    if rule.position:
        eligible_inspections = eligible_inspections.where(InspectionResult.position == rule.position)
    allowed = ("OK", "NG", "UNDECIDABLE") if rule.undecidable_policy == "include" else ("OK", "NG")
    conditions = [Passage.component_type == rule.component_type, Passage.created_at >= start, Passage.created_at <= now,
                  Passage.final_judgment.in_(allowed), Passage.id.in_(eligible_inspections)]
    denominator = db.session.scalar(db.select(func.count(Passage.id)).where(*conditions))
    defects_query = db.select(InspectionResult.passage_id).join(DefectDetail, DefectDetail.inspection_result_id == InspectionResult.id)
    defects_query = defects_query.where(DefectDetail.defect_type == rule.defect_type)
    if rule.inspection_item:
        defects_query = defects_query.where(InspectionResult.inspection_item == rule.inspection_item)
    if rule.position:
        defects_query = defects_query.where(InspectionResult.position == rule.position)
    numerator = db.session.scalar(db.select(func.count(Passage.id)).where(*conditions, Passage.id.in_(defects_query)))
    rate = numerator / denominator * 100 if denominator else None
    result = {"rule_id": rule.id, "defect_count": numerator, "valid_count": denominator, "defect_rate_percent": rate, "created": False}
    if denominator < rule.minimum_count:
        return dict(result, status="INSUFFICIENT_DATA")
    if rate is None or rate <= rule.threshold_percent:
        return dict(result, status="BELOW_THRESHOLD")
    existing = db.session.scalar(db.select(Alert).where(Alert.active_rule_key == f"rule:{rule.id}"))
    if existing:
        return dict(result, status="EXISTING_ALERT", alert_id=existing.id)
    non_simulated = db.session.scalar(db.select(func.count(Passage.id)).where(*conditions,
        Passage.finalization_source.not_in(("SIMULATOR", "POSTMAN_SIMULATOR"))))
    item = Alert(rule_id=rule.id, title=f"{COMPONENT_LABELS[rule.component_type]} · {DEFECT_LABELS[rule.defect_type]}",
        message="설정한 집계 구간의 불량 유형 발생률이 임계치를 초과했습니다.",
        check_guide=COMPONENT_DEFECTS[rule.component_type][rule.defect_type] + " 점검 필요",
        defect_count=numerator, valid_count=denominator, defect_rate_percent=round(rate, 4),
        threshold_percent=rule.threshold_percent, status="OPEN", severity="WARNING", window_start=start, window_end=now,
        source="SIMULATOR" if non_simulated == 0 else "RULE_ENGINE", active_rule_key=f"rule:{rule.id}", rule_snapshot=rule.to_dict())
    db.session.add(item)
    try:
        db.session.commit()
    except IntegrityError:
        db.session.rollback()
        existing = db.session.scalar(db.select(Alert).where(Alert.active_rule_key == f"rule:{rule.id}"))
        if existing:
            return dict(result, status="EXISTING_ALERT", alert_id=existing.id)
        raise
    return dict(result, status="CREATED", created=True, alert_id=item.id)


@management_api.post("/alert-rules/<int:rule_id>/evaluate")
def evaluate_single_rule(rule_id):
    v.json_body(())
    result = evaluate_rule(rule_id)
    db.session.commit()
    return jsonify(data=result), 201 if result["created"] else 200


@dashboard_api.post("/alerts/evaluate")
def evaluate_dashboard_rules():
    v.json_body(())
    identifiers = list(db.session.scalars(db.select(AlertRule.id).where(AlertRule.enabled.is_(True))))
    results = [evaluate_rule(identifier) for identifier in identifiers]
    db.session.commit()
    return jsonify(data={"evaluated_count": len(results), "created_count": sum(result["created"] for result in results), "results": results})
