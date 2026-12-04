from flask import Blueprint, jsonify, request
from sqlalchemy import func, text as sql_text

from . import validation as v
from .catalog import COMPONENT_DEFECTS, INSPECTION_PLAN, JUDGMENTS, POSITIONS
from .extensions import db
from .models import DefectDetail, InspectionResult, Passage, WorkOrder, utcnow
from .services import fingerprint, get_record, save_once, statistics_row

api = Blueprint("api", __name__, url_prefix="/api")


def created_response(record, created):
    return jsonify(data=record.to_dict(), replayed=not created), 201 if created else 200


def page_response(statement):
    page, per_page = v.pagination()
    result = db.paginate(statement, page=page, per_page=per_page, error_out=False)
    return jsonify(data=[item.to_dict() for item in result.items], pagination={
        "page": page, "per_page": per_page, "total": result.total, "pages": result.pages,
    })


def passage_filters(statement, time_column):
    if "component_type" in request.args:
        component = v.choice(request.args["component_type"], "component_type", COMPONENT_DEFECTS)
        statement = statement.where(Passage.component_type == component)
    work_order_id = v.query_integer("work_order_id")
    if work_order_id:
        statement = statement.where(Passage.work_order_id == work_order_id)
    return v.time_filter(statement, time_column)


@api.get("/health")
def health():
    return jsonify(data={"status": "ok", "service": "component-inspection", "stage": "draft-mvp"})


@api.get("/ready")
def ready():
    db.session.execute(sql_text("SELECT 1"))
    # 서버 접속뿐 아니라 프로젝트 스키마 적용 여부도 검사한다.
    for table in db.metadata.sorted_tables:
        db.session.execute(db.select(table.c.id).limit(1))
    return jsonify(data={"status": "ready", "database": "connected", "schema": "available"})


@api.get("/catalog")
def catalog():
    return jsonify(data={"components": COMPONENT_DEFECTS, "judgments": JUDGMENTS,
                         "positions": POSITIONS, "inspection_plan": INSPECTION_PLAN, "status": "draft"})


@api.post("/work-orders")
def create_work_order():
    body = v.json_body(("request_id", "name"), ("recipe_version", "started_at"))
    data = {
        "request_id": v.request_id(body["request_id"]),
        "name": v.text(body["name"], "name", 100),
        "recipe_version": v.text(body.get("recipe_version"), "recipe_version", optional=True),
        "started_at": v.timestamp(body.get("started_at"), "started_at", optional=True),
    }
    record, created = save_once(WorkOrder, data, lambda: WorkOrder(**{key: value for key, value in data.items() if value is not None}))
    return created_response(record, created)


@api.get("/work-orders")
def list_work_orders():
    return page_response(v.time_filter(db.select(WorkOrder), WorkOrder.created_at).order_by(WorkOrder.id.desc()))


@api.post("/passages")
def create_passage():
    body = v.json_body(("request_id", "work_order_id", "component_type"))
    data = {"request_id": v.request_id(body["request_id"]),
            "work_order_id": v.integer(body["work_order_id"], "work_order_id"),
            "component_type": v.choice(body["component_type"], "component_type", COMPONENT_DEFECTS)}

    def build():
        order = db.session.execute(db.select(WorkOrder).where(WorkOrder.id == data["work_order_id"]).with_for_update()).scalar_one_or_none()
        if order is None:
            raise v.ApiError("작업을 찾을 수 없습니다.", 404, "NOT_FOUND")
        if order.status != "RUNNING":
            raise v.ApiError("종료된 작업에는 새 회차를 생성할 수 없습니다.", 409, "ORDER_CLOSED")
        return Passage(**data)
    record, created = save_once(Passage, data, build)
    return created_response(record, created)


@api.get("/passages")
def list_passages():
    statement = passage_filters(db.select(Passage), Passage.created_at)
    if "final_judgment" in request.args:
        statement = statement.where(Passage.final_judgment == v.choice(request.args["final_judgment"], "final_judgment", JUDGMENTS))
    return page_response(statement.order_by(Passage.id.desc()))


@api.get("/passages/<int:passage_id>")
def passage_detail(passage_id):
    return jsonify(data=get_record(Passage, passage_id).to_dict())


def inspection_data(body):
    data = {"request_id": v.request_id(body["request_id"]),
            "passage_id": v.integer(body["passage_id"], "passage_id"),
            "position": v.choice(body["position"], "position", POSITIONS),
            "inspection_item": v.text(body["inspection_item"], "inspection_item"),
            "judgment": v.choice(body["judgment"], "judgment", JUDGMENTS),
            "criteria_version": v.text(body["criteria_version"], "criteria_version"),
            "source": v.text(body["source"], "source"),
            "inspected_at": v.timestamp(body["inspected_at"], "inspected_at"),
            "confidence": v.confidence(body.get("confidence")),
            "measurements": v.measurements(body.get("measurements")),
            "image_path": v.text(body.get("image_path"), "image_path", 1024, optional=True)}
    defects = body.get("defects", [])
    if not isinstance(defects, list) or len(defects) > 512:
        raise v.ApiError("defects: 최대 512개의 배열이어야 합니다.")
    data["defects"] = []
    for defect in defects:
        v.fields(defect, ("defect_type",), ("location", "pin_number", "measurements"))
        data["defects"].append({
            "defect_type": v.text(defect["defect_type"], "defect_type", 40),
            "location": v.text(defect.get("location"), "location", 100, optional=True),
            "pin_number": v.integer(defect["pin_number"], "pin_number", 512) if defect.get("pin_number") is not None else None,
            "measurements": v.measurements(defect.get("measurements")),
        })
    if data["defects"] and data["judgment"] != "NG":
        raise v.ApiError("불량 상세가 있는 검사 결과의 judgment는 NG여야 합니다.")
    if data["defects"] and data["position"] == "TOP":
        raise v.ApiError("현재 상부는 소자 종류 분류 단계입니다. 누락 불량은 좌우 검사 결과에 기록해 주세요.")
    return data


@api.post("/inspections")
def create_inspection():
    body = v.json_body(("request_id", "passage_id", "position", "inspection_item", "judgment", "criteria_version", "source", "inspected_at"),
                       ("confidence", "measurements", "image_path", "defects"))
    data = inspection_data(body)

    def build():
        # 회차 단위 잠금으로 검사 추가와 최종 판정의 동시 처리를 직렬화한다.
        passage = db.session.execute(db.select(Passage).where(Passage.id == data["passage_id"]).with_for_update()).scalar_one_or_none()
        if passage is None:
            raise v.ApiError("해당 검사 회차를 찾을 수 없습니다.", 404, "NOT_FOUND")
        if passage.final_judgment:
            raise v.ApiError("최종 판정이 등록된 회차에는 검사를 추가할 수 없습니다. 재검사는 새 회차로 등록하세요.", 409, "PASSAGE_FINALIZED")
        for defect in data["defects"]:
            if defect["defect_type"] not in COMPONENT_DEFECTS[passage.component_type]:
                raise v.ApiError("해당 소자에 등록되지 않은 불량 유형입니다: " + defect["defect_type"])
        record = InspectionResult(**{key: value for key, value in data.items() if key != "defects"})
        record.defects = [DefectDetail(**defect) for defect in data["defects"]]
        return record
    record, created = save_once(InspectionResult, data, build)
    return created_response(record, created)


@api.get("/inspections")
def list_inspections():
    statement = db.select(InspectionResult)
    passage_id = v.query_integer("passage_id")
    if passage_id:
        statement = statement.where(InspectionResult.passage_id == passage_id)
    if "judgment" in request.args:
        statement = statement.where(InspectionResult.judgment == v.choice(request.args["judgment"], "judgment", JUDGMENTS))
    return page_response(v.time_filter(statement, InspectionResult.inspected_at).order_by(InspectionResult.id.desc()))


@api.get("/inspections/<int:inspection_id>")
def inspection_detail(inspection_id):
    return jsonify(data=get_record(InspectionResult, inspection_id).to_dict())


@api.post("/passages/<int:passage_id>/finalization")
def finalize_passage(passage_id):
    body = v.json_body(("request_id", "final_judgment", "policy_version", "source"))
    data = {"request_id": v.request_id(body["request_id"]),
            "final_judgment": v.choice(body["final_judgment"], "final_judgment", JUDGMENTS),
            "policy_version": v.text(body["policy_version"], "policy_version"),
            "source": v.text(body["source"], "source")}
    payload_hash = fingerprint(data)
    passage = db.session.execute(db.select(Passage).where(Passage.id == passage_id).with_for_update()).scalar_one_or_none()
    if passage is None:
        raise v.ApiError("해당 검사 회차를 찾을 수 없습니다.", 404, "NOT_FOUND")
    if passage.final_judgment:
        if passage.finalization_request_id == data["request_id"] and passage.finalization_payload_hash == payload_hash:
            return jsonify(data=passage.to_dict(), replayed=True), 200
        raise v.ApiError("이미 최종 판정이 등록된 회차입니다.", 409, "PASSAGE_FINALIZED")
    has_inspection = db.session.execute(db.select(InspectionResult.id).where(InspectionResult.passage_id == passage_id).limit(1)).scalar_one_or_none()
    if has_inspection is None:
        raise v.ApiError("검사 결과가 없는 회차는 최종 판정을 등록할 수 없습니다.", 409, "NO_INSPECTIONS")
    # 최종 판정 알고리즘은 미정이다. 입력된 판정과 정책·출처만 기록한다.
    passage.final_judgment = data["final_judgment"]
    passage.final_policy_version = data["policy_version"]
    passage.finalization_source = data["source"]
    passage.finalized_at = utcnow()
    passage.finalization_request_id = data["request_id"]
    passage.finalization_payload_hash = payload_hash
    db.session.commit()
    return jsonify(data=passage.to_dict(), replayed=False), 201


@api.get("/statistics")
@api.get("/statistics/components")
def statistics():
    policy = request.args.get("undecidable_policy")
    if policy is not None:
        policy = v.choice(policy, "undecidable_policy", ("exclude", "include"))
    statement = db.select(Passage.component_type, Passage.final_judgment, func.count(Passage.id))
    statement = passage_filters(statement, Passage.created_at).group_by(Passage.component_type, Passage.final_judgment)
    counts = {component: {} for component in COMPONENT_DEFECTS}
    totals = {}
    for component, judgment, count in db.session.execute(statement):
        counts[component][judgment] = count
        totals[judgment] = totals.get(judgment, 0) + count
    components = [statistics_row(component, values, policy) for component, values in counts.items()
                  if not request.args.get("component_type") or component == request.args["component_type"]]
    return jsonify(data={"policy": {
        "undecidable_policy": policy or "UNSPECIFIED", "unit": "passage",
        "time_basis": "passage_created_at", "time_interval": "[from,to)",
        "in_progress_excluded_from_denominator": True,
    }, "overall": statistics_row(None, totals, policy), "components": components})
