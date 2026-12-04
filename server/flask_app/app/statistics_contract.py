"""Bounded statistics reads. ASP.NET owns product validity and aggregation."""
from datetime import date, datetime, timedelta, timezone
import math
import re

from .api_client import bad_contract
from .validation import ApiError

KINDS = {"MCP3008": ("MCP_LABEL_MISSING", "MCP_PIN_MISSING"),
         "CAMERA_MODULE": ("CAM_LENS_MISSING",), "UNKNOWN": ()}
COUNTS = {"inspected": "total_count", "normal": "pass_count", "defect": "defect_count",
          "hold": "hold_count", "pending": "pending_count"}


def invalid():
    raise ApiError("시작·종료 날짜와 품종·출처를 확인하세요.", 400, "INVALID_STATISTICS_FILTER")


def day(value):
    if not isinstance(value, str) or not re.fullmatch(r"[0-9]{4}-[0-9]{2}-[0-9]{2}", value):
        invalid()
    try:
        return date.fromisoformat(value)
    except ValueError:
        invalid()


def statistics_query(values):
    if set(values) - {"from_date", "to_date", "component_type", "source"}:
        invalid()
    query = dict(values)
    if ("from_date" in query) != ("to_date" in query):
        invalid()
    if "from_date" not in query:
        # Pin both dates once, including when a request crosses KST midnight.
        today = datetime.now(timezone(timedelta(hours=9))).date().isoformat()
        query.update(from_date=today, to_date=today)
    start, end = day(query["from_date"]), day(query["to_date"])
    if end < start:
        invalid()
    if (end - start).days >= 31:
        raise ApiError("시작일·종료일을 포함해 최대 31일까지 조회할 수 있습니다.", 400, "STATISTICS_RANGE_LIMIT")
    if "component_type" in query and query["component_type"] not in KINDS:
        invalid()
    query.setdefault("source", "VISION_PC")
    if query["source"] not in ("VISION_PC", "SIMULATOR", "all"):
        invalid()
    return query


def integer(value, maximum=10000):
    if type(value) is not int or not 0 <= value <= maximum:
        bad_contract()
    return value


def counts(value):
    result = {key: integer(value[field]) for key, field in COUNTS.items()}
    if result["inspected"] != sum(result[k] for k in ("normal", "defect", "hold", "pending")):
        bad_contract()
    return result


def components(value, wanted):
    if not isinstance(value, list) or len(value) != len(wanted):
        bad_contract()
    result = {}
    for item in value:
        kind = item["component_type"]
        if kind not in wanted or kind in result:
            bad_contract()
        c = counts(item["counts"])
        raw_types = item["defect_types"]
        if not isinstance(raw_types, list) or len(raw_types) != len(KINDS[kind]):
            bad_contract()
        types = {}
        for raw in raw_types:
            key = raw["defect_type"]
            if key not in KINDS[kind] or key in types:
                bad_contract()
            valid, defect, excluded = (integer(raw[k]) for k in ("valid_count", "defect_count", "excluded_count"))
            rate = raw["defect_rate_percent"]
            if defect > valid or valid + excluded != c["inspected"] or valid > c["normal"] + c["defect"]:
                bad_contract()
            if valid == 0:
                if rate is not None or raw["sample_status"] != "NO_VALID_DATA":
                    bad_contract()
            elif (type(rate) not in (int, float) or not math.isfinite(rate) or not 0 <= rate <= 100
                  or raw["sample_status"] != "AVAILABLE"):
                bad_contract()
            # Keep the server's rate, including its rounding. Do not recalculate it.
            types[key] = {"component": kind, "type": key, "valid": valid, "defect": defect,
                          "excluded": excluded, "rate": rate, "sampleStatus": raw["sample_status"]}
        result[kind] = {"counts": c, "types": types}
    return result


def sum_counts(rows, expected):
    if any(sum(row[key] for row in rows) != expected[key] for key in COUNTS):
        bad_contract()


def validate_statistics(value, query):
    """Validate a single consistent response and adapt names for the web view."""
    try:
        fixed = {"data_source": "DATABASE", "time_basis": "PASSAGE_CREATED_AT_UTC", "timezone": "Asia/Seoul",
                 "refresh_mode": "MANUAL", "validity_policy": "WHOLE_PRODUCT_VALID_REQUIRED"}
        if any(value[k] != expected for k, expected in fixed.items()):
            bad_contract()
        if type(value["maximum_days"]) is not int or value["maximum_days"] != 31:
            bad_contract()
        if type(value["maximum_products"]) is not int or value["maximum_products"] != 10000:
            bad_contract()
        if any(value[k] != query[k] for k in ("from_date", "to_date")):
            bad_contract()
        if value["source_filter"] != query["source"] or value["component_filter"] != query.get("component_type"):
            bad_contract()
        stamp = value["generated_at"]
        if not isinstance(stamp, str) or not re.search(r"(Z|\+00:00)$", stamp):
            bad_contract()
        parsed = datetime.fromisoformat(stamp.replace("Z", "+00:00"))
        if parsed.utcoffset() != timedelta(0):
            bad_contract()
        snapshot = integer(value["snapshot_max_passage_id"], maximum=2147483647)
        # 기존 2품종 응답과 보류가 추가된 3그룹 응답 모두 허용한다. 수량 합계 검증은 유지한다.
        wanted = [query["component_type"]] if "component_type" in query else ["MCP3008", "CAMERA_MODULE"]
        if "component_type" not in query and any(item.get("component_type") == "UNKNOWN" for item in value["components"]):
            wanted.append("UNKNOWN")
        total = counts(value["counts"])
        summary = components(value["components"], wanted)
        sum_counts([item["counts"] for item in summary.values()], total)
        daily = value["daily"]
        start, end = day(query["from_date"]), day(query["to_date"])
        if not isinstance(daily, list) or len(daily) != (end - start).days + 1:
            bad_contract()
        normalized, daily_counts, daily_components = [], [], []
        for index, item in enumerate(daily):
            expected_day = (start + timedelta(days=index)).isoformat()
            if item["date"] != expected_day:
                bad_contract()
            c, parts = counts(item["counts"]), components(item["components"], wanted)
            sum_counts([part["counts"] for part in parts.values()], c)
            daily_counts.append(c)
            daily_components.append(parts)
            for kind in wanted:
                part = parts[kind]
                normalized.append({"day": expected_day, "component": kind,
                                   **{k: part["counts"][k] for k in ("normal", "defect", "hold", "pending")},
                                   "rates": [{"type": key, "value": part["types"][key]["rate"],
                                              "valid": part["types"][key]["valid"],
                                              "defect": part["types"][key]["defect"]} for key in KINDS[kind]]})
        sum_counts(daily_counts, total)
        for kind in wanted:
            sum_counts([parts[kind]["counts"] for parts in daily_components], summary[kind]["counts"])
            for key in KINDS[kind]:
                for field in ("valid", "defect", "excluded"):
                    if sum(parts[kind]["types"][key][field] for parts in daily_components) != summary[kind]["types"][key][field]:
                        bad_contract()
        return {"range": {"from": query["from_date"], "to": query["to_date"],
                          "component": query.get("component_type", "all"), "source": query["source"]},
                "generatedAt": stamp, "totals": total,
                "devices": [{"component": kind, **summary[kind]["counts"]} for kind in wanted],
                "types": [summary[kind]["types"][key] for kind in wanted for key in KINDS[kind]],
                "daily": normalized, "snapshotMaxPassageId": snapshot,
                "validityPolicy": value["validity_policy"], "maximumProducts": value["maximum_products"]}
    except (KeyError, TypeError, ValueError, OverflowError, ApiError):
        bad_contract()
