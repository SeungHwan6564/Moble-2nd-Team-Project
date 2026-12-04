"""Validate read-only quality responses. Never evaluates rules or changes alert states."""
from datetime import datetime, timedelta
import math
import re

from .api_client import bad_contract, identifier
from .validation import ApiError

PAIRS = {"MCP_LABEL_MISSING": {"MCP3008"}, "MCP_PIN_MISSING": {"MCP3008"},
         "CAM_LENS_MISSING": {"CAMERA_MODULE", "RASPBERRY_PI_CAMERA_MODULE"}}


def stamp(value, nullable=False):
    if nullable and value is None:
        return None
    if not isinstance(value, str) or not re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d{1,7})?(?:Z|\+00:00)", value):
        bad_contract()
    parsed = datetime.fromisoformat(value.replace("Z", "+00:00"))
    if parsed.utcoffset() != timedelta(0):
        bad_contract()
    return value


def count(value, minimum=0):
    if type(value) is not int or value < minimum:
        bad_contract()
    return value


def percent(value, nullable=False):
    if nullable and value is None:
        return None
    if type(value) not in (int, float) or not math.isfinite(value) or not 0 <= value <= 100:
        bad_contract()
    return value


def string(value, nullable=False):
    if nullable and value is None:
        return None
    if not isinstance(value, str):
        bad_contract()
    return value


def window(value):
    if value["kind"] != "TIME" or value["time_basis"] != "PASSAGE_CREATED_AT_UTC":
        bad_contract()
    result = {"kind": "TIME", "time_basis": "PASSAGE_CREATED_AT_UTC", "minutes": count(value["minutes"], 1),
              "start": stamp(value["start"]), "end": stamp(value["end"])}
    if datetime.fromisoformat(result["start"].replace("Z", "+00:00")) >= datetime.fromisoformat(result["end"].replace("Z", "+00:00")):
        bad_contract()
    return result


def identity(value):
    if value["defect_type"] not in PAIRS or value["component_type"] not in PAIRS[value["defect_type"]]:
        bad_contract()
    return {"component_type": value["component_type"], "defect_type": value["defect_type"]}


def totals(value):
    valid, defect = count(value["valid_count"]), count(value["defect_count"])
    if defect > valid:
        bad_contract()
    return {"valid_count": valid, "defect_count": defect}


def header(value):
    if value["data_source"] != "DATABASE" or not isinstance(value["items"], list):
        bad_contract()
    return {"data_source": "DATABASE", "generated_at": stamp(value["generated_at"])}


def validate_summary(value):
    try:
        result = header(value)
        if value["policy_status"] != "TEMPORARY" or len(value["items"]) != 3:
            bad_contract()
        rows = []
        for item in value["items"]:
            row = identity(item) | totals(item)
            row.update(process_code=string(item["process_code"], True), process_name=string(item["process_name"], True),
                       excluded_count=count(item["excluded_count"]), minimum_count=count(item["minimum_count"], 1),
                       warning_percent=percent(item["warning_percent"]), inspection_request_percent=percent(item["inspection_request_percent"]),
                       defect_rate_percent=percent(item["defect_rate_percent"], True), window=window(item["window"]))
            if row["warning_percent"] >= row["inspection_request_percent"]:
                bad_contract()
            state, severity = item["sample_status"], item["severity"]
            if state == "COLLECTING":
                if row["valid_count"] >= row["minimum_count"] or severity is not None or row["defect_rate_percent"] is not None:
                    bad_contract()
            elif state == "READY":
                if row["valid_count"] < row["minimum_count"] or severity not in ("NORMAL", "WARNING", "INSPECTION_REQUEST") or row["defect_rate_percent"] is None:
                    bad_contract()
            else:
                bad_contract()
            pid = item["last_valid_passage_id"]
            row.update(sample_status=state, severity=severity, last_valid_passage_id=None if pid is None else identifier(pid))
            rows.append(row)
        if {row["defect_type"] for row in rows} != set(PAIRS):
            bad_contract()
        return result | {"policy_status": "TEMPORARY", "items": rows}
    except (KeyError, TypeError, ValueError, OverflowError, ApiError):
        bad_contract()


def validate_alerts(value, status="active", limit=50):
    try:
        result = header(value)
        if len(value["items"]) > limit:
            bad_contract()
        rows, ids = [], set()
        for item in value["items"]:
            aid = identifier(item["alert_id"])
            if aid in ids or item["policy_status"] != "TEMPORARY":
                bad_contract()
            ids.add(aid)
            state = item["status"]
            if state not in ("OPEN", "ACKNOWLEDGED", "RESOLVED") or item["severity"] not in ("WARNING", "INSPECTION_REQUEST"):
                bad_contract()
            if (status == "active" and state == "RESOLVED") or (status not in ("active", "all") and state != status):
                bad_contract()
            row = identity(item) | totals(item)
            row.update(alert_id=aid, status=state, severity=item["severity"], policy_status="TEMPORARY",
                       process_name=string(item["process_name"], True), window=window(item["window"]),
                       defect_rate_percent=percent(item["defect_rate_percent"]), threshold_percent=percent(item["threshold_percent"]))
            for key in ("title", "message", "check_guide"):
                row[key] = string(item[key])
            row["occurred_at"] = stamp(item["occurred_at"])
            for key in ("acknowledged_at", "resolved_at"):
                row[key] = stamp(item[key], True)
            rows.append(row)
        return result | {"items": rows, "filter": {"status": status, "limit": limit}, "total_count_available": False}
    except (KeyError, TypeError, ValueError, OverflowError, ApiError):
        bad_contract()
