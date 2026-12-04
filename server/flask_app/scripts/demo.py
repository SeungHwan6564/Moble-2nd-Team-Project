"""실행 중인 API에 가상 데이터를 보내는 Postman 대체 예제. 실제 HW 제어 없음."""

import argparse
from datetime import datetime, timezone
import json
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen
from uuid import uuid4


def call(base_url, path, data=None):
    request = Request(base_url.rstrip("/") + path,
                      data=json.dumps(data).encode("utf-8") if data is not None else None,
                      headers={"Content-Type": "application/json"})
    with urlopen(request, timeout=10) as response:
        return json.load(response)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--url", default="http://127.0.0.1:5000")
    args = parser.parse_args()
    prefix = "demo-" + uuid4().hex
    try:
        order = call(args.url, "/api/work-orders", {"request_id": prefix + "-order", "name": "가상 MCP3008 검사"})["data"]
        for judgment in ("OK", "NG", "UNDECIDABLE"):
            passage = call(args.url, "/api/passages", {"request_id": prefix + "-" + judgment,
                "work_order_id": order["id"], "component_type": "MCP3008"})["data"]
            inspection = {"request_id": prefix + "-inspection-" + judgment, "passage_id": passage["id"],
                "position": "LEFT", "inspection_item": "PIN_CHECK", "judgment": judgment,
                "criteria_version": "demo-v1", "source": "SIMULATOR",
                "inspected_at": datetime.now(timezone.utc).isoformat(), "defects": []}
            if judgment == "NG":
                inspection["defects"] = [{"defect_type": "PIN_MISSING", "pin_number": 3},
                                          {"defect_type": "PIN_MISSING", "pin_number": 5}]
            call(args.url, "/api/inspections", inspection)
            # 단순 가상 입력이다. 실물의 최종 판정 규칙을 구현한 것이 아니다.
            call(args.url, f"/api/passages/{passage['id']}/finalization", {
                "request_id": prefix + "-final-" + judgment, "final_judgment": judgment,
                "policy_version": "demo-manual-v1", "source": "SIMULATOR"})
        stats = call(args.url, f"/api/statistics?work_order_id={order['id']}&undecidable_policy=exclude")
        print(json.dumps(stats, ensure_ascii=False, indent=2))
        print("Demo completed: 3 passages, 1 OK, 1 NG, 1 UNDECIDABLE. Rate (exclude) = 50%.")
        return 0
    except HTTPError as error:
        print(error.read().decode("utf-8"))
        return 1
    except URLError:
        print("API connection failed. Run setup.cmd and start.cmd first.")
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
