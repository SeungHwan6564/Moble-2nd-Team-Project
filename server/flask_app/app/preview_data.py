"""Small deterministic UI examples. Never imported by production read endpoints or saved."""
from datetime import datetime, timedelta, timezone


def records():
    items = []
    scenarios = ["mcp_ok", "pins", "camera_ok", "lens", "hold", "pending", "label", "both_pins", "fault", "mcp_ok", "camera_ok", "pins"]
    for index, scenario in enumerate(scenarios, 1):
        pid = 9000 + index  # UI identifiers, unrelated to real Pi passage 1.
        module = scenario in {"camera_ok", "lens"}
        raw_type = "RASPBERRY_PI_CAMERA_MODULE" if module else "MCP3008"
        state = "FAULT" if scenario == "fault" else "PENDING" if scenario == "pending" else "COMPLETED"
        verdict = None if state != "COMPLETED" else "HOLD" if scenario == "hold" else "DEFECT" if scenario in {"pins", "lens", "label", "both_pins"} else "PASS"
        raw_verdict = {"PASS": "OK", "DEFECT": "NG", "HOLD": "UNDECIDABLE", None: None}[verdict]
        stamp = (datetime(2026, 10, 18, 23, 50, tzinfo=timezone.utc) + timedelta(hours=index * 3)).isoformat()
        cameras, results = [], []
        for offset, role in enumerate(("TOP", "LEFT", "RIGHT"), 1):
            status, defects, pins, reason = "PASS", [], [], None
            if module and role != "TOP":
                status = "NOT_REQUIRED"
                reason = "카메라 모듈은 측면 핀 검사 대상이 아닙니다."
            elif scenario == "pending" and role == "RIGHT":
                status, reason = "PENDING", "우측 검사 결과 대기 예시"
            elif scenario == "fault" and role == "TOP":
                status, reason = "ERROR", "촬영 실패 예시 · 품질 불량과 구분"
            elif scenario == "fault":
                status, reason = "PENDING", "선행 검사 오류로 결과 미수신 예시"
            elif scenario == "hold" and role == "TOP":
                status, reason = "HOLD", "상부 품질 판정 보류 예시"
            elif scenario in {"pins", "both_pins"} and (role == "LEFT" or scenario == "both_pins" and role == "RIGHT"):
                status, pins = "DEFECT", [3, 6] if role == "LEFT" else [11]
                defects = [("PIN_MISSING", "MCP_PIN_MISSING", pin) for pin in pins]
            elif scenario in {"label", "lens"} and role == "TOP":
                status = "DEFECT"
                defects = [("LABEL_MISSING", "MCP_LABEL_MISSING", None)] if scenario == "label" else [("LENS_MISSING", "CAM_LENS_MISSING", None)]
            rid = pid * 10 + offset
            cameras.append({"camera_role": role, "status": status, "missing_pin_numbers": pins,
                            "defect_codes": sorted({d[1] for d in defects}), "image_url": None,
                            "image_proxy_url": None, "inspected_at": stamp if status not in {"NOT_REQUIRED", "PENDING", "ERROR"} else None, "reason": reason})
            if status in {"PASS", "DEFECT", "HOLD"}:
                results.append({"result_id": rid, "position": role,
                                "inspection_item": "COMPONENT_CLASSIFICATION" if role == "TOP" else "MISSING_CHECK",
                                "judgment": {"PASS": "OK", "DEFECT": "NG", "HOLD": "UNDECIDABLE"}[status],
                                "criteria_version": "ui-example-only", "image_path": None, "inspected_at": stamp,
                                "defects": [{"defect_id": rid * 10 + n, "defect_type": d[0], "location": role, "pin_number": d[2]} for n, d in enumerate(defects, 1)]})
        items.append({"source": "UI_PREVIEW", "persisted": False,
                      "passage": {"passage_id": pid, "work_order_id": 900, "component_type": raw_type,
                                  "final_judgment": raw_verdict, "created_at": stamp, "results": results},
                      "display": {"data_source": "UI_PREVIEW", "inspection_id": f"preview:{pid}", "passage_id": pid,
                                  "component_type": "CAMERA_MODULE" if module else "MCP3008", "execution_status": state,
                                  "final_judgment": verdict, "cameras": cameras}})
    return list(reversed(items))
