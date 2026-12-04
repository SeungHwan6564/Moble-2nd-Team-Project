"""화면 확인용 데이터. 실제 하드웨어 동작이나 AI 검출을 수행하지 않는다."""

from collections import Counter
from datetime import datetime, time, timedelta, timezone
import random
import math
import secrets

from sqlalchemy.exc import IntegrityError

from .catalog import COMPONENT_DEFECTS
from .extensions import db
from .models import (Alert, AlertAction, AlertRule, DefectDetail, EquipmentEvent,
                     InspectionResult, Passage, SortResult, WorkOrder, utcnow)
from .presentation import COMPONENT_LABELS, DEFECT_LABELS
from .services import fingerprint

DEMO_ID = "web-demo-v3"
KST = timezone(timedelta(hours=9))


def make_telemetry(scenario="normal"):
    labels = {"normal": "정상 동작", "temperature": "온도 상승", "humidity": "습도 상승", "motor": "메인 모터 정지", "sensor": "센서 응답 없음"}
    fault = scenario in ("motor", "sensor")
    key = "telemetry-demo-" + secrets.token_hex(12)
    return EquipmentEvent(request_id=key, payload_hash=fingerprint({"scenario": scenario, "key": key}),
        device="공정 모니터", event_type="TELEMETRY", level="ERROR" if fault else "INFO",
        message="[가상] " + labels[scenario], process_stage="공정 보류" if fault else "검사 대기",
        sensor_state={"simulated": True, "temperature_c": 42.8 if scenario == "temperature" else 26.4,
            "humidity_percent": 82.5 if scenario == "humidity" else 48.2, "entry_sensor": True,
            "inspection_sensor": None if scenario == "sensor" else False, "discharge_sensor": True, "fault_active": fault},
        motor_state={"main": {"state": "STOP" if scenario == "motor" else "RUN", "rpm": 0 if scenario == "motor" else 120,
            "current_a": 0.0 if scenario == "motor" else 0.42}, "auxiliary": {"state": "RUN", "rpm": 90, "current_a": 0.31}},
        servo_state={"b_angle": 90, "c_angle": 0}, error_code="SIM-" + scenario.upper() if fault else None,
        occurred_at=utcnow(), source="SIMULATOR")


def seed_dashboard_demo():
    existing = db.session.execute(db.select(WorkOrder.id).where(WorkOrder.request_id == DEMO_ID).with_for_update()).scalar_one_or_none()
    if existing:
        return {"created": False, "work_order_id": existing, "message": "가상 데이터가 이미 준비되어 있습니다."}
    generator = random.Random(82)
    now = utcnow()
    today = datetime.now(KST).date()
    order = WorkOrder(request_id=DEMO_ID, payload_hash=fingerprint({"seed": DEMO_ID}),
                      name="[가상] MCP3008·카메라 모듈 / 종류 분류·누락 검사", recipe_version="two-components-v3",
                      started_at=now - timedelta(days=6), created_at=now - timedelta(days=6))
    db.session.add(order)
    try:
        db.session.flush()  # UNIQUE로 동시 데모 생성 요청의 중복을 방지한다.
    except IntegrityError:
        db.session.rollback()
        existing = db.session.scalar(db.select(WorkOrder.id).where(WorkOrder.request_id == DEMO_ID))
        if existing:
            return {"created": False, "work_order_id": existing, "message": "가상 데이터가 이미 준비되어 있습니다."}
        raise
    component_codes = list(COMPONENT_DEFECTS)
    occurrence_counts = Counter()
    valid_counts = Counter()
    sequence = 0
    for days_ago in range(6, -1, -1):
        day = today - timedelta(days=days_ago)
        day_end = datetime.combine(day, time(18, 0), KST).astimezone(timezone.utc).replace(tzinfo=None)
        if days_ago == 0:
            day_end = min(day_end, now - timedelta(minutes=5))
        for slot in range(24):
            sequence += 1
            component = component_codes[slot % len(component_codes)]
            at = day_end - timedelta(minutes=(23 - slot) * (15 if days_ago else 1))
            # 최근 두 소자에서 변경된 누락 기준의 상세를 확인할 수 있게 한다.
            judgment = "UNDECIDABLE" if sequence % 19 == 0 else ("NG" if sequence % 7 == 0 else "OK")
            if days_ago == 0 and slot in (22, 23):
                judgment = "NG"
            passage = Passage(request_id=f"{DEMO_ID}-p-{sequence}", payload_hash=fingerprint({"sequence": sequence}),
                              work_order_id=order.id, component_type=component, created_at=at,
                              final_judgment=judgment, final_policy_version="simulation-only-v3",
                              finalization_source="SIMULATOR", finalized_at=at + timedelta(seconds=4))
            db.session.add(passage)
            db.session.flush()
            if judgment != "UNDECIDABLE":
                valid_counts[component] += 1
            available = list(COMPONENT_DEFECTS[component])
            defect_code = available[(sequence // 2) % len(available)] if judgment == "NG" else None
            for position in ("TOP", "LEFT", "RIGHT"):
                classification = position == "TOP"
                # 어느 측면에 어떤 불량이 보이는지는 가상 예시이며 실제 촬영 배치는 미정이다.
                defect_position = "LEFT" if (sequence // 2) % 2 else "RIGHT"
                has_defect = defect_code is not None and position == defect_position
                result_judgment = "OK" if classification else ("UNDECIDABLE" if judgment == "UNDECIDABLE" else ("NG" if has_defect else "OK"))
                inspection = InspectionResult(
                    request_id=f"{DEMO_ID}-i-{sequence}-{position}", payload_hash=fingerprint({"sequence": sequence, "position": position}),
                    passage_id=passage.id, position=position, inspection_item="COMPONENT_CLASSIFICATION" if classification else "MISSING_CHECK",
                    judgment=result_judgment, criteria_version="two-components-v3", source="SIMULATOR",
                    confidence=round(generator.uniform(0.89, 0.995), 4) if judgment != "UNDECIDABLE" else None,
                    inspected_at=at + timedelta(seconds=1), received_at=at + timedelta(seconds=2),
                    measurements={"simulated": True, "preview": "schematic", "planned_method": "YOLO" if classification else "OpenCV",
                                  "task": "COMPONENT_CLASSIFICATION" if classification else "DEFECT_DETECTION",
                                  **({"predicted_component": component} if classification else {})},
                )
                if has_defect:
                    is_pin = defect_code == "PIN_MISSING"
                    inspection.defects.append(DefectDetail(defect_type=defect_code,
                        pin_number=5 if is_pin else None, location="좌측" if position == "LEFT" else "우측",
                        measurements={"simulated": True}))
                    occurrence_counts[(component, defect_code)] += 1
                    if is_pin and sequence % 3 == 0:
                        inspection.defects.append(DefectDetail(defect_type="PIN_MISSING", pin_number=3,
                            location="좌측" if position == "LEFT" else "우측", measurements={"simulated": True}))
                        # 규칙 비율은 핀 여러 개가 아니라 불량 회차 수로 계산한다.
                db.session.add(inspection)
            # A~D 대응 관계는 미정이므로 정상 제품은 임의의 경로 대신 UNASSIGNED로 둔다.
            route = "REJECT" if judgment == "NG" else ("HOLD" if judgment == "UNDECIDABLE" else "UNASSIGNED")
            db.session.add(SortResult(request_id=f"{DEMO_ID}-s-{sequence}", payload_hash=fingerprint({"sequence": sequence}),
                passage_id=passage.id, target_route=route, actual_route=route if route != "UNASSIGNED" else None,
                discharge_confirmed=route != "UNASSIGNED", completed_at=at + timedelta(seconds=6), source="SIMULATOR"))
    # 진행 중인 회차는 완료 판정과 불량률 분모에 포함하지 않는다.
    for index, component in enumerate(component_codes):
        db.session.add(Passage(request_id=f"{DEMO_ID}-pending-{index}", payload_hash=fingerprint({"pending": index}),
            work_order_id=order.id, component_type=component, created_at=now - timedelta(seconds=index * 20)))
    event_samples = [
        ("메인 컨베이어", "SENSOR_DETECTED", "INFO", "검사 위치 도착 신호 수신", "검사 대기", None),
        ("상부 카메라", "CLASSIFICATION_COMPLETE", "INFO", "[가상] MCP3008·카메라 모듈 종류 분류 · YOLO 연동 예정", "소자 종류 분류", None),
        ("좌우 카메라", "INSPECTION_COMPLETE", "INFO", "[가상] 라벨·핀·렌즈 누락 검사 · OpenCV 연동 예정", "누락 불량 검사", None),
        ("보조 컨베이어", "DISCHARGE_CONFIRMED", "INFO", "불량 경로 배출 확인", "분류 완료", None),
        ("메인 컨베이어", "FAULT", "ERROR", "검사 위치 센서 응답 지연", "공정 보류", "SIM-SENSOR-01"),
        ("메인 컨베이어", "FAULT_CLEARED", "INFO", "가상 점검 후 센서 응답 복구", "공정 재개", None),
        ("좌우 카메라", "LOW_CONFIDENCE", "WARNING", "[가상] 측면 영상 확인 필요 · 판정불가 기록", "누락 불량 검사", "SIM-IMAGE-02"),
    ]
    for index in range(21):
        device, kind, level, message, stage, error_code = event_samples[index % len(event_samples)]
        db.session.add(EquipmentEvent(request_id=f"{DEMO_ID}-e-{index}", payload_hash=fingerprint({"event": index}),
            device=device, event_type=kind, level=level, message=message, process_stage=stage,
            error_code=error_code, source="SIMULATOR", occurred_at=now - timedelta(minutes=5 + (20 - index) * 11),
            sensor_state={"simulated": True, "detected": True}, motor_state={"simulated": True, "state": "STOP" if level == "ERROR" else "RUN"},
            servo_state={"simulated": True, "position": "WAIT"}))
    for index, ((component, defect), count) in enumerate(occurrence_counts.most_common(3)):
        denominator = valid_counts[component]
        rate = round(count / denominator * 100, 4)
        threshold = max(0.5, round(rate / 2, 1))
        rule = AlertRule(code=f"{DEMO_ID}-rule-{index}", request_id=f"{DEMO_ID}-rule-{index}", payload_hash=fingerprint({"rule": index}), name=f"[가상] {DEFECT_LABELS[defect]} 점검",
            component_type=component, defect_type=defect, window_minutes=10080, minimum_count=10,
            threshold_percent=threshold, undecidable_policy="exclude", enabled=True)
        db.session.add(rule)
        db.session.flush()
        alert = Alert(rule_id=rule.id, title=f"{COMPONENT_LABELS[component]} · {DEFECT_LABELS[defect]}",
            message="가상 데이터의 불량 유형별 발생률이 예시 임계치를 초과했습니다.",
            check_guide=COMPONENT_DEFECTS[component][defect] + " 점검 필요",
            defect_count=count, valid_count=denominator, defect_rate_percent=rate, threshold_percent=threshold,
            status="ACKNOWLEDGED" if index == 2 else "OPEN", severity="WARNING",
            window_start=now - timedelta(days=7), window_end=now, occurred_at=now - timedelta(minutes=15 + index * 35),
            source="SIMULATOR")
        alert.rule_snapshot = rule.to_dict()
        alert.active_rule_key = f"rule:{rule.id}"
        if index == 2:
            alert.acknowledged_at = now - timedelta(minutes=10)
        db.session.add(alert)
        db.session.flush()
        if index == 2:
            db.session.add(AlertAction(request_id=f"{DEMO_ID}-action-{index}", payload_hash=fingerprint({"action": index}),
                alert_id=alert.id, action_type="ACKNOWLEDGE", actor="시뮬레이터", note="가상 점검 알림을 확인했습니다.", created_at=now - timedelta(minutes=10)))
    for index in range(24):
        telemetry = make_telemetry()
        telemetry.occurred_at = now - timedelta(minutes=(23 - index) * 5)
        telemetry.sensor_state = dict(telemetry.sensor_state,
            temperature_c=round(26.4 + math.sin(index / 3) * 0.7, 1),
            humidity_percent=round(48.2 + math.cos(index / 4) * 2.3, 1))
        db.session.add(telemetry)
    db.session.commit()
    return {"created": True, "work_order_id": order.id, "passages_added": 168 + len(component_codes),
            "message": "7일간의 가상 검사·분류·설비·알림 데이터가 준비되었습니다."}
