from datetime import datetime, timezone

from sqlalchemy.dialects.mysql import DATETIME, VARCHAR

from .extensions import db


def utcnow():
    # MySQL DATETIME에는 UTC로 정규화한 값을 저장한다.
    return datetime.now(timezone.utc).replace(tzinfo=None)


def iso(value):
    return value.isoformat(timespec="microseconds") + "Z" if value else None


timestamp_type = db.DateTime().with_variant(DATETIME(fsp=6), "mysql")
request_id_type = db.String(64).with_variant(VARCHAR(64, collation="utf8mb4_bin"), "mysql")
table_options = {"mysql_engine": "InnoDB", "mysql_charset": "utf8mb4"}


class RequestRecord:
    id = db.Column(db.Integer, primary_key=True)
    request_id = db.Column(request_id_type, nullable=False, unique=True)
    payload_hash = db.Column(db.String(64), nullable=False)


class WorkOrder(RequestRecord, db.Model):
    __tablename__ = "work_orders"
    __table_args__ = (db.CheckConstraint("status IN ('RUNNING','COMPLETED','CANCELLED')", name="status"),
        db.CheckConstraint("ended_at IS NULL OR ended_at >= started_at", name="time_order"), table_options)
    name = db.Column(db.String(100), nullable=False)
    recipe_version = db.Column(db.String(64))
    started_at = db.Column(timestamp_type, nullable=False, default=utcnow)
    created_at = db.Column(timestamp_type, nullable=False, default=utcnow, index=True)
    ended_at = db.Column(timestamp_type)
    status = db.Column(db.String(16), nullable=False, default="RUNNING", server_default="RUNNING")

    def to_dict(self):
        return {"id": self.id, "request_id": self.request_id, "name": self.name,
                "recipe_version": self.recipe_version, "started_at": iso(self.started_at),
                "created_at": iso(self.created_at), "ended_at": iso(self.ended_at), "status": self.status}


class Passage(RequestRecord, db.Model):
    __tablename__ = "passages"
    __table_args__ = (
        db.CheckConstraint("final_judgment IS NULL OR final_judgment IN ('OK','NG','UNDECIDABLE')", name="judgment"),
        db.Index("ix_passages_component_created", "component_type", "created_at"),
        table_options,
    )
    work_order_id = db.Column(db.Integer, db.ForeignKey("work_orders.id", ondelete="RESTRICT"), nullable=False, index=True)
    component_type = db.Column(db.String(40), nullable=False)
    created_at = db.Column(timestamp_type, nullable=False, default=utcnow, index=True)
    final_judgment = db.Column(db.String(16))
    final_policy_version = db.Column(db.String(64))
    finalization_source = db.Column(db.String(64))
    finalized_at = db.Column(timestamp_type)
    finalization_request_id = db.Column(request_id_type, unique=True)
    finalization_payload_hash = db.Column(db.String(64))

    def to_dict(self):
        return {"id": self.id, "request_id": self.request_id,
                "work_order_id": self.work_order_id, "component_type": self.component_type,
                "status": "FINALIZED" if self.final_judgment else "IN_PROGRESS",
                "final_judgment": self.final_judgment,
                "final_policy_version": self.final_policy_version,
                "finalization_source": self.finalization_source,
                "created_at": iso(self.created_at), "finalized_at": iso(self.finalized_at)}


class InspectionResult(RequestRecord, db.Model):
    __tablename__ = "inspection_results"
    __table_args__ = (
        db.CheckConstraint("judgment IN ('OK','NG','UNDECIDABLE')", name="judgment"),
        db.CheckConstraint("position IN ('TOP','LEFT','RIGHT')", name="position"),
        db.CheckConstraint("confidence IS NULL OR (confidence >= 0 AND confidence <= 1)", name="confidence"),
        db.Index("ix_inspection_results_passage_position", "passage_id", "position"),
        table_options,
    )
    passage_id = db.Column(db.Integer, db.ForeignKey("passages.id", ondelete="RESTRICT"), nullable=False)
    position = db.Column(db.String(8), nullable=False)
    inspection_item = db.Column(db.String(64), nullable=False)
    judgment = db.Column(db.String(16), nullable=False)
    criteria_version = db.Column(db.String(64), nullable=False)
    source = db.Column(db.String(64), nullable=False)
    confidence = db.Column(db.Float)
    measurements = db.Column(db.JSON)
    image_path = db.Column(db.String(1024))
    inspected_at = db.Column(timestamp_type, nullable=False, index=True)
    received_at = db.Column(timestamp_type, nullable=False, default=utcnow)
    defects = db.relationship("DefectDetail", back_populates="inspection", cascade="all, delete-orphan", order_by="DefectDetail.id", lazy="selectin")

    def to_dict(self):
        return {"id": self.id, "request_id": self.request_id, "passage_id": self.passage_id,
                "position": self.position, "inspection_item": self.inspection_item,
                "judgment": self.judgment, "criteria_version": self.criteria_version,
                "source": self.source, "confidence": self.confidence,
                "measurements": self.measurements, "image_path": self.image_path,
                "inspected_at": iso(self.inspected_at), "received_at": iso(self.received_at),
                "defects": [item.to_dict() for item in self.defects]}


class DefectDetail(db.Model):
    __tablename__ = "defect_details"
    __table_args__ = (
        db.CheckConstraint("pin_number IS NULL OR pin_number > 0", name="pin_number"),
        table_options,
    )
    id = db.Column(db.Integer, primary_key=True)
    inspection_result_id = db.Column(db.Integer, db.ForeignKey("inspection_results.id", ondelete="RESTRICT"), nullable=False, index=True)
    defect_type = db.Column(db.String(40), nullable=False, index=True)
    location = db.Column(db.String(100))
    pin_number = db.Column(db.Integer)
    measurements = db.Column(db.JSON)
    inspection = db.relationship("InspectionResult", back_populates="defects")

    def to_dict(self):
        return {"id": self.id, "defect_type": self.defect_type,
                "location": self.location, "pin_number": self.pin_number,
                "measurements": self.measurements}


class SortResult(RequestRecord, db.Model):
    __tablename__ = "sort_results"
    __table_args__ = (db.CheckConstraint("discharge_confirmed = 0 OR actual_route IS NOT NULL", name="confirmed_route"), table_options)
    passage_id = db.Column(db.Integer, db.ForeignKey("passages.id", ondelete="RESTRICT"), nullable=False, index=True)
    target_route = db.Column(db.String(16), nullable=False)
    actual_route = db.Column(db.String(16))
    discharge_confirmed = db.Column(db.Boolean, nullable=False, default=False)
    completed_at = db.Column(timestamp_type, nullable=False, default=utcnow, index=True)
    source = db.Column(db.String(64), nullable=False)

    def to_dict(self):
        return {"id": self.id, "passage_id": self.passage_id, "target_route": self.target_route,
                "actual_route": self.actual_route, "discharge_confirmed": self.discharge_confirmed,
                "completed_at": iso(self.completed_at), "source": self.source}


class EquipmentEvent(RequestRecord, db.Model):
    __tablename__ = "equipment_events"
    __table_args__ = (db.CheckConstraint("level IN ('INFO','WARNING','ERROR')", name="level"),
        db.Index("ix_equipment_events_type_occurred", "event_type", "occurred_at"), table_options)
    device = db.Column(db.String(64), nullable=False)
    event_type = db.Column(db.String(40), nullable=False)
    level = db.Column(db.String(16), nullable=False)
    message = db.Column(db.String(500), nullable=False)
    process_stage = db.Column(db.String(64))
    sensor_state = db.Column(db.JSON)
    motor_state = db.Column(db.JSON)
    servo_state = db.Column(db.JSON)
    error_code = db.Column(db.String(64))
    occurred_at = db.Column(timestamp_type, nullable=False, default=utcnow, index=True)
    source = db.Column(db.String(64), nullable=False)

    def to_dict(self):
        return {"id": self.id, "device": self.device, "event_type": self.event_type,
                "level": self.level, "message": self.message, "process_stage": self.process_stage,
                "sensor_state": self.sensor_state, "motor_state": self.motor_state,
                "servo_state": self.servo_state, "error_code": self.error_code,
                "occurred_at": iso(self.occurred_at), "source": self.source}


class AlertRule(RequestRecord, db.Model):
    __tablename__ = "alert_rules"
    __table_args__ = (
        db.CheckConstraint("threshold_percent >= 0 AND threshold_percent <= 100", name="threshold"),
        db.CheckConstraint("window_minutes > 0 AND minimum_count > 0", name="positive_window"),
        db.CheckConstraint("undecidable_policy IN ('include','exclude')", name="policy"),
        db.CheckConstraint("position IS NULL OR position IN ('TOP','LEFT','RIGHT')", name="position"),
        table_options,
    )
    id = db.Column(db.Integer, primary_key=True)
    code = db.Column(db.String(64), nullable=False, unique=True)
    name = db.Column(db.String(100), nullable=False)
    component_type = db.Column(db.String(40), nullable=False)
    defect_type = db.Column(db.String(40), nullable=False)
    window_minutes = db.Column(db.Integer, nullable=False)
    minimum_count = db.Column(db.Integer, nullable=False)
    threshold_percent = db.Column(db.Float, nullable=False)
    undecidable_policy = db.Column(db.String(16), nullable=False)
    enabled = db.Column(db.Boolean, nullable=False, default=True)
    inspection_item = db.Column(db.String(64))
    position = db.Column(db.String(8))

    def to_dict(self):
        return {"id": self.id, "request_id": self.request_id, "code": self.code, "name": self.name, "component_type": self.component_type,
                "defect_type": self.defect_type, "window_minutes": self.window_minutes,
                "minimum_count": self.minimum_count, "threshold_percent": self.threshold_percent,
                "undecidable_policy": self.undecidable_policy, "enabled": self.enabled,
                "inspection_item": self.inspection_item, "position": self.position}


class Alert(db.Model):
    __tablename__ = "alerts"
    __table_args__ = (
        db.CheckConstraint("status IN ('OPEN','ACKNOWLEDGED','RESOLVED')", name="status"),
        db.CheckConstraint("defect_count >= 0 AND valid_count >= defect_count", name="counts"),
        db.CheckConstraint("defect_rate_percent >= 0 AND defect_rate_percent <= 100 AND threshold_percent >= 0 AND threshold_percent <= 100", name="percentages"),
        db.CheckConstraint("window_end >= window_start", name="time_order"),
        db.Index("ix_alerts_status_occurred", "status", "occurred_at"),
        table_options,
    )
    id = db.Column(db.Integer, primary_key=True)
    rule_id = db.Column(db.Integer, db.ForeignKey("alert_rules.id", ondelete="RESTRICT"), nullable=False, index=True)
    title = db.Column(db.String(150), nullable=False)
    message = db.Column(db.String(500), nullable=False)
    check_guide = db.Column(db.String(300), nullable=False)
    defect_count = db.Column(db.Integer, nullable=False)
    valid_count = db.Column(db.Integer, nullable=False)
    defect_rate_percent = db.Column(db.Float, nullable=False)
    threshold_percent = db.Column(db.Float, nullable=False)
    status = db.Column(db.String(16), nullable=False, default="OPEN")
    severity = db.Column(db.String(16), nullable=False, default="WARNING")
    window_start = db.Column(timestamp_type, nullable=False)
    window_end = db.Column(timestamp_type, nullable=False)
    occurred_at = db.Column(timestamp_type, nullable=False, default=utcnow, index=True)
    source = db.Column(db.String(64), nullable=False)
    active_rule_key = db.Column(db.String(64), unique=True)
    rule_snapshot = db.Column(db.JSON)
    acknowledged_at = db.Column(timestamp_type)
    resolved_at = db.Column(timestamp_type)
    rule = db.relationship("AlertRule", lazy="joined")
    actions = db.relationship("AlertAction", back_populates="alert", order_by="AlertAction.created_at", lazy="selectin")

    def to_dict(self):
        snapshot = self.rule_snapshot or self.rule.to_dict()
        return {"id": self.id, "component_type": snapshot["component_type"],
                "defect_type": snapshot["defect_type"], "title": self.title, "message": self.message,
                "check_guide": self.check_guide, "defect_count": self.defect_count,
                "valid_count": self.valid_count, "defect_rate_percent": self.defect_rate_percent,
                "threshold_percent": self.threshold_percent, "status": self.status,
                "severity": self.severity, "occurred_at": iso(self.occurred_at),
                "window_start": iso(self.window_start), "window_end": iso(self.window_end),
                "source": self.source, "acknowledged_at": iso(self.acknowledged_at), "resolved_at": iso(self.resolved_at),
                "rule_snapshot": snapshot, "actions": [action.to_dict() for action in self.actions]}


class AlertAction(RequestRecord, db.Model):
    __tablename__ = "alert_actions"
    __table_args__ = (db.CheckConstraint("action_type IN ('ACKNOWLEDGE','NOTE','RESOLVE')", name="action_type"), table_options)
    alert_id = db.Column(db.Integer, db.ForeignKey("alerts.id", ondelete="RESTRICT"), nullable=False, index=True)
    action_type = db.Column(db.String(16), nullable=False)
    actor = db.Column(db.String(64), nullable=False)
    note = db.Column(db.String(1000), nullable=False)
    created_at = db.Column(timestamp_type, nullable=False, default=utcnow)
    alert = db.relationship("Alert", back_populates="actions")

    def to_dict(self):
        return {"id": self.id, "action_type": self.action_type, "actor": self.actor,
                "note": self.note, "created_at": iso(self.created_at)}
