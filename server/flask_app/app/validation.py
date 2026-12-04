import math
import re
from datetime import datetime, timezone

from flask import request


class ApiError(Exception):
    def __init__(self, message, status=400, code="VALIDATION_ERROR"):
        self.message, self.status, self.code = message, status, code


def fields(body, required, optional=()):
    if not isinstance(body, dict):
        raise ApiError("JSON 객체를 전달해야 합니다.")
    missing = set(required) - body.keys()
    unknown = body.keys() - set(required) - set(optional)
    if missing:
        raise ApiError("필수 필드 누락: " + ", ".join(sorted(missing)))
    if unknown:
        raise ApiError("알 수 없는 필드: " + ", ".join(sorted(unknown)))


def json_body(required, optional=()):
    if not request.is_json:
        raise ApiError("Content-Type을 application/json으로 지정해 주세요.", 415, "UNSUPPORTED_MEDIA_TYPE")
    body = request.get_json()
    fields(body, required, optional)
    return body


def text(value, name, maximum=64, optional=False):
    if value is None and optional:
        return None
    if not isinstance(value, str) or not value.strip() or len(value.strip()) > maximum:
        raise ApiError(f"{name}: 1~{maximum}자의 문자열이어야 합니다.")
    return value.strip()


def request_id(value):
    value = text(value, "request_id")
    if not re.fullmatch(r"[A-Za-z0-9_.:-]+", value):
        raise ApiError("request_id: 영문, 숫자, _, ., :, - 만 사용할 수 있습니다.")
    return value


def integer(value, name, maximum=2_147_483_647):
    if type(value) is not int or not 1 <= value <= maximum:
        raise ApiError(f"{name}: 1~{maximum}의 정수여야 합니다.")
    return value


def choice(value, name, choices):
    if not isinstance(value, str) or value not in choices:
        raise ApiError(f"{name}: {', '.join(choices)} 중 하나여야 합니다.")
    return value


def timestamp(value, name, optional=False):
    if value is None and optional:
        return None
    if not isinstance(value, str):
        raise ApiError(f"{name}: 시간대가 포함된 ISO 8601 문자열이어야 합니다.")
    try:
        parsed = datetime.fromisoformat(value.replace("Z", "+00:00"))
        if parsed.tzinfo is None:
            raise ValueError
        parsed = parsed.astimezone(timezone.utc).replace(tzinfo=None)
        if parsed.year < 1000:
            raise ValueError
        return parsed
    except (ValueError, OverflowError):
        raise ApiError(f"{name}: 2026-10-16T10:00:00+09:00처럼 시간대를 포함해야 합니다.") from None


def confidence(value):
    if value is None:
        return None
    if type(value) not in (int, float) or not math.isfinite(value) or not 0 <= value <= 1:
        raise ApiError("confidence: 0~1의 유한한 숫자여야 합니다.")
    return float(value)


def measurements(value):
    if value is None:
        return None
    if not isinstance(value, dict):
        raise ApiError("measurements: JSON 객체여야 합니다.")

    def check(item, depth=0):
        if depth > 10:
            raise ApiError("measurements: 중첩은 10단계 이하여야 합니다.")
        if isinstance(item, float) and not math.isfinite(item):
            raise ApiError("measurements: NaN과 Infinity를 사용할 수 없습니다.")
        if type(item) is int and not -(2 ** 63) <= item < 2 ** 63:
            raise ApiError("measurements: 정수는 signed BIGINT 범위여야 합니다.")
        if isinstance(item, dict):
            for nested in item.values():
                check(nested, depth + 1)
        elif isinstance(item, list):
            for nested in item:
                check(nested, depth + 1)
    check(value)
    return value


def query_integer(name, default=None, maximum=2_147_483_647):
    value = request.args.get(name)
    if value is None:
        return default
    if len(value) > len(str(maximum)) or not value.isascii() or not value.isdecimal():
        raise ApiError(f"{name}: 양의 정수여야 합니다.")
    return integer(int(value), name, maximum)


def pagination():
    return query_integer("page", 1, 1_000_000), query_integer("per_page", 20, 100)


def time_filter(statement, column):
    start = timestamp(request.args.get("from"), "from", optional=True)
    end = timestamp(request.args.get("to"), "to", optional=True)
    if start and end and start >= end:
        raise ApiError("from은 to보다 이전이어야 합니다.")
    if start:
        statement = statement.where(column >= start)
    if end:
        statement = statement.where(column < end)
    return statement
