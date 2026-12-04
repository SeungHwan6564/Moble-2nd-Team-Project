"""Read-only Flask web; no database engine, credentials or write API loaded."""
from flask import Flask, jsonify
from werkzeug.exceptions import HTTPException
from .api_client import ApiClient
from .config import get_config
from .validation import ApiError


def create_app(test_config=None):
    app = Flask(__name__)
    app.url_map.strict_slashes = False
    app.json.ensure_ascii = False
    app.config.from_mapping(get_config())
    if test_config:
        app.config.update(test_config)
    app.extensions["inspection_api"] = ApiClient(app.config["API_BASE_URL"], app.config["API_TIMEOUT_SECONDS"], web_port=app.config["SERVER_PORT"])
    from .api_web import web
    app.register_blueprint(web)

    @app.errorhandler(ApiError)
    def api_error(error):
        return jsonify(error={"code": error.code, "message": error.message}), error.status

    @app.errorhandler(HTTPException)
    def http_error(error):
        messages = {404: "요청한 화면이나 주소가 없습니다.", 405: "현재 웹은 조회만 지원합니다. 저장은 API 담당 기능입니다."}
        response = jsonify(error={"code": error.name.upper().replace(" ", "_"), "message": messages.get(error.code, "요청을 처리하지 못했습니다.")})
        response.status_code = error.code
        if error.code == 405:
            response.headers["Allow"] = ", ".join(error.valid_methods or ["GET"])
        return response

    @app.errorhandler(Exception)
    def unexpected_error(error):
        app.logger.error("Web request failed: %s", type(error).__name__)
        return jsonify(error={"code": "INTERNAL_ERROR", "message": "화면 요청을 처리하지 못했습니다."}), 500

    @app.after_request
    def no_cached_results(response):
        response.headers["Cache-Control"] = "no-store"
        response.headers["X-Content-Type-Options"] = "nosniff"
        return response

    return app
