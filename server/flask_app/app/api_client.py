"""Bounded GET-only client for the inspected ASP.NET Core contract."""
import json
import csv
from io import StringIO
import math
import re
import socket
from datetime import datetime
from http.client import HTTPException as TransportError
from urllib.error import HTTPError, URLError
from urllib.parse import urlencode, urlsplit
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener

from .validation import ApiError


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, request, file, code, message, headers, url):
        return None


class ApiClient:
    JSON_LIMIT = 2 * 1024 * 1024
    IMAGE_LIMIT = 10 * 1024 * 1024
    CSV_LIMIT = 20 * 1024 * 1024
    ERROR_MESSAGES = {
        "NO_INSPECTIONS": "아직 저장된 검사 회차가 없습니다.",
        "PASSAGE_NOT_FOUND": "해당 검사 회차가 없습니다.",
        "IMAGE_NOT_AVAILABLE": "이미지 파일이 준비되지 않았습니다.",
        "DATABASE_UNAVAILABLE": "API 서버의 DB 연결·권한·테이블 상태를 확인해 주세요.",
        "INVALID_PASSAGE_ID": "회차 번호는 양의 정수여야 합니다.",
        "INVALID_RESULT_ID": "검사 결과 번호는 양의 정수여야 합니다.",
        "INVALID_WORK_ORDER_ID": "작업 번호는 양의 정수여야 합니다.",
        "NO_RUNNING_WORK_ORDER": "진행 중인 작업 기록이 없습니다. 장비의 정지 여부를 뜻하지는 않습니다.",
        "WORK_ORDER_NOT_FOUND": "해당 작업 번호가 없습니다.",
        "MULTIPLE_RUNNING_WORK_ORDERS": "진행 중 작업이 여러 개입니다. 작업을 임의 선택하지 말고 담당자에게 확인해 주세요.",
    }

    def __init__(self, base_url, timeout=5, web_port=5001):
        try:
            parts = urlsplit(base_url)
            port = parts.port if parts.port is not None else (443 if parts.scheme == "https" else 80)
            web_port = int(web_port)
            valid = (parts.scheme in ("http", "https") and parts.hostname
                     and not parts.username and not parts.password and not parts.query
                     and not parts.fragment and parts.path in ("", "/") and 1 <= port <= 65535)
            timeout = float(timeout)
            if not valid or not 1 <= web_port <= 65535 or not math.isfinite(timeout) or not 0.1 <= timeout <= 30:
                raise ValueError
            if parts.hostname.lower() in ("localhost", "127.0.0.1", "::1", "0.0.0.0") and port == web_port:
                raise ValueError
        except (ValueError, TypeError, AttributeError):
            raise ValueError("API_BASE_URL must be an HTTP(S) origin on a different port; timeout must be 0.1..30 seconds.") from None
        self.base_url = base_url.rstrip("/")
        self.timeout = timeout
        self.opener = build_opener(ProxyHandler({}), NoRedirect())

    def _request(self, path, limit, accept, query=None):
        if not path.startswith("/api/v1/") or "?" in path or "#" in path:
            raise ValueError("Only fixed API paths are supported.")
        suffix = ""
        if query is not None:
            if path == "/api/v1/quality/alerts" and set(query) == {"status", "limit"}:
                validate_alert_filter(query["status"], query["limit"])
            elif path in ("/api/v1/passages", "/api/v1/passages/export.csv"):
                from .history_contract import history_query
                query = history_query(query, export=path.endswith(".csv"))
            elif path == "/api/v1/statistics/inspections":
                from .statistics_contract import statistics_query
                query = statistics_query(query)
            else:
                raise ValueError("Only dedicated read filters are supported.")
            suffix = "?" + urlencode(query)
        request = Request(self.base_url + path + suffix, headers={"Accept": accept}, method="GET")
        try:
            with self.opener.open(request, timeout=self.timeout) as response:
                if path == "/api/v1/passages/export.csv" and response.status != 200:
                    bad_contract()
                content = response.read(limit + 1)
                if len(content) > limit:
                    raise ApiError("API 응답이 허용 크기를 초과했습니다.", 502, "API_BAD_RESPONSE")
                if path == "/api/v1/passages/export.csv":
                    length = response.headers.get("Content-Length")
                    if length is not None and (not length.isascii() or not length.isdecimal()
                                               or len(length) > 10 or int(length) != len(content)):
                        bad_contract()
                return content, response.headers.get_content_type()
        except HTTPError as error:
            try:
                body = json.loads(error.read(65536))
                code = body.get("code") if isinstance(body, dict) else None
                if not isinstance(code, str):
                    code = None
            except (ValueError, UnicodeError):
                code = None
            finally:
                error.close()
            if path == "/api/v1/statistics/inspections":
                messages = {
                    "INVALID_STATISTICS_FILTER": "기간·품종·출처 조건을 확인하세요.",
                    "STATISTICS_RANGE_LIMIT": "시작일·종료일을 포함해 최대 31일까지 조회할 수 있습니다.",
                    "STATISTICS_RESULT_LIMIT": "검사 기록이 1만 제품을 초과합니다. 기간이나 품종을 좁혀 다시 조회하세요.",
                    "STATISTICS_DATABASE_UNAVAILABLE": "통계 DB 조회가 불가능합니다. API 담당자에게 연결·읽기 권한을 확인하세요.",
                    "STATISTICS_DATA_INVALID": "서버의 통계 자료·설정을 확인해야 합니다.",
                }
                if error.code in (400, 503) and code in messages:
                    raise ApiError(messages[code], error.code, code) from None
                if error.code == 404:
                    raise ApiError("기간 통계 API가 실행 서버에 아직 적용되지 않았습니다. API 담당자에게 버전을 확인하세요.", 404, "STATISTICS_API_NOT_APPLIED") from None
                if error.code == 400:
                    raise ApiError("기간·품종·출처 조건을 확인하세요.", 400, "INVALID_STATISTICS_FILTER") from None
            if path in ("/api/v1/passages", "/api/v1/passages/export.csv"):
                if path.endswith('.csv'):
                    messages = {
                        (400, "CSV_RANGE_LIMIT"): "시작일과 종료일을 포함해 최대 31일까지 내보낼 수 있습니다.",
                        (503, "HISTORY_RESULT_LIMIT"): "검색 후보가 1만 회차를 초과했습니다. 기간·품종·출처를 좁혀 다시 조회하세요.",
                        (503, "CSV_SIZE_LIMIT"): "CSV가 20 MiB를 초과합니다. 기간이나 검색 조건을 좁혀 주세요.",
                        (503, "HISTORY_DATABASE_UNAVAILABLE"): "CSV의 DB 조회가 불가능합니다. API 담당자에게 연결·읽기 권한을 확인하세요.",
                        (503, "HISTORY_CONFIGURATION_INVALID"): "CSV 자료·설정을 확인해야 합니다. API 담당자에게 확인하세요.",
                    }
                    if (error.code, code) in messages:
                        raise ApiError(messages[(error.code, code)], error.code, code) from None
                if error.code == 400:
                    if path.endswith('.csv') and query and 'from_date' in query:
                        raise ApiError("기간 CSV 요청이 거부됐습니다. 검색 조건과 API의 기간 CSV 규격 지원 여부를 확인하세요.", 400, "INVALID_HISTORY_QUERY") from None
                    raise ApiError("날짜·출처·검색 조건을 확인하세요.", 400, "INVALID_HISTORY_QUERY") from None
                if error.code == 404:
                    if code in ("NO_INSPECTIONS", "NO_DATA", "NO_INSPECTIONS_FOR_DATE", "NO_EXPORT_DATA"):
                        raise ApiError("선택한 날짜와 출처에 내보낼 검사 기록이 없습니다.", 404, "NO_EXPORT_DATA") from None
                    raise ApiError("이력·CSV API가 없거나 아직 적용되지 않았습니다.", 404, "HISTORY_API_NOT_APPLIED") from None
                if error.code in (409, 413, 422):
                    raise ApiError("내보내기 범위가 크거나 조회 상태가 변경됐습니다. 날짜와 조건을 확인하고 다시 조회하세요.", error.code, "HISTORY_EXPORT_UNAVAILABLE") from None
            if error.code in (400, 404, 409) and code in self.ERROR_MESSAGES:
                raise ApiError(self.ERROR_MESSAGES[code], error.code, code) from None
            if path in ("/api/v1/quality/summary", "/api/v1/quality/alerts"):
                if error.code == 503 and code == "QUALITY_DISABLED":
                    raise ApiError("서버의 품질 감시 기능이 비활성화되어 있습니다. API 담당자에게 활성화 상태를 확인하세요.", 503, "QUALITY_DISABLED") from None
                if error.code == 404:
                    raise ApiError("품질 조회 API가 없거나 아직 적용되지 않았습니다. 서버 실행 버전을 확인하세요.", 404, "QUALITY_API_NOT_APPLIED") from None
                if error.code == 400:
                    raise ApiError("품질 조회 조건을 확인하세요.", 400, "INVALID_ALERT_FILTER") from None
                if error.code == 409:
                    raise ApiError("품질 조회 상태가 충돌했습니다. 다시 조회하고 담당자에게 확인하세요.", 409, "QUALITY_CONFLICT") from None
                if error.code == 503:
                    raise ApiError("품질 정보를 조회할 수 없습니다. 서버의 기능·DB 연결 상태를 확인하세요.", 503, "QUALITY_UNAVAILABLE") from None
            if error.code == 404 and code is None and path.startswith("/api/v1/work-orders/"):
                raise ApiError("접속한 API 버전에 작업 조회 기능이 없습니다. 작업 관리 API가 포함된 버전인지 확인해 주세요.", 501, "WORK_ORDER_API_PENDING") from None
            if error.code in (401, 403):
                raise ApiError("API 서버의 접근 권한을 확인해 주세요.", error.code, "API_ACCESS_DENIED") from None
            if error.code == 503:
                raise ApiError(self.ERROR_MESSAGES["DATABASE_UNAVAILABLE"], 503, "DATABASE_UNAVAILABLE") from None
            raise ApiError("API 응답 상태를 확인해 주세요.", 502, "API_BAD_RESPONSE") from None
        except (TimeoutError, socket.timeout):
            raise ApiError("API 서버 응답 시간이 초과됐습니다.", 504, "API_TIMEOUT") from None
        except URLError as error:
            if isinstance(error.reason, (TimeoutError, socket.timeout)):
                raise ApiError("API 서버 응답 시간이 초과됐습니다.", 504, "API_TIMEOUT") from None
            raise ApiError("API 서버에 연결할 수 없습니다. 서버 실행과 접속 주소를 확인해 주세요.", 503, "API_UNAVAILABLE") from None
        except (OSError, EOFError, TransportError):
            raise ApiError("API 응답을 받지 못했습니다.", 503, "API_UNAVAILABLE") from None

    def get_json(self, path):
        content, content_type = self._request(path, self.JSON_LIMIT, "application/json")
        return self._decode_json(content, content_type)

    def get_quality_alerts(self, status="active", limit=50):
        validate_alert_filter(status, limit)
        content, content_type = self._request("/api/v1/quality/alerts", self.JSON_LIMIT, "application/json",
                                            query={"status": status, "limit": limit})
        return self._decode_json(content, content_type)

    def get_history(self, query):
        from .history_contract import history_query, validate_history
        query = history_query(query)
        content, mime = self._request("/api/v1/passages", self.JSON_LIMIT, "application/json", query=query)
        return validate_history(self._decode_json(content, mime), query)

    def get_statistics(self, query):
        from .statistics_contract import statistics_query, validate_statistics
        query = statistics_query(query)
        content, mime = self._request("/api/v1/statistics/inspections", self.JSON_LIMIT, "application/json", query=query)
        return validate_statistics(self._decode_json(content, mime), query)

    def get_history_csv(self, query):
        from .history_contract import history_query
        query = history_query(query, export=True)
        content, mime = self._request("/api/v1/passages/export.csv", self.CSV_LIMIT, "text/csv", query=query)
        try:
            text = content.decode("utf-8-sig")
            if mime not in ("text/csv", "application/csv") or not text.strip() or text.lstrip().startswith(("<", "{")) or "\x00" in text:
                raise ValueError
            if 'from_date' in query:
                # Period exports keep the existing API's eleven columns; legacy downloads stay compatible.
                rows = csv.reader(StringIO(text, newline=''), strict=True)
                expected = ['회차번호', '작업번호', '제품UUID', '품종', '기록시각(KST)', '실행상태',
                            '표시판정', 'DB원문판정', '불량코드', '누락핀', '출처']
                if next(rows, None) != expected:
                    raise ValueError
                for count, row in enumerate(rows, 1):
                    if len(row) != len(expected) or count > 10000:
                        raise ValueError
            result = b"\xef\xbb\xbf" + text.encode("utf-8")
            if len(result) > self.CSV_LIMIT:
                raise ValueError
        except (UnicodeError, ValueError, csv.Error):
            bad_contract()
        # Use a local filename, never an upstream path or Content-Disposition.
        return result

    @staticmethod
    def _decode_json(content, content_type):
        try:
            if content_type != "application/json":
                raise ValueError
            value = json.loads(content)
            if not isinstance(value, dict):
                raise ValueError
            return value
        except (ValueError, UnicodeError):
            raise ApiError("API의 JSON 응답 형식을 확인해 주세요.", 502, "API_BAD_RESPONSE") from None

    def get_image(self, result_id):
        identifier(result_id)
        content, mime = self._request(f"/api/v1/mfc/images/{result_id}", self.IMAGE_LIMIT, "image/jpeg,image/png,image/bmp")
        signatures = {"image/jpeg": b"\xff\xd8\xff", "image/png": b"\x89PNG\r\n\x1a\n", "image/bmp": b"BM"}
        if mime not in signatures or not content.startswith(signatures[mime]):
            raise ApiError("지원하는 검사 이미지 응답이 아닙니다.", 502, "API_BAD_RESPONSE")
        return content, mime


def identifier(value):
    if type(value) is not int or not 1 <= value <= 2147483647:
        raise ApiError("회차·결과 번호는 1~2147483647의 정수여야 합니다.", 400, "INVALID_ID")
    return value


def bad_contract():
    raise ApiError("API 응답 형식이 현재 웹 계약과 다릅니다.", 502, "API_BAD_RESPONSE")


def validate_alert_filter(status, limit):
    if status not in ("active", "all", "OPEN", "ACKNOWLEDGED", "RESOLVED") or type(limit) is not int or not 1 <= limit <= 100:
        raise ApiError("알림 상태와 조회 한도(1~100)를 확인하세요.", 400, "INVALID_ALERT_FILTER")


def pin_number(value, position):
    identifier(value)
    if (position == "LEFT" and 1 <= value <= 8) or (position == "RIGHT" and 9 <= value <= 16):
        return value
    bad_contract()


def validate_work_order(value, expected_id=None):
    """The published C# WorkOrderResponse; never infers a physical device state."""
    try:
        wid = identifier(value["work_order_id"])
        if expected_id is not None and wid != expected_id:
            bad_contract()
        if value["status"] not in ("RUNNING", "COMPLETED", "CANCELLED"):
            bad_contract()
        if not isinstance(value["name"], str) or not 1 <= len(value["name"]) <= 100:
            bad_contract()
        recipe = value["recipe_version"]
        if recipe is not None and (not isinstance(recipe, str) or len(recipe) > 64):
            bad_contract()
        stamps = {}
        for key in ("started_at", "ended_at", "created_at"):
            stamp = value[key]
            if key == "ended_at" and stamp is None:
                stamps[key] = None
                continue
            if not isinstance(stamp, str):
                bad_contract()
            parsed = datetime.fromisoformat(stamp.replace("Z", "+00:00"))
            if parsed.tzinfo is None:
                bad_contract()
            stamps[key] = parsed
        if stamps["ended_at"] is not None and stamps["ended_at"] < stamps["started_at"]:
            bad_contract()
        return {key: value[key] for key in ("work_order_id", "name", "recipe_version", "status", "started_at", "ended_at", "created_at")}
    except (KeyError, TypeError, ValueError, ApiError):
        bad_contract()


def validate_bundle(passage, view, expected_id=None):
    """Preserve raw results and the API's MFC interpretation, including retests."""
    try:
        pid = identifier(passage["passage_id"])
        identifier(passage["work_order_id"])
        if expected_id is not None and pid != expected_id:
            bad_contract()
        if view["data_source"] != "DATABASE" or view["passage_id"] != pid:
            bad_contract()
        component = "CAMERA_MODULE" if passage["component_type"] == "RASPBERRY_PI_CAMERA_MODULE" else passage["component_type"]
        if not isinstance(component, str) or not component or view["component_type"] != component:
            bad_contract()
        if passage["final_judgment"] not in (None, "OK", "NG", "UNDECIDABLE"):
            bad_contract()
        if view["final_judgment"] not in (None, "PASS", "DEFECT", "HOLD") or view["execution_status"] not in ("PENDING", "COMPLETED", "FAULT"):
            bad_contract()
        results, cameras = passage["results"], view["cameras"]
        if not isinstance(results, list) or not isinstance(cameras, list) or len(cameras) != 3:
            bad_contract()
        if {c["camera_role"] for c in cameras} != {"TOP", "LEFT", "RIGHT"}:
            bad_contract()
        result_ids = set()
        for result in results:
            rid = identifier(result["result_id"])
            if rid in result_ids or result["position"] not in ("TOP", "LEFT", "RIGHT") or result["judgment"] not in ("OK", "NG", "UNDECIDABLE"):
                bad_contract()
            result_ids.add(rid)
            if not isinstance(result["inspection_item"], str) or not isinstance(result["defects"], list):
                bad_contract()
            if result.get("criteria_version") is not None and not isinstance(result["criteria_version"], str):
                bad_contract()
            for defect in result["defects"]:
                identifier(defect["defect_id"])
                if not isinstance(defect["defect_type"], str):
                    bad_contract()
                if defect["pin_number"] is not None:
                    pin_number(defect["pin_number"], result["position"])
        for camera in cameras:
            if camera["status"] not in ("PASS", "DEFECT", "HOLD", "PENDING", "NOT_REQUIRED", "ERROR"):
                bad_contract()
            if not isinstance(camera["missing_pin_numbers"], list) or not isinstance(camera["defect_codes"], list):
                bad_contract()
            for pin in camera["missing_pin_numbers"]:
                pin_number(pin, camera["camera_role"])
            if not all(isinstance(code, str) for code in camera["defect_codes"]):
                bad_contract()
            camera["image_proxy_url"] = None
            if camera["image_url"] is not None:
                match = re.fullmatch(r"/api/v1/mfc/images/([1-9][0-9]*)", camera["image_url"])
                if not match:
                    bad_contract()
                rid = identifier(int(match[1]))
                matching = [r for r in results if r["position"] == camera["camera_role"]]
                if len(matching) != 1 or matching[0]["result_id"] != rid:
                    bad_contract()
                camera["image_proxy_url"] = f"/api/images/{rid}"
        source = passage.get("source")
        if source is not None and (not isinstance(source, str) or not 1 <= len(source) <= 64):
            bad_contract()
        product_id = passage.get("product_inspection_id")
        if product_id is not None and (not isinstance(product_id, str) or not re.fullmatch(r"[0-9a-f]{32}", product_id)):
            bad_contract()
        return {"passage": passage, "display": view, "scope": "SINGLE_PASSAGE",
                "inspection_source_available": source is not None, "discharge_confirmation_available": False}
    except (KeyError, TypeError, ValueError, ApiError) as error:
        if isinstance(error, ApiError) and error.code == "API_BAD_RESPONSE":
            raise
        bad_contract()
