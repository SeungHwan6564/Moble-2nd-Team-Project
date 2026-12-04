import hashlib
import json
from datetime import datetime

from sqlalchemy.exc import IntegrityError

from .extensions import db
from .models import iso
from .validation import ApiError


def fingerprint(data):
    def convert(value):
        if isinstance(value, datetime):
            return iso(value)
        raise TypeError(type(value).__name__)
    normalized = json.dumps(data, ensure_ascii=False, sort_keys=True, separators=(",", ":"), allow_nan=False, default=convert)
    return hashlib.sha256(normalized.encode("utf-8")).hexdigest()


def get_record(model, record_id):
    record = db.session.get(model, record_id)
    if record is None:
        raise ApiError("해당 기록을 찾을 수 없습니다.", 404, "NOT_FOUND")
    return record


def same_request(record, payload_hash):
    if record.payload_hash != payload_hash:
        raise ApiError("동일 request_id에 다른 내용이 전달되었습니다.", 409, "REQUEST_ID_CONFLICT")
    return record


def save_once(model, data, build):
    """재전송은 기존 결과를 반환하고, 실제 재검사는 새 request_id로 기록한다."""
    payload_hash = fingerprint(data)
    statement = db.select(model).where(model.request_id == data["request_id"])
    existing = db.session.execute(statement).scalar_one_or_none()
    if existing:
        return same_request(existing, payload_hash), False
    record = build()
    record.payload_hash = payload_hash
    db.session.add(record)
    try:
        db.session.commit()
        return record, True
    except IntegrityError:
        db.session.rollback()
        # 동시에 도착한 동일 요청도 DB의 UNIQUE 제약조건으로 한 번만 저장한다.
        existing = db.session.execute(statement).scalar_one_or_none()
        if existing:
            return same_request(existing, payload_hash), False
        raise


def statistics_row(component_type, counts, policy):
    ok = counts.get("OK", 0)
    ng = counts.get("NG", 0)
    undecidable = counts.get("UNDECIDABLE", 0)
    pending = counts.get(None, 0)
    denominator = None if policy is None else ok + ng + (undecidable if policy == "include" else 0)
    return {
        "component_type": component_type,
        "total_count": ok + ng + undecidable + pending,
        "in_progress_count": pending,
        "finalized_count": ok + ng + undecidable,
        "ok_count": ok, "ng_count": ng, "undecidable_count": undecidable,
        "denominator": denominator,
        "defect_rate_percent": round(ng / denominator * 100, 4) if denominator else None,
    }
