"""Read-only end-to-end image probe against Flask. No uploads, DB or fixtures."""
import argparse
import json
import re
from urllib.error import HTTPError, URLError
from urllib.parse import urlsplit
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def check(web_url, passage_id=None, expected_source="VISION_PC", timeout=12):
    parts = urlsplit(web_url)
    if (parts.scheme not in ("http", "https") or not parts.hostname or parts.username or parts.password
            or parts.path not in ("", "/") or parts.query or parts.fragment):
        raise ValueError("Flask 웹의 주소·포트만 입력하세요.")
    if passage_id is not None and (type(passage_id) is not int or not 1 <= passage_id <= 2147483647):
        raise ValueError("회차 번호는 양의 정수여야 합니다.")
    opener = build_opener(ProxyHandler({}), NoRedirect())
    origin = web_url.rstrip("/")

    def read(path, limit, accept):
        with opener.open(Request(origin + path, headers={"Accept": accept}, method="GET"), timeout=timeout) as response:
            body = response.read(limit + 1)
            if response.status != 200 or len(body) > limit:
                raise ValueError("응답 상태·용량을 확인하세요.")
            return body, response.headers.get_content_type()

    raw, mime = read("/api/dashboard/passages/" + (str(passage_id) if passage_id else "latest"), 2 * 1024 * 1024, "application/json")
    if mime != "application/json":
        raise ValueError("검사 상세 응답이 JSON이 아닙니다.")
    data = json.loads(raw)["data"]
    pid = data["passage"]["passage_id"]
    if passage_id is not None and pid != passage_id:
        raise ValueError("요청 회차와 응답 회차가 다릅니다.")
    results = []
    source = data["passage"].get("source")
    passed = source == expected_source
    for camera in data["display"]["cameras"]:
        row = {"camera": camera["camera_role"], "judgment": camera["status"]}
        path = camera.get("image_proxy_url")
        if camera["status"] == "NOT_REQUIRED":
            row["image"] = "NOT_REQUIRED"
        elif path is None:
            row["image"] = "NOT_REGISTERED"
            passed = False
        elif not re.fullmatch(r"/api/images/[1-9][0-9]*", path):
            raise ValueError("허용된 사진 주소가 아닙니다.")
        else:
            try:
                content, kind = read(path, 10 * 1024 * 1024, "image/jpeg,image/png,image/bmp")
                signature = {"image/jpeg": b"\xff\xd8\xff", "image/png": b"\x89PNG\r\n\x1a\n", "image/bmp": b"BM"}.get(kind)
                if not signature or not content.startswith(signature):
                    raise ValueError("사진 형식이 잘못되었습니다.")
                row.update(image="RECEIVED", mime=kind, bytes=len(content))
            except HTTPError as error:
                row.update(image="HTTP_ERROR", status=error.code)
                passed = False
            except (URLError, OSError, ValueError):
                row.update(image="READ_FAILED")
                passed = False
        results.append(row)
    return {"passed": passed, "passage_id": pid, "source": source, "expected_source": expected_source,
            "cameras": results, "scope": "READ_ONLY_IMAGE_TRANSPORT", "browser_decode_verified": False}


def main():
    parser = argparse.ArgumentParser(description="Flask를 통해 실제 회차의 사진 전송을 조회만으로 검사합니다.")
    parser.add_argument("--web-url", default="http://127.0.0.1:5004")
    parser.add_argument("--passage-id", type=int)
    parser.add_argument("--expected-source", choices=("VISION_PC", "SIMULATOR"), default="VISION_PC")
    args = parser.parse_args()
    try:
        report = check(args.web_url, args.passage_id, args.expected_source)
    except (HTTPError, URLError, OSError, KeyError, TypeError, ValueError):
        print("검사 상세 조회 실패: Flask·API 연결과 회차 번호를 확인하세요. 저장 작업은 실행하지 않았습니다.")
        return 1
    print(json.dumps(report, ensure_ascii=False, indent=2))
    print("사진 전송 확인 완료. 실제 사진·불량 위치 일치는 브라우저에서 확인하세요." if report["passed"] else
          "사진 통합 확인 미완료: 출처·카메라별 사진 등록/제공 결과를 확인하세요. 검사 판정을 변경하지 않았습니다.")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
