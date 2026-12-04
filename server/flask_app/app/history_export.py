"""CSV for opt-in UI examples only; never queries the API or a database."""
import csv
from datetime import date, datetime, timedelta, timezone
from io import StringIO
import re

KST = timezone(timedelta(hours=9))
LABELS = {"PASS": "정상", "DEFECT": "불량", "HOLD": "보류", "PENDING": "검사 대기",
          "FAULT": "설비·실행 오류", "ERROR": "실행 오류", "NOT_REQUIRED": "검사 대상 아님"}
COMPONENTS = {"MCP3008": "MCP3008", "CAMERA_MODULE": "Pi 카메라 모듈",
              "RASPBERRY_PI_CAMERA_MODULE": "Pi 카메라 모듈"}
DEFECTS = {"MCP_PIN_MISSING": "핀 누락", "MCP_LABEL_MISSING": "라벨 누락", "CAM_LENS_MISSING": "렌즈 누락"}
HEADERS = ["회차", "회차 생성 시각(한국시간)", "품종", "판정·상태", "불량 요약",
           "TOP", "LEFT", "RIGHT", "누락 핀", "DB 최종 판정", "출처"]


def parse_day(value):
    if not isinstance(value, str) or not re.fullmatch(r"[0-9]{4}-[0-9]{2}-[0-9]{2}", value):
        raise ValueError("Expected YYYY-MM-DD.")
    return date.fromisoformat(value)


def local_stamp(value):
    stamp = datetime.fromisoformat(value.replace("Z", "+00:00"))
    if stamp.tzinfo is None:
        raise ValueError("A timezone is required.")
    return stamp.astimezone(KST)


def safe_cell(value):
    text = "" if value is None else str(value)
    # Quoting CSV fields alone does not prevent Excel from interpreting formulas.
    if re.match(r"^[\s\ufeff]*[=+\-@]", text) or text.startswith(("\t", "\r", "\n")):
        text = "'" + text
    return text


def preview_day_csv(records, day):
    """Return BOM-prefixed CSV or None when the KST day contains no examples."""
    selected = []
    for record in records:
        if record.get("source") != "UI_PREVIEW" or record.get("persisted") is not False:
            raise ValueError("Only unpersisted UI examples are accepted.")
        if local_stamp(record["passage"]["created_at"]).date() == day:
            selected.append(record)
    if not selected:
        return None
    selected.sort(key=lambda r: (local_stamp(r["passage"]["created_at"]), r["passage"]["passage_id"]), reverse=True)
    output = StringIO(newline="")
    output.write("\ufeff")
    writer = csv.writer(output, lineterminator="\r\n", quoting=csv.QUOTE_ALL)
    writer.writerow(HEADERS)
    for record in selected:
        raw, view = record["passage"], record["display"]
        cameras = {camera["camera_role"]: camera for camera in view["cameras"]}
        state = "FAULT" if view["execution_status"] == "FAULT" else view["final_judgment"] or "PENDING"
        codes = sorted({code for camera in view["cameras"] for code in camera["defect_codes"]})
        summary = " · ".join(DEFECTS.get(code, code) for code in codes) if codes else (
            "불량 없음" if state == "PASS" else "실행 오류 · 품질 판정 미확정" if state == "FAULT"
            else "필수 검사 결과 대기" if state == "PENDING" else "품질 판정 보류")
        pins = " / ".join(role + ": " + ",".join(map(str, cameras[role]["missing_pin_numbers"]))
                          for role in ("TOP", "LEFT", "RIGHT")
                          if cameras.get(role, {}).get("missing_pin_numbers"))
        values = [raw["passage_id"], local_stamp(raw["created_at"]).strftime("%Y-%m-%d %H:%M:%S"),
                  COMPONENTS.get(view["component_type"], view["component_type"]), LABELS.get(state, state), summary]
        values += [LABELS.get(cameras[role]["status"], cameras[role]["status"]) if role in cameras else "정보 미제공"
                   for role in ("TOP", "LEFT", "RIGHT")]
        values += [pins, raw["final_judgment"], "UI_PREVIEW · 가상 자료 · DB 미저장"]
        writer.writerow([safe_cell(value) for value in values])
    return output.getvalue()
