"""Allowlisted history reads; the API owns filtering, paging and CSV generation."""
from datetime import date, datetime, timezone, timedelta
import re

from .api_client import bad_contract, identifier
from .quality_contract import stamp
from .validation import ApiError

CSV_MAX_DAYS = 31


def invalid():
    raise ApiError("날짜·품종·판정·출처·페이지 조회 조건을 확인하세요.", 400, "INVALID_HISTORY_QUERY")


def day(value):
    try:
        if not isinstance(value, str) or not re.fullmatch(r"\d{4}-\d{2}-\d{2}", value):
            invalid()
        date.fromisoformat(value)
        return value
    except ValueError:
        invalid()


def number(value, maximum=2147483647, minimum=1):
    raw = str(value)
    if not raw.isascii() or not raw.isdecimal() or len(raw) > 10 or not minimum <= int(raw) <= maximum:
        invalid()
    return int(raw)


def history_query(values, export=False):
    allowed = {"date", "source", "from_date", "to_date", "component_type", "final_judgment",
               "execution_status", "passage_id", "snapshot_max_passage_id"} if export else {
        "from_date", "to_date", "component_type", "final_judgment", "execution_status",
        "passage_id", "source", "page", "page_size", "snapshot_max_passage_id"}
    if set(values) - allowed:
        invalid()
    query = dict(values)
    query.setdefault("source", "VISION_PC")
    if query["source"] not in ("VISION_PC", "SIMULATOR", "all"):
        invalid()
    if export and "date" in query:
        if set(query) - {"date", "source"}:
            invalid()
        query["date"] = day(query["date"])
        return query
    if export and not {"from_date", "to_date", "snapshot_max_passage_id"} <= query.keys():
        invalid()
    if ("from_date" in query) != ("to_date" in query):
        invalid()
    if "from_date" in query:
        if day(query["from_date"]) > day(query["to_date"]):
            invalid()
        if export:
            start, end = (date.fromisoformat(query[key]) for key in ("from_date", "to_date"))
            if start < date(1000, 1, 2) or end > date(9998, 12, 31):
                invalid()
            if (end - start).days + 1 > CSV_MAX_DAYS:
                raise ApiError("시작일과 종료일을 포함해 최대 31일까지 내보낼 수 있습니다.", 400, "CSV_RANGE_LIMIT")
    for key, options in {
        "component_type": ("MCP3008", "CAMERA_MODULE", "UNKNOWN"),
        "final_judgment": ("PASS", "DEFECT", "HOLD"),
        "execution_status": ("COMPLETED", "PENDING"),
    }.items():
        if key in query and query[key] not in options:
            invalid()
    for key in ("page", "page_size", "passage_id", "snapshot_max_passage_id"):
        if key in query:
            query[key] = number(query[key], maximum=100 if key == "page_size" else 2147483647,
                                minimum=0 if key == "snapshot_max_passage_id" else 1)
    if not export:
        query.setdefault("page", 1)
        query.setdefault("page_size", 10)
    return query


def validate_history(value, query):
    try:
        if value["data_source"] != "DATABASE" or value["time_basis"] != "PASSAGE_CREATED_AT_UTC" or value["timezone"] != "Asia/Seoul":
            bad_contract()
        stamp(value["generated_at"])
        if day(value["from_date"]) > day(value["to_date"]):
            bad_contract()
        if "from_date" in query and any(value[k] != query[k] for k in ("from_date", "to_date")):
            bad_contract()
        if value["source_filter"] != query["source"]:
            bad_contract()
        for key in ("page", "page_size", "total_count", "snapshot_max_passage_id"):
            if type(value[key]) is not int or value[key] < (1 if key in ("page", "page_size") else 0):
                bad_contract()
        if value["page"] != query["page"] or value["page_size"] != query["page_size"]:
            bad_contract()
        if "snapshot_max_passage_id" in query and value["snapshot_max_passage_id"] != query["snapshot_max_passage_id"]:
            bad_contract()
        items = value["items"]
        offset = (value["page"] - 1) * value["page_size"]
        if not isinstance(items, list) or len(items) != min(value["page_size"], max(0, value["total_count"] - offset)):
            bad_contract()
        if type(value["has_next"]) is not bool or value["has_next"] != (offset + len(items) < value["total_count"]):
            bad_contract()
        previous = value["snapshot_max_passage_id"] + 1
        for item in items:
            pid = identifier(item["passage_id"])
            identifier(item["work_order_id"])
            if pid >= previous or pid > value["snapshot_max_passage_id"] or item["inspection_id"] != f"passage:{pid}":
                bad_contract()
            previous = pid
            uuid = item["product_inspection_id"]
            if uuid is not None and (not isinstance(uuid, str) or not re.fullmatch(r"[0-9a-f]{32}", uuid)):
                bad_contract()
            if not isinstance(item["source"], str) or not item["source"] or len(item["source"]) > 64:
                bad_contract()
            if query["source"] != "all" and item["source"] != query["source"]:
                bad_contract()
            if item["component_type"] not in ("MCP3008", "CAMERA_MODULE", "UNKNOWN") or item["execution_status"] not in ("COMPLETED", "PENDING", "FAULT"):
                bad_contract()
            if item["final_judgment"] not in (None, "PASS", "DEFECT", "HOLD") or item["raw_final_judgment"] not in (None, "OK", "NG", "UNDECIDABLE"):
                bad_contract()
            if item["execution_status"] == "COMPLETED" and item["final_judgment"] is None:
                bad_contract()
            stamp(item["created_at"])
            # Filtering and judgment calculation stay on the server. Verify echoed filters only.
            for key in ("component_type", "final_judgment", "execution_status", "passage_id"):
                if key in query and item[key] != query[key]:
                    bad_contract()
            kst_day = datetime.fromisoformat(item["created_at"].replace("Z", "+00:00"))
            if not value["from_date"] <= kst_day.astimezone(timezone(timedelta(hours=9))).date().isoformat() <= value["to_date"]:
                bad_contract()
            pins, codes = item["missing_pin_numbers"], item["defect_codes"]
            if not isinstance(pins, list) or any(type(p) is not int or not 1 <= p <= 16 for p in pins) or pins != sorted(set(pins)):
                bad_contract()
            if not isinstance(codes, list) or any(c not in ("MCP_LABEL_MISSING", "MCP_PIN_MISSING", "CAM_LENS_MISSING") for c in codes) or len(codes) != len(set(codes)):
                bad_contract()
            images = item["images"]
            if not isinstance(images, list) or len(images) != 3 or {i["camera_role"] for i in images} != {"TOP", "LEFT", "RIGHT"}:
                bad_contract()
            for image in images:
                url = image["image_url"]
                if url is not None:
                    if not isinstance(url, str) or not re.fullmatch(r"/api/v1/mfc/images/[1-9][0-9]{0,9}", url):
                        bad_contract()
                    identifier(int(url.rsplit("/", 1)[1]))
        return value
    except (KeyError, TypeError, ValueError, ApiError):
        bad_contract()
