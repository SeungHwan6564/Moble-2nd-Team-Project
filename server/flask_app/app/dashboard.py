"""같은 MySQL 데이터를 웹 화면에 맞춰 조회한다. 하드웨어 제어는 하지 않는다."""

from collections import defaultdict
import csv
from datetime import datetime, time, timedelta, timezone
import io
import json
import math
from pathlib import Path
import secrets

from flask import Blueprint, current_app, jsonify, render_template, request, Response, session
from sqlalchemy import func, literal_column, or_

from . import validation as v
from .catalog import COMPONENT_DEFECTS, INSPECTION_PLAN
from .demo_data import DEMO_ID, make_telemetry, seed_dashboard_demo
from .extensions import db
from .models import (Alert, AlertAction, AlertRule, DefectDetail, EquipmentEvent,
                     InspectionResult, Passage, SortResult, WorkOrder, iso, utcnow)
from .presentation import COMPONENT_COLORS, COMPONENT_LABELS, DEFECT_LABELS
from .services import fingerprint, get_record, save_once, statistics_row

web = Blueprint("web", __name__)
dashboard_api = Blueprint("dashboard_api", __name__, url_prefix="/api/dashboard")
KST = timezone(timedelta(hours=9))
PAGES = {"overview": "검사 현황", "operations": "공정 모니터링", "inspections": "검사 이력",
         "analytics": "불량 분석", "alerts": "알림·조치", "equipment": "설비 이벤트", "criteria": "검사 기준"}


@web.get("/")
def home():
    return dashboard_page("overview")


@web.get("/<any(operations,inspections,analytics,alerts,equipment,criteria):page>")
def dashboard_page(page):
    if "csrf_token" not in session:
        session["csrf_token"] = secrets.token_urlsafe(32)
    return render_template("dashboard.html", page=page, pages=PAGES,
                           components=COMPONENT_LABELS, defect_labels=DEFECT_LABELS, colors=COMPONENT_COLORS,
                           csrf_token=session["csrf_token"])


@dashboard_api.before_request
def protect_web_mutations():
    if request.method == "POST":
        token = request.headers.get("X-CSRF-Token", "")
        if not token or not secrets.compare_digest(token, session.get("csrf_token", "")):
            raise v.ApiError("페이지를 새로고침한 뒤 다시 시도해 주세요.", 403, "CSRF_FAILED")


def scope():
    today = datetime.now(KST).date()
    period = request.args.get("range", "7d")
    v.choice(period, "range", ("today", "7d", "30d", "all", "custom"))
    start_day = None if period == "all" else today - timedelta(days={"today": 0, "7d": 6, "30d": 29, "custom": 6}[period])
    end_day = today
    if period == "custom":
        try:
            start_day = datetime.strptime(request.args.get("start", ""), "%Y-%m-%d").date()
            end_day = datetime.strptime(request.args.get("end", ""), "%Y-%m-%d").date()
        except ValueError:
            raise v.ApiError("조회 시작일과 종료일을 선택해 주세요.") from None
        if start_day > end_day or (end_day - start_day).days > 365:
            raise v.ApiError("조회 기간은 시작일 이후 최대 366일이어야 합니다.")
    start = datetime.combine(start_day, time.min, KST).astimezone(timezone.utc).replace(tzinfo=None) if start_day else None
    end = datetime.combine(end_day + timedelta(days=1), time.min, KST).astimezone(timezone.utc).replace(tzinfo=None)
    component = request.args.get("component", "")
    if component:
        v.choice(component, "component", COMPONENT_DEFECTS)
    judgment = request.args.get("judgment", "")
    if judgment:
        v.choice(judgment, "judgment", ("OK", "NG", "UNDECIDABLE", "IN_PROGRESS"))
    query = request.args.get("q", "").strip()
    if len(query) > 100:
        raise v.ApiError("검색어는 100자 이하여야 합니다.")
    policy = v.choice(request.args.get("policy", "exclude"), "policy", ("exclude", "include"))
    filters = [Passage.created_at < end]
    if start:
        filters.append(Passage.created_at >= start)
    if component:
        filters.append(Passage.component_type == component)
    if query:
        expressions = [Passage.request_id.contains(query, autoescape=True),
                       Passage.component_type.contains(query, autoescape=True),
                       Passage.work_order_id.in_(db.select(WorkOrder.id).where(WorkOrder.name.contains(query, autoescape=True)))]
        if query.isascii() and query.isdecimal() and len(query) <= 10:
            expressions.append(Passage.id == int(query))
        for code, label in COMPONENT_LABELS.items():
            if query in label:
                expressions.append(Passage.component_type == code)
        filters.append(or_(*expressions))
    record_filters = list(filters)
    if judgment:
        record_filters.append(Passage.final_judgment.is_(None) if judgment == "IN_PROGRESS" else Passage.final_judgment == judgment)
    return {"filters": filters, "record_filters": record_filters, "start": start, "end": end, "start_day": start_day,
            "end_day": end_day, "component": component, "q": query, "policy": policy}


def serialize_passages(passages):
    if not passages:
        return []
    ids = [passage.id for passage in passages]
    orders = {order.id: order for order in db.session.scalars(db.select(WorkOrder).where(WorkOrder.id.in_({p.work_order_id for p in passages})))}
    inspections = defaultdict(list)
    for item in db.session.scalars(db.select(InspectionResult).where(InspectionResult.passage_id.in_(ids)).order_by(InspectionResult.id)):
        inspections[item.passage_id].append(item)
    sorts = defaultdict(list)
    for result in db.session.scalars(db.select(SortResult).where(SortResult.passage_id.in_(ids)).order_by(SortResult.completed_at)):
        sorts[result.passage_id].append(result.to_dict())
    result = []
    for passage in passages:
        records = inspections[passage.id]
        data = passage.to_dict()
        data.update({"work_order_name": orders[passage.work_order_id].name,
                     "component_label": COMPONENT_LABELS[passage.component_type],
                     "inspections": [item.to_dict() for item in records],
                     "defects": [dict(defect.to_dict(), position=item.position) for item in records for defect in item.defects],
                     "sort_result": sorts[passage.id][-1] if sorts[passage.id] else None,
                     "sort_results": sorts[passage.id],
                     "simulated": passage.finalization_source in ("SIMULATOR", "POSTMAN_SIMULATOR") or passage.request_id.startswith("web-demo-")})
        result.append(data)
    return result


def auxiliary_data(selected):
    alert_filters, event_filters = [], []
    if selected["start"]:
        alert_filters.append(Alert.occurred_at >= selected["start"])
        event_filters.append(EquipmentEvent.occurred_at >= selected["start"])
    alert_filters.append(Alert.occurred_at < selected["end"])
    event_filters.append(EquipmentEvent.occurred_at < selected["end"])
    if selected["component"]:
        alert_filters.append(Alert.rule.has(AlertRule.component_type == selected["component"]))
    if selected["q"]:
        query = selected["q"]
        alert_filters.append(or_(Alert.title.contains(query, autoescape=True), Alert.message.contains(query, autoescape=True)))
        event_filters.append(or_(EquipmentEvent.device.contains(query, autoescape=True), EquipmentEvent.message.contains(query, autoescape=True)))
    alerts = list(db.session.scalars(db.select(Alert).where(*alert_filters).order_by(Alert.occurred_at.desc()).limit(100)))
    alert_counts = dict(db.session.execute(db.select(Alert.status, func.count(Alert.id)).where(*alert_filters).group_by(Alert.status)).all())
    events = list(db.session.scalars(db.select(EquipmentEvent).where(*event_filters).order_by(EquipmentEvent.occurred_at.desc()).limit(80)))
    return {"alerts": [alert.to_dict() for alert in alerts], "alert_counts": alert_counts,
            "events": [event.to_dict() for event in events],
            "event_total": db.session.scalar(db.select(func.count(EquipmentEvent.id)).where(*event_filters))}


@dashboard_api.get("/snapshot")
def snapshot():
    selected = scope()
    filters = selected["filters"]
    component_counts = {component: {} for component in COMPONENT_DEFECTS}
    totals = {}
    for component, judgment, count in db.session.execute(db.select(Passage.component_type, Passage.final_judgment,
            func.count(Passage.id)).where(*filters).group_by(Passage.component_type, Passage.final_judgment)):
        component_counts[component][judgment] = count
        totals[judgment] = totals.get(judgment, 0) + count
    components = [dict(statistics_row(code, counts, selected["policy"]), label=COMPONENT_LABELS[code], color=COMPONENT_COLORS[code])
                  for code, counts in component_counts.items() if not selected["component"] or code == selected["component"]]
    trend_start = max(selected["start_day"] or selected["end_day"] - timedelta(days=29), selected["end_day"] - timedelta(days=29))
    if db.engine.dialect.name == "mysql":
        day_column = func.date_format(func.timestampadd(literal_column("HOUR"), 9, Passage.created_at), "%Y-%m-%d")
    else:
        day_column = func.strftime("%Y-%m-%d", Passage.created_at, "+9 hours")
    trend_from = datetime.combine(trend_start, time.min, KST).astimezone(timezone.utc).replace(tzinfo=None)
    trend_counts = defaultdict(dict)
    for day, judgment, count in db.session.execute(db.select(day_column, Passage.final_judgment, func.count(Passage.id))
            .where(*filters, Passage.created_at >= trend_from).group_by(day_column, Passage.final_judgment)):
        trend_counts[day][judgment] = count
    trend = []
    day = trend_start
    while day <= selected["end_day"]:
        trend.append(dict(statistics_row(None, trend_counts[day.isoformat()], selected["policy"]), date=day.isoformat()))
        day += timedelta(days=1)
    defects = [{"component_type": component, "component_label": COMPONENT_LABELS[component], "defect_type": defect,
                "label": DEFECT_LABELS.get(defect, defect), "count": count, "passage_count": passage_count,
                "check_guide": COMPONENT_DEFECTS[component].get(defect, "기준 협의 필요") + " 점검 필요"}
               for component, defect, count, passage_count in db.session.execute(
                   db.select(Passage.component_type, DefectDetail.defect_type, func.count(DefectDetail.id), func.count(func.distinct(Passage.id)))
                   .select_from(DefectDetail).join(InspectionResult, DefectDetail.inspection_result_id == InspectionResult.id)
                   .join(Passage, InspectionResult.passage_id == Passage.id).where(*filters)
                   .group_by(Passage.component_type, DefectDetail.defect_type).order_by(func.count(DefectDetail.id).desc()))]
    page = v.query_integer("page", 1, 1_000_000)
    per_page = v.query_integer("per_page", 8, 50)
    records = db.paginate(db.select(Passage).where(*selected["record_filters"]).order_by(Passage.created_at.desc(), Passage.id.desc()),
                          page=page, per_page=per_page, error_out=False)
    return jsonify(data={"overall": statistics_row(None, totals, selected["policy"]), "components": components,
        "trend": trend, "trend_start": trend_start.isoformat(), "trend_end": selected["end_day"].isoformat(),
        "defects": defects, "passages": serialize_passages(records.items),
        "pagination": {"page": page, "per_page": per_page, "total": records.total, "pages": records.pages},
        "generated_at": iso(utcnow()), "policy": selected["policy"], "judgment_filter_applies_to": "records",
        "demo_available": db.session.scalar(db.select(WorkOrder.id).where(WorkOrder.request_id == DEMO_ID)) is not None,
        "hardware_connected": False, **auxiliary_data(selected)})


@dashboard_api.get("/passages/<int:passage_id>")
def detail(passage_id):
    return jsonify(data=serialize_passages([get_record(Passage, passage_id)])[0])


@dashboard_api.post("/demo")
def prepare_demo():
    v.json_body(())
    return jsonify(data=seed_dashboard_demo())


@dashboard_api.post("/alerts/<int:alert_id>/actions")
def record_alert_action(alert_id):
    body = v.json_body(("request_id", "action_type", "actor", "note"))
    data = {"request_id": v.request_id(body["request_id"]), "alert_id": alert_id,
            "action_type": v.choice(body["action_type"], "action_type", ("ACKNOWLEDGE", "NOTE", "RESOLVE")),
            "actor": v.text(body["actor"], "actor"), "note": v.text(body["note"], "note", 1000)}

    def build():
        alert = db.session.execute(db.select(Alert).where(Alert.id == alert_id).with_for_update()).scalar_one_or_none()
        if alert is None:
            raise v.ApiError("알림을 찾을 수 없습니다.", 404, "NOT_FOUND")
        if data["action_type"] == "ACKNOWLEDGE":
            if alert.status != "OPEN":
                raise v.ApiError("새 알림만 확인 상태로 변경할 수 있습니다.", 409, "ALERT_STATE_CONFLICT")
            alert.status = "ACKNOWLEDGED"
            alert.acknowledged_at = utcnow()
        elif data["action_type"] == "RESOLVE":
            if alert.status == "RESOLVED":
                raise v.ApiError("이미 조치 완료된 알림입니다.", 409, "ALERT_STATE_CONFLICT")
            alert.status = "RESOLVED"
            alert.resolved_at = utcnow()
            alert.active_rule_key = None
        return AlertAction(**data)
    record, created = save_once(AlertAction, data, build)
    return jsonify(data=record.to_dict(), replayed=not created), 201 if created else 200


@dashboard_api.get("/export.csv")
def export_csv():
    selected = scope()
    count = db.session.scalar(db.select(func.count(Passage.id)).where(*selected["record_filters"]))
    if count > 10000:
        raise v.ApiError("한 번에 10,000개까지 내려받을 수 있습니다. 조회 기간을 줄여 주세요.")
    rows = db.session.execute(db.select(Passage.id, WorkOrder.name, Passage.component_type, Passage.final_judgment,
        Passage.created_at, Passage.finalization_source).join(WorkOrder, Passage.work_order_id == WorkOrder.id)
        .where(*selected["record_filters"]).order_by(Passage.created_at.desc())).all()
    output = io.StringIO(newline="")
    output.write("\ufeff")
    writer = csv.writer(output)
    writer.writerow(["검사 회차", "작업명", "소자", "최종 판정", "회차 생성 시각(KST)", "판정 출처"])
    for identifier, name, component, judgment, created_at, source in rows:
        cells = [identifier, name, COMPONENT_LABELS[component], judgment or "IN_PROGRESS",
                 (created_at + timedelta(hours=9)).strftime("%Y-%m-%d %H:%M:%S"), source or "미수신"]
        writer.writerow(["'" + str(cell) if str(cell).lstrip().startswith(("=", "+", "-", "@")) else cell for cell in cells])
    return Response(output.getvalue(), content_type="text/csv; charset=utf-8",
                    headers={"Content-Disposition": 'attachment; filename="inspection-history.csv"'})


def monitoring_path():
    return Path(current_app.config.get("MONITOR_SETTINGS_PATH") or Path(current_app.instance_path) / "monitoring_limits.json")


def read_limits():
    defaults = {"temperature_min": None, "temperature_max": None, "humidity_min": None, "humidity_max": None}
    path = monitoring_path()
    if path.exists():
        defaults.update(json.loads(path.read_text(encoding="utf-8")))
    return defaults


@dashboard_api.post("/monitoring/limits")
def save_limits():
    keys = ("temperature_min", "temperature_max", "humidity_min", "humidity_max")
    body = v.json_body(keys)
    data = {}
    for key in keys:
        value = body[key]
        if value is not None and (type(value) not in (int, float) or not math.isfinite(value)):
            raise v.ApiError("기준값은 유한한 숫자 또는 빈 값이어야 합니다.")
        if value is not None and key.startswith("humidity") and not 0 <= value <= 100:
            raise v.ApiError("습도 기준은 0~100% 범위여야 합니다.")
        data[key] = value
    for name in ("temperature", "humidity"):
        low, high = data[name + "_min"], data[name + "_max"]
        if low is not None and high is not None and low >= high:
            raise v.ApiError("최솟값은 최댓값보다 작아야 합니다.")
    path = monitoring_path()
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + "." + secrets.token_hex(4) + ".tmp")
    try:
        temporary.write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)
    return jsonify(data=data)


@dashboard_api.get("/operations")
def operations():
    event = db.session.scalar(db.select(EquipmentEvent).where(EquipmentEvent.event_type == "TELEMETRY")
                             .order_by(EquipmentEvent.occurred_at.desc(), EquipmentEvent.id.desc()).limit(1))
    history = list(db.session.scalars(db.select(EquipmentEvent).where(EquipmentEvent.event_type == "TELEMETRY")
        .order_by(EquipmentEvent.occurred_at.desc(), EquipmentEvent.id.desc()).limit(30)))
    return jsonify(data={"telemetry": event.to_dict() if event else None,
        "history": [item.to_dict() for item in reversed(history)],
        "limits": read_limits(), "inspection_plan": INSPECTION_PLAN, "hardware_connected": False,
        "generated_at": iso(utcnow()), "stale_after_seconds": 30})


@dashboard_api.post("/monitoring/scenario")
def monitoring_scenario():
    body = v.json_body(("scenario",))
    scenario = v.choice(body["scenario"], "scenario", ("normal", "temperature", "humidity", "motor", "sensor"))
    latest = db.session.scalar(db.select(EquipmentEvent).where(EquipmentEvent.event_type == "TELEMETRY")
                              .order_by(EquipmentEvent.occurred_at.desc(), EquipmentEvent.id.desc()).limit(1))
    if latest and latest.source != "SIMULATOR":
        raise v.ApiError("실제 수신 데이터가 있어 가상 상태로 덮어쓰지 않습니다.", 409, "REAL_TELEMETRY_PRESENT")
    event = make_telemetry(scenario)
    db.session.add(event)
    db.session.commit()
    return jsonify(data=event.to_dict()), 201
