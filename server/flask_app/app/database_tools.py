"""Explicit offline administrator/test factory; never used by run.py or WSGI."""
from flask import Flask, jsonify
from sqlalchemy.exc import IntegrityError, SQLAlchemyError
from werkzeug.exceptions import HTTPException

from .database_config import get_database_config
from .extensions import db
from .validation import ApiError


def create_database_tool_app(test_config=None):
    app = Flask(__name__)
    # 브라우저에서 주소 끝에 /를 붙여 입력해도 같은 API·웹 화면을 연다.
    app.url_map.strict_slashes = False
    app.json.ensure_ascii = False
    app.config.from_mapping(get_database_config())
    if test_config:
        app.config.update(test_config)
    db.init_app(app)
    from . import models  # noqa: F401 — 관리자/회귀 도구의 9테이블 메타데이터.
    if app.config.get("TESTING"):
        from .api import api
        app.register_blueprint(api)
        from .dashboard import web, dashboard_api
        from .management import management_api
        app.register_blueprint(web)
        app.register_blueprint(dashboard_api)
        app.register_blueprint(management_api)

    @app.errorhandler(ApiError)
    def validation_error(error):
        db.session.rollback()
        return jsonify(error={"code": error.code, "message": error.message}), error.status

    @app.errorhandler(IntegrityError)
    def integrity_error(error):
        db.session.rollback()
        return jsonify(error={"code": "DATA_CONFLICT", "message": "중복 식별자 또는 데이터 관계를 확인해 주세요."}), 409

    @app.errorhandler(SQLAlchemyError)
    def database_error(error):
        db.session.rollback()
        # 연결 문자열과 요청 데이터가 포함될 수 있는 원본 예외는 응답/로그에 노출하지 않는다.
        app.logger.error("Database operation failed: %s", type(error).__name__)
        return jsonify(error={"code": "DATABASE_UNAVAILABLE", "message": "DB 접속 설정 및 마이그레이션 적용 상태를 확인해 주세요."}), 503

    @app.errorhandler(HTTPException)
    def http_error(error):
        return jsonify(error={"code": error.name.upper().replace(" ", "_"), "message": error.description}), error.code

    @app.errorhandler(Exception)
    def unexpected_error(error):
        db.session.rollback()
        app.logger.error("Unexpected error: %s", type(error).__name__)
        return jsonify(error={"code": "INTERNAL_ERROR", "message": "서버 내부 오류가 발생했습니다."}), 500

    return app
