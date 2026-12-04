"""Real HTTP stub for the inspected C# snake_case contracts; no SQL database."""
import copy
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from http.client import IncompleteRead
import json
import subprocess
import sys
from pathlib import Path
import threading
import time

import pytest

from app import create_app


def passage():
    return {"passage_id": 1, "work_order_id": 1, "component_type": "MCP3008", "final_judgment": "NG",
            "created_at": "2026-10-20T01:40:00+00:00", "results": [
                {"result_id": i, "position": role, "inspection_item": "COMPONENT_CLASSIFICATION" if role == "TOP" else "MISSING_CHECK",
                 "judgment": "NG" if role == "LEFT" else "OK", "criteria_version": "simulation-read-test-v1",
                 "image_path": None, "inspected_at": "2026-10-20T01:40:01+00:00", "defects": [
                     {"defect_id": 1, "defect_type": "PIN_MISSING", "location": "LEFT", "pin_number": 3},
                     {"defect_id": 2, "defect_type": "PIN_MISSING", "location": "LEFT", "pin_number": 6},
                 ] if role == "LEFT" else []} for i, role in enumerate(("TOP", "LEFT", "RIGHT"), 1)]}


def view():
    return {"data_source": "DATABASE", "inspection_id": "passage:1", "passage_id": 1, "component_type": "MCP3008",
            "execution_status": "COMPLETED", "final_judgment": "DEFECT", "cameras": [
                {"camera_role": role, "status": "DEFECT" if role == "LEFT" else "PASS",
                 "missing_pin_numbers": [3, 6] if role == "LEFT" else [],
                 "defect_codes": ["MCP_PIN_MISSING"] if role == "LEFT" else [], "image_url": None,
                 "inspected_at": "2026-10-20T01:40:01+00:00", "reason": None} for role in ("TOP", "LEFT", "RIGHT")]}


@pytest.fixture
def server():
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            self.server.requests.append((self.command, self.path))
            status, body, mime, extra, delay = self.server.routes.get(self.path, (404, {"code": "PASSAGE_NOT_FOUND"}, "application/json", {}, 0))
            if delay:
                time.sleep(delay)
            payload = body if isinstance(body, bytes) else json.dumps(body).encode()
            try:
                self.send_response(status)
                self.send_header("Content-Type", mime)
                self.send_header("Content-Length", str(len(payload)))
                for key, value in extra.items():
                    self.send_header(key, value)
                self.end_headers()
                self.wfile.write(payload)
            except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                pass

        def log_message(self, *args):
            pass

    instance = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    instance.requests = []
    instance.routes = {}
    instance.put = lambda path, body, status=200, mime="application/json", headers=None, delay=0: instance.routes.__setitem__(path, (status, copy.deepcopy(body), mime, headers or {}, delay))
    instance.put("/api/v1/health", {"service": "manufacturing-server", "status": "RUNNING", "database": {"status": "NOT_CHECKED"}, "ready_for_inspections": False})
    instance.put("/api/v1/database/health", {"engine": "mysql", "status": "CONNECTED", "schema_verified": False, "ready_for_inspections": False})
    instance.put("/api/v1/passages/1", passage())
    instance.put("/api/v1/mfc/inspections/1", view())
    instance.put("/api/v1/mfc/inspections/latest", view())
    thread = threading.Thread(target=instance.serve_forever, daemon=True)
    thread.start()
    yield instance
    instance.shutdown()
    instance.server_close()
    thread.join(timeout=3)


@pytest.fixture
def app(server):
    return create_app({"TESTING": True, "API_BASE_URL": f"http://127.0.0.1:{server.server_port}", "API_TIMEOUT_SECONDS": 1})


@pytest.fixture
def client(app):
    return app.test_client()


def test_startup_without_database_packages():
    code = '''
import importlib.abc, sys
class BlockDB(importlib.abc.MetaPathFinder):
    def find_spec(self, fullname, path=None, target=None):
        if fullname.split('.')[0] in {'sqlalchemy','flask_sqlalchemy','pymysql'}:
            raise AssertionError('Web imported a DB package: '+fullname)
sys.meta_path.insert(0,BlockDB())
from app import create_app
app=create_app({'API_BASE_URL':'http://127.0.0.1:5000','SERVER_PORT':5001})
assert 'sqlalchemy' not in app.extensions
assert not any(k.startswith('DB_') or k.startswith('SQLALCHEMY') for k in app.config)
assert app.test_client().get('/').status_code==200
assert app.test_client().get('/api/health').json['data']['database_access'] is False
'''
    result = subprocess.run([sys.executable, "-c", code], cwd=Path(__file__).resolve().parents[1], capture_output=True, text=True)
    assert result.returncode == 0, result.stderr


@pytest.mark.parametrize("path", ["/", "/overview", "/inspections", "/operations", "/analytics", "/alerts", "/criteria"])
def test_pages_do_not_query_database_or_api(client, server, path):
    response = client.get(path)
    assert response.status_code == 200
    assert "사무실 조회 화면" in response.text
    assert "가상 데이터 불러오기" not in response.text
    assert not server.requests
    assert 'compact.css' in response.text
    assert '조회 전용' in response.text


def test_history_landing_and_overview_navigation(client, server):
    from html.parser import HTMLParser

    class Links(HTMLParser):
        def __init__(self):
            super().__init__()
            self.links = []
        def handle_starttag(self, tag, attrs):
            if tag == 'a':
                self.links.append(dict(attrs))

    for path in ['/', '/inspections']:
        html = client.get(path).text
        assert '<h1>검사 이력</h1>' in html and 'id="history-form"' in html
        links = Links()
        links.feed(html)
        nav = [a for a in links.links if 'nav-link' in a.get('class', '')]
        assert [a['href'] for a in nav[:2]] == ['/inspections', '/overview']
        assert nav[0].get('aria-current') == 'page'
        assert any(a.get('href') == '/overview' and 'button' in a.get('class', '') for a in links.links)
    assert '<h1>검사 현황</h1>' in client.get('/overview').text
    assert not server.requests


def test_actual_read_contract_and_pin_details(client, server):
    result = client.get("/api/dashboard/passages/1")
    assert result.status_code == 200
    data = result.json["data"]
    assert data["passage"]["final_judgment"] == "NG"
    assert data["display"]["final_judgment"] == "DEFECT"
    assert data["display"]["cameras"][1]["missing_pin_numbers"] == [3, 6]
    assert [d["pin_number"] for d in data["passage"]["results"][1]["defects"]] == [3, 6]
    assert data["scope"] == "SINGLE_PASSAGE" and data["inspection_source_available"] is False
    assert server.requests == [("GET", "/api/v1/mfc/inspections/1"), ("GET", "/api/v1/passages/1")]
    assert result.headers["Cache-Control"] == "no-store"


def test_history_and_detail_are_separate_without_fetching(client, server):
    history = client.get('/inspections')
    detail = client.get('/inspections/1')
    assert 'history-rows' in history.text and '조회 기간 바로 선택' in history.text
    assert '<fieldset disabled>' not in history.text and '9001' not in history.text
    assert 'data-detail-id="1"' in detail.text and 'record-facts' in detail.text
    assert not server.requests


def test_old_history_bookmark_keeps_its_passage(client, server):
    response = client.get('/inspections?passage_id=1')
    assert response.status_code == 302 and response.headers['Location'] == '/inspections/1'
    assert client.get('/inspections?passage_id=' + '9' * 5000).status_code == 400
    assert not server.requests


def test_preview_is_opt_in_and_cannot_override_live_errors(app, client, server):
    app.config['UI_PREVIEW_ENABLED'] = False
    for path in ['/preview/data', '/preview/inspections', '/preview/inspections/9001']:
        assert client.get(path).status_code == 404
    app.config['UI_PREVIEW_ENABLED'] = True
    data = client.get('/preview/data').json['data']
    assert data['source'] == 'UI_PREVIEW' and data['persisted'] is False
    assert len(data['records']) == 12 and not server.requests
    server.put('/api/v1/mfc/inspections/1', {'code': 'PASSAGE_NOT_FOUND'}, 404)
    response = client.get('/api/dashboard/passages/1')
    assert response.status_code == 404 and 'UI_PREVIEW' not in response.text


def test_preview_keeps_module_sides_errors_and_pending_distinct(app, client, server):
    app.config['UI_PREVIEW_ENABLED'] = True
    records = client.get('/preview/data').json['data']['records']
    assert all(r['source'] == 'UI_PREVIEW' and r['persisted'] is False for r in records)
    for record in records:
        if record['display']['component_type'] == 'CAMERA_MODULE':
            assert all(c['status'] == 'NOT_REQUIRED' for c in record['display']['cameras'][1:])
            assert len(record['passage']['results']) == 1
        if record['display']['execution_status'] in ('FAULT', 'PENDING'):
            assert record['display']['final_judgment'] is None
            assert record['passage']['final_judgment'] is None
    page = client.get('/preview/inspections/9002')
    assert page.status_code == 200 and 'data-mode="preview"' in page.text
    assert '가상 데이터 · 화면 검토용' in page.text
    assert not server.requests


@pytest.mark.parametrize('path', ['/inspections/0', '/inspections/2147483648', '/preview/inspections/0'])
def test_detail_id_bounds(app, client, server, path):
    app.config['UI_PREVIEW_ENABLED'] = True
    assert client.get(path).status_code == 400
    assert not server.requests


def test_latest_uses_real_returned_id_not_a_scan(client, server):
    data = client.get("/api/dashboard/passages/latest").json["data"]
    assert data["passage"]["passage_id"] == 1
    assert server.requests == [("GET", "/api/v1/mfc/inspections/latest"), ("GET", "/api/v1/passages/1")]


def test_running_api_is_not_database_ready(client, server):
    server.put("/api/v1/database/health", {"code": "DATABASE_UNAVAILABLE", "message": "Password=do-not-leak"}, 503)
    connection = client.get("/api/dashboard/connection").json["data"]
    assert connection["api"]["ok"] is True and connection["database"]["ok"] is False
    result = client.get("/api/ready")
    assert result.status_code == 503 and "do-not-leak" not in result.text


def test_readiness_keeps_schema_and_storage_unverified(client):
    result = client.get("/api/ready")
    assert result.status_code == 200
    assert result.json["data"]["schema_verified"] is False
    assert result.json["data"]["ready_for_inspections"] is False


@pytest.mark.parametrize("code", ["NO_INSPECTIONS", "PASSAGE_NOT_FOUND"])
def test_missing_record_is_404_without_demo_fallback(client, server, code):
    server.put("/api/v1/mfc/inspections/latest", {"code": code}, 404)
    response = client.get("/api/dashboard/passages/latest")
    assert response.status_code == 404 and response.json["error"]["code"] == code
    assert len(server.requests) == 1


@pytest.mark.parametrize("method", ["post", "put", "patch", "delete"])
def test_writes_are_not_forwarded(client, server, method):
    for path in ("/api/passages", "/api/dashboard/demo", "/api/dashboard/monitoring/scenario", "/api/dashboard/alerts/1/actions", "/api/dashboard/work-orders/current", "/api/dashboard/work-orders/12"):
        response = getattr(client, method)(path, json={})
        assert response.status_code == 405 and response.headers["Allow"] == "GET"
    assert not server.requests


def test_missing_capabilities_do_not_fabricate_statistics(client, server):
    response = client.get("/api/dashboard/snapshot")
    assert response.status_code == 501 and response.json["error"]["code"] == "API_CAPABILITY_PENDING"
    assert not server.requests


@pytest.mark.parametrize("pid", [0, 2147483648])
def test_bad_ids_do_not_call_upstream(client, server, pid):
    assert client.get(f"/api/dashboard/passages/{pid}").status_code == 400
    assert not server.requests


@pytest.mark.parametrize("change", ["demo", "wrong_id", "wrong_component", "missing_role", "unknown_state", "unsafe_image", "wrong_image_id", "bad_defect", "bad_pin", "bad_criteria_version"])
def test_bad_or_mixed_contract_is_rejected(client, server, change):
    display, raw = view(), passage()
    if change == "demo": display["data_source"] = "DEMO"
    if change == "wrong_id": display["passage_id"] = 2
    if change == "wrong_component": display["component_type"] = "CAMERA_MODULE"
    if change == "missing_role": display["cameras"][2]["camera_role"] = "LEFT"
    if change == "unknown_state": display["cameras"][0]["status"] = "FINE"
    if change == "unsafe_image": display["cameras"][0]["image_url"] = "http://untrusted.invalid/secret"
    if change == "wrong_image_id": display["cameras"][0]["image_url"] = "/api/v1/mfc/images/2"
    if change == "bad_defect": raw["results"][1]["defects"][0]["defect_id"] = 0
    if change == "bad_pin": display["cameras"][1]["missing_pin_numbers"] = [True]
    if change == "bad_criteria_version": raw["results"][0]["criteria_version"] = 42
    server.put("/api/v1/mfc/inspections/1", display)
    server.put("/api/v1/passages/1", raw)
    assert client.get("/api/dashboard/passages/1").status_code == 502


def test_module_sides_are_not_required_and_not_pass(client, server):
    raw, display = passage(), view()
    raw.update(component_type="RASPBERRY_PI_CAMERA_MODULE", final_judgment="OK", results=[raw["results"][0]])
    display.update(component_type="CAMERA_MODULE", final_judgment="PASS")
    for camera in display["cameras"][1:]:
        camera.update(status="NOT_REQUIRED", missing_pin_numbers=[], defect_codes=[], inspected_at=None)
    server.put("/api/v1/mfc/inspections/1", display)
    server.put("/api/v1/passages/1", raw)
    result = client.get("/api/dashboard/passages/1")
    assert result.status_code == 200
    assert result.json["data"]["display"]["cameras"][1]["status"] == "NOT_REQUIRED"


def test_duplicate_results_remain_visible_with_api_hold(client, server):
    raw, display = passage(), view()
    second = copy.deepcopy(raw["results"][1]); second["result_id"] = 4; second["defects"] = []
    raw["results"].append(second)
    display["cameras"][1].update(status="HOLD", missing_pin_numbers=[], defect_codes=[], reason="동일 카메라 결과 여러 건")
    display["final_judgment"] = "HOLD"
    server.put("/api/v1/mfc/inspections/1", display); server.put("/api/v1/passages/1", raw)
    result = client.get("/api/dashboard/passages/1").json["data"]
    assert len(result["passage"]["results"]) == 4 and result["display"]["final_judgment"] == "HOLD"


def test_image_uses_fixed_api_path_and_missing_image_status(client, server):
    server.put("/api/v1/mfc/images/1", b"BM" + bytes(20), mime="image/bmp")
    response = client.get("/api/images/1")
    assert response.status_code == 200 and response.mimetype == "image/bmp"
    server.put("/api/v1/mfc/images/1", {"code": "IMAGE_NOT_AVAILABLE"}, 404)
    assert client.get("/api/images/1").status_code == 404


def test_image_reference_is_local_proxy(client, server):
    display = view(); display["cameras"][0]["image_url"] = "/api/v1/mfc/images/1"
    server.put("/api/v1/mfc/inspections/1", display)
    assert client.get("/api/dashboard/passages/1").json["data"]["display"]["cameras"][0]["image_proxy_url"] == "/api/images/1"


@pytest.mark.parametrize("body,mime", [(b"<html>secret</html>", "text/html"), (b"bad-json", "application/json"), ([], "application/json")])
def test_non_json_contract_does_not_leak_body(client, server, body, mime):
    server.put("/api/v1/database/health", body, mime=mime)
    response = client.get("/api/ready")
    assert response.status_code == 502 and "secret" not in response.text


def test_redirects_are_not_followed(client, server):
    server.put("/api/v1/database/health", b"", 302, headers={"Location": "http://untrusted.invalid/secret"})
    assert client.get("/api/ready").status_code == 502
    assert len(server.requests) == 1


def test_timeout_is_not_an_empty_success(app, server):
    app.extensions["inspection_api"].timeout = 0.1
    server.put("/api/v1/database/health", {}, delay=0.3)
    assert app.test_client().get("/api/ready").status_code == 504


def test_size_limits(app, server):
    app.extensions["inspection_api"].JSON_LIMIT = 10
    assert app.test_client().get("/api/ready").status_code == 502
    server.put("/api/v1/mfc/images/1", b"<script>not an image</script>", mime="image/png")
    assert app.test_client().get("/api/images/1").status_code == 502


def test_interrupted_response_is_connection_failure(app, monkeypatch):
    class BrokenResponse:
        def __enter__(self):
            return self

        def __exit__(self, *args):
            pass

        def read(self, size):
            raise IncompleteRead(b"partial-secret", 100)

    monkeypatch.setattr(app.extensions["inspection_api"].opener, "open", lambda *args, **kwargs: BrokenResponse())
    response = app.test_client().get("/api/ready")
    assert response.status_code == 503 and "partial-secret" not in response.text


@pytest.mark.parametrize("url", ["mysql://localhost:3306", "http://user:password@localhost:5000", "http://localhost:5000/path", "http://localhost:5000?x=1", "http://127.0.0.1:5001", "http://localhost:0"])
def test_invalid_origin_and_local_port_conflict(url):
    with pytest.raises(ValueError):
        create_app({"API_BASE_URL": url, "SERVER_PORT": 5001})


def test_preview_csv_is_opt_in_and_live_export_requires_valid_date(app, client, server):
    from html.parser import HTMLParser

    class Buttons(HTMLParser):
        def __init__(self):
            super().__init__()
            self.csv = []
        def handle_starttag(self, tag, attrs):
            values = dict(attrs)
            if tag == "button" and values.get("id") == "history-csv":
                self.csv.append(values)

    app.config["UI_PREVIEW_ENABLED"] = False
    assert client.get("/preview/inspections.csv?date=2026-10-20").status_code == 404
    page = client.get("/inspections")
    buttons = Buttons()
    buttons.feed(page.text)
    assert len(buttons.csv) == 1 and "disabled" not in buttons.csv[0]
    assert 'id="csv-dialog"' in page.text
    assert client.get("/api/dashboard/export.csv").status_code == 400
    assert not server.requests


def test_preview_csv_exports_whole_kst_day_not_five_page_rows(app, client, server):
    import csv
    from io import StringIO

    app.config["UI_PREVIEW_ENABLED"] = True
    response = client.get("/preview/inspections.csv?date=2026-10-20")
    assert response.status_code == 200
    assert response.data.startswith(b"\xef\xbb\xbf")
    assert response.content_type == "text/csv; charset=utf-8"
    assert "attachment" in response.headers["Content-Disposition"]
    assert "2026-10-20_UI_PREVIEW.csv" in response.headers["Content-Disposition"]
    assert response.headers["Cache-Control"] == "no-store"
    rows = list(csv.DictReader(StringIO(response.data.decode("utf-8-sig"))))
    assert [int(row["회차"]) for row in rows] == list(range(9012, 9005, -1))
    assert len(rows) == 7  # The screen shows five per page; the date contains seven.
    assert all(row["회차 생성 시각(한국시간)"].startswith("2026-10-20 ") for row in rows)
    assert all(row["출처"] == "UI_PREVIEW · 가상 자료 · DB 미저장" for row in rows)
    by_id = {row["회차"]: row for row in rows}
    assert by_id["9012"]["누락 핀"] == "LEFT: 3,6"
    assert by_id["9008"]["누락 핀"] == "LEFT: 3,6 / RIGHT: 11"
    assert by_id["9009"]["판정·상태"] == "설비·실행 오류" and by_id["9009"]["DB 최종 판정"] == ""
    assert by_id["9006"]["RIGHT"] == "검사 대기"
    assert by_id["9011"]["LEFT"] == by_id["9011"]["RIGHT"] == "검사 대상 아님"
    assert not server.requests


@pytest.mark.parametrize("query", [
    "", "?date=20261020", "?date=2026-02-30", "?date=2026-10-20&date=2026-10-19",
    "?date=2026-10-20&page=1", "?date=0000-01-01", "?date=2026-10-20%0D%0AX-Test:bad",
])
def test_preview_csv_rejects_invalid_or_ambiguous_dates(app, client, server, query):
    app.config["UI_PREVIEW_ENABLED"] = True
    response = client.get("/preview/inspections.csv" + query)
    assert response.status_code == 400 and response.json["error"]["code"] == "INVALID_EXPORT_DATE"
    assert "Content-Disposition" not in response.headers
    assert not server.requests


def test_preview_csv_empty_day_does_not_download_examples_from_other_dates(app, client, server):
    app.config["UI_PREVIEW_ENABLED"] = True
    response = client.get("/preview/inspections.csv?date=2026-10-21")
    assert response.status_code == 404 and response.json["error"]["code"] == "NO_PREVIEW_INSPECTIONS"
    assert "Content-Disposition" not in response.headers
    assert not server.requests


def test_csv_uses_kst_midnight_boundaries_and_safe_excel_cells():
    import csv
    from datetime import date
    from io import StringIO
    from app.history_export import preview_day_csv
    from app.preview_data import records

    source = []
    stamps = ["2026-10-19T14:59:59+00:00", "2026-10-19T15:00:00+00:00",
              "2026-10-20T14:59:59+00:00", "2026-10-20T15:00:00+00:00"]
    for index, stamp in enumerate(stamps, 1):
        record = copy.deepcopy(records()[0])
        record["passage"].update(passage_id=index, created_at=stamp)
        record["display"]["component_type"] = '  =HYPERLINK("example", "쉼표, 줄\n바꿈")'
        source.append(record)
    rows = list(csv.DictReader(StringIO(preview_day_csv(source, date(2026, 10, 20)).lstrip("\ufeff"))))
    assert [row["회차"] for row in rows] == ["3", "2"]
    assert rows[1]["회차 생성 시각(한국시간)"] == "2026-10-20 00:00:00"
    assert rows[0]["회차 생성 시각(한국시간)"] == "2026-10-20 23:59:59"
    assert rows[0]["품종"] == '\'  =HYPERLINK("example", "쉼표, 줄\n바꿈")'
    source[0]["source"] = "DATABASE"
    with pytest.raises(ValueError):
        preview_day_csv(source, date(2026, 10, 20))


def work_order():
    """Test-only HTTP contract, never loaded by an operational page."""
    return {"work_order_id": 12, "name": "HTTP contract test", "recipe_version": None,
            "status": "RUNNING", "started_at": "2026-10-21T01:00:00+00:00", "ended_at": None,
            "created_at": "2026-10-21T01:00:00+00:00"}


@pytest.mark.parametrize('suffix', ['current', '12'])
def test_work_order_reads_use_published_endpoint(client, server, suffix):
    value = work_order()
    value['private_extra'] = 'do-not-forward'
    server.put('/api/v1/work-orders/' + suffix, value)
    response = client.get('/api/dashboard/work-orders/' + suffix)
    assert response.status_code == 200
    assert response.json['data'] == {'work_order': work_order(), 'scope': 'WORK_ORDER_READ', 'device_state_available': False}
    assert server.requests == [('GET', '/api/v1/work-orders/' + suffix)]
    assert 'do-not-forward' not in response.text


@pytest.mark.parametrize('code,status', [('NO_RUNNING_WORK_ORDER',404), ('WORK_ORDER_NOT_FOUND',404), ('MULTIPLE_RUNNING_WORK_ORDERS',409)])
def test_work_order_empty_or_conflict_is_not_demo(client, server, code, status):
    server.put('/api/v1/work-orders/current', {'code': code, 'message': 'secret'}, status)
    response = client.get('/api/dashboard/work-orders/current')
    assert response.status_code == status and response.json['error']['code'] == code
    assert 'secret' not in response.text and 'work_order' not in response.json
    assert len(server.requests) == 1


def test_old_api_without_work_orders_is_explicitly_pending(client, server):
    server.put('/api/v1/work-orders/current', b'', 404, mime='text/plain')
    response = client.get('/api/dashboard/work-orders/current')
    assert response.status_code == 501 and response.json['error']['code'] == 'WORK_ORDER_API_PENDING'


@pytest.mark.parametrize('field,value', [('work_order_id',13), ('work_order_id',True), ('status','NORMAL'),
    ('name',None), ('recipe_version',42), ('created_at','not-time'), ('started_at','2026-10-21T01:00:00'),
    ('ended_at','2026-10-20T01:00:00Z')])
def test_mismatched_work_order_contract_is_rejected(client, server, field, value):
    record = work_order(); record[field] = value
    server.put('/api/v1/work-orders/12', record)
    assert client.get('/api/dashboard/work-orders/12').status_code == 502


def test_current_work_order_must_be_running_and_invalid_id_is_not_forwarded(client, server):
    value = work_order(); value['status'] = 'COMPLETED'
    server.put('/api/v1/work-orders/current', value)
    assert client.get('/api/dashboard/work-orders/current').status_code == 502
    server.requests.clear()
    for value in [0,2147483648]:
        assert client.get(f'/api/dashboard/work-orders/{value}').status_code == 400
    assert not server.requests


@pytest.mark.parametrize('page,control', [('operations','work-order-form'),('analytics','workspace-cameras'),
    ('criteria','workspace-versions'),('alerts','quality-alert-form')])
def test_workspaces_have_distinct_controls_and_no_fixture_data(client, server, page, control):
    from html.parser import HTMLParser
    class Ids(HTMLParser):
        def __init__(self):
            super().__init__(); self.ids=[]
        def handle_starttag(self, tag, attrs):
            value=dict(attrs).get('id')
            if value: self.ids.append(value)
    response = client.get('/'+page)
    ids=Ids(); ids.feed(response.text)
    assert control in ids.ids and len(ids.ids)==len(set(ids.ids))
    assert 'UI_PREVIEW' not in response.text and '9002' not in response.text
    assert not server.requests


def quality_summary_fixture():
    """Test-only server responses; operational code has no quality sample records."""
    items=[]
    for component, defect in [('MCP3008','MCP_LABEL_MISSING'),('MCP3008','MCP_PIN_MISSING'),('CAMERA_MODULE','CAM_LENS_MISSING')]:
        items.append({'component_type':component,'defect_type':defect,'process_code':None,'process_name':None,
            'sample_status':'COLLECTING','severity':None,'valid_count':0,'defect_count':0,'excluded_count':7,
            'defect_rate_percent':None,'warning_percent':3,'inspection_request_percent':5,'minimum_count':100,
            'last_valid_passage_id':None,'window':{'kind':'TIME','time_basis':'PASSAGE_CREATED_AT_UTC','minutes':60,
                'start':'2026-10-21T01:00:00+00:00','end':'2026-10-21T02:00:00+00:00'}})
    return {'data_source':'DATABASE','generated_at':'2026-10-21T02:00:00+00:00','policy_status':'TEMPORARY','items':items}


def quality_alert_fixture():
    item=quality_summary_fixture()['items'][1]
    item.update(alert_id=42,status='OPEN',severity='WARNING',title='TEST_ONLY',message='contract test',check_guide='test only',
                valid_count=100,defect_count=3,defect_rate_percent=3,threshold_percent=3,policy_status='TEMPORARY',
                occurred_at='2026-10-21T01:40:00+00:00',acknowledged_at=None,resolved_at=None)
    return {'data_source':'DATABASE','generated_at':'2026-10-21T02:00:00+00:00','items':[item]}


def test_quality_collecting_remains_unknown_not_normal(client, server):
    server.put('/api/v1/quality/summary',quality_summary_fixture())
    response=client.get('/api/dashboard/quality/summary')
    assert response.status_code==200
    assert response.json['data']==quality_summary_fixture()
    assert all(row['severity'] is None and row['defect_rate_percent'] is None for row in response.json['data']['items'])
    assert server.requests==[('GET','/api/v1/quality/summary')]


@pytest.mark.parametrize('rate,severity',[(0,'NORMAL'),(3,'WARNING'),(5,'INSPECTION_REQUEST')])
def test_quality_preserves_server_reported_ready_state(client, server, rate, severity):
    data=quality_summary_fixture(); item=data['items'][1]
    item.update(sample_status='READY',severity=severity,valid_count=100,defect_count=rate,defect_rate_percent=rate,last_valid_passage_id=101)
    server.put('/api/v1/quality/summary',data)
    response=client.get('/api/dashboard/quality/summary')
    assert response.status_code==200 and response.json['data']['items'][1]['severity']==severity
    assert response.json['data']['items'][1]['defect_count']==rate


@pytest.mark.parametrize('field,value',[('valid_count',True),('defect_count',1),('sample_status','NORMAL'),('severity','NORMAL'),
    ('defect_rate_percent',0),('minimum_count',0),('excluded_count',-1),('warning_percent',float('nan')),
    ('process_name',False),('last_valid_passage_id',0)])
def test_quality_bad_item_is_not_an_empty_success(client, server, field, value):
    data=quality_summary_fixture(); data['items'][0][field]=value
    server.put('/api/v1/quality/summary',data)
    assert client.get('/api/dashboard/quality/summary').status_code==502


@pytest.mark.parametrize('case',['wrapper','source','time','window','duplicate_type','missing_type'])
def test_quality_bad_header_window_or_types_are_rejected(client, server, case):
    data=quality_summary_fixture()
    if case=='wrapper':data={'data':data}
    if case=='source':data['data_source']='DEMO'
    if case=='time':data['generated_at']='2026-10-21T11:00:00+09:00'
    if case=='window':data['items'][0]['window']['end']=data['items'][0]['window']['start']
    if case=='duplicate_type':data['items'][2]=copy.deepcopy(data['items'][1])
    if case=='missing_type':data['items'].pop()
    server.put('/api/v1/quality/summary',data)
    assert client.get('/api/dashboard/quality/summary').status_code==502


@pytest.mark.parametrize('status',['active','all','OPEN','ACKNOWLEDGED','RESOLVED'])
def test_quality_alerts_use_only_encoded_allowlisted_filters(client, server, status):
    data=quality_alert_fixture()
    if status in ('ACKNOWLEDGED','RESOLVED'):data['items'][0]['status']=status
    data['items'][0]['private_extra']='do-not-forward'
    server.put('/api/v1/quality/alerts?status='+status+'&limit=50',data)
    response=client.get('/api/dashboard/quality/alerts?status='+status+'&limit=50')
    assert response.status_code==200
    assert 'do-not-forward' not in response.text
    assert response.json['data']['total_count_available'] is False
    assert server.requests==[('GET','/api/v1/quality/alerts?status='+status+'&limit=50')]


@pytest.mark.parametrize('query',['status=active&status=all','limit=1&limit=2','limit=0','limit=101','limit=1.5','limit=-1',
    'status=http://example.invalid','url=http://example.invalid','from_date=2026-10-21','page=2'])
def test_quality_alert_invalid_filters_never_reach_api(client, server, query):
    assert client.get('/api/dashboard/quality/alerts?'+query).status_code==400
    assert not server.requests


def test_generic_get_still_rejects_query_and_history_page_does_not_fetch(app, client, server):
    with pytest.raises(ValueError):app.extensions['inspection_api'].get_json('/api/v1/quality/alerts?status=all')
    assert client.get('/api/dashboard/quality/summary?from_date=2026-10-21').status_code==400
    assert client.get('/api/dashboard/export.csv').status_code==400
    assert client.get('/inspections').status_code==200
    assert not server.requests


@pytest.mark.parametrize('code,status,expected',[('QUALITY_DISABLED',503,'QUALITY_DISABLED'),('OTHER_DB_FAILURE',503,'QUALITY_UNAVAILABLE'),
    ('unknown',404,'QUALITY_API_NOT_APPLIED'),('conflict',409,'QUALITY_CONFLICT')])
def test_quality_errors_are_sanitized_and_distinguished(client, server, code, status, expected):
    server.put('/api/v1/quality/summary',{'code':code,'message':'SQL Password=do-not-forward'},status)
    response=client.get('/api/dashboard/quality/summary')
    assert response.status_code==status and response.json['error']['code']==expected
    assert 'do-not-forward' not in response.text
    if code=='QUALITY_DISABLED':assert 'DB' not in response.json['error']['message']


def test_quality_plain_500_is_generic_error_not_raw_body(client, server):
    server.put('/api/v1/quality/summary',b'Password=do-not-forward',500,mime='text/plain')
    response=client.get('/api/dashboard/quality/summary')
    assert response.status_code==502 and 'do-not-forward' not in response.text


@pytest.mark.parametrize('case',['duplicate_id','too_many','wrong_status','bad_timestamp','bad_policy'])
def test_quality_alert_invalid_contract_is_rejected(client, server, case):
    data=quality_alert_fixture()
    limit=1 if case=='too_many' else 50
    if case in ('duplicate_id','too_many'):data['items'].append(copy.deepcopy(data['items'][0]))
    if case=='wrong_status':data['items'][0]['status']='RESOLVED'
    if case=='bad_timestamp':data['items'][0]['occurred_at']=None
    if case=='bad_policy':data['items'][0]['policy_status']='FINAL'
    server.put(f'/api/v1/quality/alerts?status=active&limit={limit}',data)
    assert client.get(f'/api/dashboard/quality/alerts?limit={limit}').status_code==502


def test_quality_empty_alerts_does_not_supply_a_global_total(client, server):
    data=quality_alert_fixture(); data['items']=[]
    server.put('/api/v1/quality/alerts?status=active&limit=50',data)
    response=client.get('/api/dashboard/quality/alerts')
    assert response.status_code==200 and response.json['data']['items']==[]
    assert 'total_count' not in response.json['data']


def test_no_web_mutation_controls_or_forwarding(client, server):
    from html.parser import HTMLParser
    class Controls(HTMLParser):
        def __init__(self):super().__init__(); self.fields=[]
        def handle_starttag(self, tag, attrs):
            if tag in ('input','textarea','select','button'):self.fields.append(dict(attrs))
    for path in ('/alerts','/criteria'):
        parser=Controls(); parser.feed(client.get(path).text)
        assert not any(f.get('id','').startswith(('alert-action','alert-actor','alert-note','rule-')) for f in parser.fields)
    for path in ('/api/dashboard/quality/alerts/1/acknowledge','/api/dashboard/quality/alerts/1/resolve','/api/v1/quality/evaluate'):
        assert client.post(path,json={}).status_code==405
    assert not server.requests


@pytest.mark.parametrize('pin,accepted',[(9,True),(16,True),(1,False),(8,False),(17,False)])
def test_right_pin_number_contract(client, server, pin, accepted):
    data, raw=view(),passage()
    data['cameras'][2].update(status='DEFECT',missing_pin_numbers=[pin],defect_codes=['MCP_PIN_MISSING'])
    raw['results'][2]['defects']=[{'defect_id':3,'defect_type':'PIN_MISSING','location':'RIGHT','pin_number':pin}]
    server.put('/api/v1/passages/1',raw);server.put('/api/v1/mfc/inspections/1',data)
    assert client.get('/api/dashboard/passages/1').status_code==(200 if accepted else 502)


@pytest.mark.parametrize('source', ['SIMULATOR', 'VISION_PC', 'LEGACY_TOOL'])
def test_optional_detail_source_is_preserved_without_claiming_discharge(client, server, source):
    raw = passage()
    raw.update(source=source, product_inspection_id='0123456789abcdef0123456789abcdef')
    server.put('/api/v1/passages/1', raw)
    response = client.get('/api/dashboard/passages/1')
    assert response.status_code == 200
    bundle = response.json['data']
    assert bundle['inspection_source_available'] is True
    assert bundle['passage']['source'] == source
    assert bundle['passage']['product_inspection_id'] == raw['product_inspection_id']
    assert bundle['discharge_confirmation_available'] is False
    assert server.requests == [('GET', '/api/v1/mfc/inspections/1'), ('GET', '/api/v1/passages/1')]


@pytest.mark.parametrize('extra', [{'source': ''}, {'source': 1}, {'product_inspection_id': 'passage:1'}])
def test_malformed_optional_detail_identity_is_not_displayed(client, server, extra):
    raw = passage()
    raw.update(extra)
    server.put('/api/v1/passages/1', raw)
    response = client.get('/api/dashboard/passages/1')
    assert response.status_code == 502
    assert response.json['error']['code'] == 'API_BAD_RESPONSE'
