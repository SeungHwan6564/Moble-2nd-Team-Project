"""Temporary localhost-only browser test. Uses test bytes, never DB or real API."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from werkzeug.serving import make_server
from app import create_app
from test_gateway import server, view
from test_image_integration import bmp


def main():
    fixture = server.__wrapped__()
    backend = next(fixture)
    display = view()
    for i, camera in enumerate(display["cameras"], 1):
        camera["image_url"] = f"/api/v1/mfc/images/{i}"
        backend.put(f"/api/v1/mfc/images/{i}", bmp((30*i, 60, 200-40*i)), mime="image/bmp")
    backend.put("/api/v1/mfc/inspections/1", display)
    application = create_app({"TESTING": True, "API_BASE_URL": f"http://127.0.0.1:{backend.server_port}",
                              "UI_PREVIEW_ENABLED": False, "SERVER_PORT": 5006})

    @application.after_request
    def identify_test(response):
        if response.mimetype == "text/html":
            response.set_data(response.get_data(as_text=True).replace("<body ",
                '<body data-image-transport-test="true" ', 1).replace('<main id="main">',
                '<main id="main"><p role="status" style="padding:14px;background:#fff5d9">'
                '사진 전송 시험 전용 · 실제 검출 사진 아님 · DB 저장 없음</p>', 1))
        return response

    gateway = make_server("127.0.0.1", 0, application, threaded=True)
    print(f"ISOLATED_IMAGE_TEST=http://127.0.0.1:{gateway.server_port}/inspections/1", flush=True)
    try:
        gateway.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        gateway.server_close()
        fixture.close()


if __name__ == "__main__":
    main()
