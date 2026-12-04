"""Web routes call only implemented ASP.NET Core read endpoints."""
from flask import Blueprint, Response, abort, current_app, jsonify, redirect, render_template, request, url_for
from werkzeug.exceptions import MethodNotAllowed

from .api_client import bad_contract, identifier, validate_bundle, validate_work_order
from .validation import ApiError
from .quality_contract import validate_alerts, validate_summary
from .history_contract import history_query
from .statistics_contract import statistics_query

web = Blueprint("api_web", __name__)
PAGES = {"overview": "검사 현황", "operations": "공정 모니터링", "inspections": "검사 이력",
         "analytics": "불량 분석", "alerts": "점검 알림", "criteria": "검사 기준"}
PENDING = {
    "operations": "최근 공정 품질 감시와 작업 기록을 조회합니다. 센서·모터·배출 확인은 웹 우선 범위에서 보류하며 작업 상태로 장비 동작을 추정하지 않습니다.",
    "analytics": "선택 기간의 수량·소자별 구성비·유형별 불량률·일별 변화를 조회합니다. 최근 60분 점검 감시는 별도 기준입니다.",
    "alerts": "점검 알림과 확인·해제 상태를 조회합니다. 확인·조치 입력·해제는 현장 MFC에서 담당합니다.",
    "criteria": "지정 회차에 기록된 검사 항목·기준 버전을 조회합니다. 현재 장비 설정이나 규칙 편집 기능은 제공하지 않습니다.",
}


def client():
    return current_app.extensions["inspection_api"]


@web.get("/")
@web.get("/<any(overview,operations,inspections,analytics,alerts,criteria):page>")
def page(page="inspections"):
    if page == "inspections" and request.args.get("passage_id"):
        value = request.args["passage_id"]
        if len(value) > 10 or not value.isascii() or not value.isdecimal() or not 1 <= int(value) <= 2147483647:
            abort(400)
        return redirect(url_for("api_web.detail", passage_id=int(value)))
    return render_page(page, history=page == "inspections")


def render_page(page, history=False, detail_id=None, preview=False):
    return render_template("api_dashboard.html", page=page, pages=PAGES, pending=PENDING.get(page),
                           history=history, detail_id=detail_id, preview=preview,
                           preview_enabled=current_app.config["UI_PREVIEW_ENABLED"],
                           title="검사 상세" if detail_id is not None else PAGES[page])


@web.get("/inspections/<int:passage_id>")
def detail(passage_id):
    identifier(passage_id)
    return render_page("inspections", detail_id=passage_id)


def require_preview():
    if not current_app.config["UI_PREVIEW_ENABLED"]:
        abort(404)


@web.get("/preview/inspections")
def preview_history():
    require_preview()
    return render_page("inspections", history=True, preview=True)


@web.get("/preview/inspections/<int:passage_id>")
def preview_detail(passage_id):
    require_preview()
    identifier(passage_id)
    return render_page("inspections", detail_id=passage_id, preview=True)


@web.get("/preview/data")
def preview_data():
    require_preview()
    from .preview_data import records
    return jsonify(data={"source": "UI_PREVIEW", "persisted": False, "records": records()})


@web.get("/preview/inspections.csv")
def preview_csv():
    require_preview()
    from .history_export import parse_day, preview_day_csv
    from .preview_data import records
    from .validation import ApiError
    if set(request.args) != {"date"} or len(request.args.getlist("date")) != 1:
        raise ApiError("내보낼 날짜 하나를 YYYY-MM-DD 형식으로 선택하세요.", 400, "INVALID_EXPORT_DATE")
    try:
        day = parse_day(request.args["date"])
    except ValueError:
        raise ApiError("유효한 날짜를 YYYY-MM-DD 형식으로 선택하세요.", 400, "INVALID_EXPORT_DATE") from None
    content = preview_day_csv(records(), day)
    if content is None:
        raise ApiError("선택한 날짜에 가상 검사 이력이 없습니다.", 404, "NO_PREVIEW_INSPECTIONS")
    response = Response(content, content_type="text/csv; charset=utf-8")
    response.headers.set("Content-Disposition", "attachment", filename=f"inspection_history_{day.isoformat()}_UI_PREVIEW.csv")
    return response


@web.get("/api/health")
def health():
    return jsonify(data={"status": "ok", "service": "flask-web", "mode": "ASP_NET_CORE_API", "database_access": False})


def check_api():
    result = client().get_json("/api/v1/health")
    if result.get("status") != "RUNNING" or result.get("service") != "manufacturing-server":
        bad_contract()
    return result


def check_database():
    result = client().get_json("/api/v1/database/health")
    if result.get("status") != "CONNECTED" or result.get("engine") != "mysql":
        bad_contract()
    return result


@web.get("/api/ready")
def ready():
    result = check_database()
    return jsonify(data={"database": "connected", "checked_by": "ASP_NET_CORE_API", "read_connection_only": True,
                         "schema_verified": result.get("schema_verified", False),
                         "ready_for_inspections": result.get("ready_for_inspections", False)})


@web.get("/api/dashboard/connection")
def connection():
    def checked(callback):
        try:
            return {"ok": True, "data": callback()}
        except ApiError as error:
            return {"ok": False, "http_status": error.status, "error": {"code": error.code, "message": error.message}}
    return jsonify(data={"api": checked(check_api), "database": checked(check_database), "mode": "READ_ONLY"})


def bundle(passage_id=None):
    if passage_id is not None:
        identifier(passage_id)
    path = "/api/v1/mfc/inspections/" + ("latest" if passage_id is None else str(passage_id))
    view = client().get_json(path)
    pid = view.get("passage_id")
    if type(pid) is not int or not 1 <= pid <= 2147483647 or view.get("data_source") != "DATABASE":
        bad_contract()
    if passage_id is not None and pid != passage_id:
        bad_contract()
    passage = client().get_json(f"/api/v1/passages/{pid}")
    return jsonify(data=validate_bundle(passage, view, expected_id=pid))


@web.get("/api/dashboard/passages/latest")
def latest():
    return bundle()


def read_history_query(export=False):
    if any(len(request.args.getlist(key)) != 1 for key in request.args):
        raise ApiError("조회 조건은 항목마다 하나씩 입력하세요.", 400, "INVALID_HISTORY_QUERY")
    return history_query(request.args.to_dict(), export=export)


@web.get("/api/dashboard/history")
def history_list():
    return jsonify(data=client().get_history(read_history_query()))


@web.get("/api/dashboard/statistics")
def statistics():
    if any(len(request.args.getlist(key)) != 1 for key in request.args):
        raise ApiError("통계 조건은 항목마다 하나씩 입력하세요.", 400, "INVALID_STATISTICS_FILTER")
    query = statistics_query(request.args.to_dict())
    return jsonify(data=client().get_statistics(query))


@web.get("/api/dashboard/export.csv")
def history_csv():
    query = read_history_query(export=True)
    content = client().get_history_csv(query)
    response = Response(content, content_type="text/csv; charset=utf-8")
    scope = query['date'] if 'date' in query else f"{query['from_date']}_{query['to_date']}"
    response.headers.set("Content-Disposition", "attachment",
                         filename=f"inspection_history_{scope}_{query['source']}.csv")
    return response


@web.get("/api/dashboard/passages/<int:passage_id>")
def passage(passage_id):
    return bundle(passage_id)


@web.get("/api/images/<int:result_id>")
def image(result_id):
    content, mime = client().get_image(result_id)
    return Response(content, content_type=mime)


@web.get("/api/dashboard/work-orders/current")
def current_work_order():
    result = validate_work_order(client().get_json("/api/v1/work-orders/current"))
    if result["status"] != "RUNNING":
        bad_contract()
    return jsonify(data={"work_order": result, "scope": "WORK_ORDER_READ", "device_state_available": False})


@web.get("/api/dashboard/work-orders/<int:work_order_id>")
def work_order(work_order_id):
    identifier(work_order_id)
    result = validate_work_order(client().get_json(f"/api/v1/work-orders/{work_order_id}"), expected_id=work_order_id)
    return jsonify(data={"work_order": result, "scope": "WORK_ORDER_READ", "device_state_available": False})


@web.get("/api/dashboard/quality/summary")
def quality_summary():
    if request.args:
        raise ApiError("품질 현황은 별도 검색 조건을 받지 않습니다.", 400, "INVALID_QUALITY_QUERY")
    return jsonify(data=validate_summary(client().get_json("/api/v1/quality/summary")))


@web.get("/api/dashboard/quality/alerts")
def quality_alerts():
    if set(request.args) - {"status", "limit"} or any(len(request.args.getlist(key)) != 1 for key in request.args):
        raise ApiError("알림 조회에는 상태와 조회 한도 하나씩만 입력하세요.", 400, "INVALID_ALERT_FILTER")
    status, raw_limit = request.args.get("status", "active"), request.args.get("limit", "50")
    if not raw_limit.isascii() or not raw_limit.isdecimal() or len(raw_limit) > 3:
        raise ApiError("알림 조회 한도는 1~100의 정수입니다.", 400, "INVALID_ALERT_FILTER")
    limit = int(raw_limit)
    return jsonify(data=validate_alerts(client().get_quality_alerts(status, limit), status, limit))


@web.route("/api/<path:unused>", methods=["POST", "PUT", "PATCH", "DELETE"])
def reject_writes(unused):
    raise MethodNotAllowed(valid_methods=["GET"])


@web.get("/api/dashboard/snapshot")
@web.get("/api/dashboard/operations")
@web.get("/api/catalog")
@web.get("/api/alert-rules")
@web.get("/api/alerts")
def pending_api():
    raise ApiError("이 기능에 필요한 ASP.NET Core API가 아직 제공되지 않았습니다.", 501, "API_CAPABILITY_PENDING")
