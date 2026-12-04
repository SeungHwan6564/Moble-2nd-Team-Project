import os
from pathlib import Path
import sqlite3

import pytest
from sqlalchemy import event
from sqlalchemy.engine import Engine, make_url

from app.database_tools import create_database_tool_app
from app.extensions import db
from app.schema import initialize_schema


@event.listens_for(Engine, "connect")
def sqlite_foreign_keys(connection, _):
    if isinstance(connection, sqlite3.Connection):
        connection.execute("PRAGMA foreign_keys=ON")


@pytest.fixture(scope="session")
def app(tmp_path_factory):
    test_url = os.getenv("MYSQL_TEST_URL")
    if test_url:
        url = make_url(test_url)
        # 기존 DB 삭제 방지: 자동 테스트는 명시된 임시 DB에서만 실행한다.
        if url.host not in ("127.0.0.1", "localhost") or url.port != 3307 or not (url.database or "").startswith("inspection_test_"):
            raise RuntimeError("MYSQL_TEST_URL must use localhost:3307/inspection_test_*; no existing DB is cleared.")
    else:
        test_url = "sqlite:///" + (tmp_path_factory.mktemp("db") / "test.sqlite").as_posix()
    application = create_database_tool_app({"TESTING": True, "SQLALCHEMY_DATABASE_URI": test_url,
        "MONITOR_SETTINGS_PATH": str(tmp_path_factory.mktemp("settings") / "limits.json")})
    with application.app_context():
        initialize_schema()
    yield application
    with application.app_context():
        db.session.remove()
        db.engine.dispose()


@pytest.fixture(autouse=True)
def clean_test_records(app):
    Path(app.config["MONITOR_SETTINGS_PATH"]).unlink(missing_ok=True)
    with app.app_context():
        for table in reversed(db.metadata.sorted_tables):
            db.session.execute(table.delete())
        db.session.commit()
    yield
    with app.app_context():
        db.session.remove()


@pytest.fixture
def client(app):
    return app.test_client()


@pytest.fixture
def passage(client):
    order = client.post("/api/work-orders", json={"request_id": "test-order", "name": "테스트 작업"}).json["data"]
    return client.post("/api/passages", json={"request_id": "test-passage", "work_order_id": order["id"],
                                            "component_type": "MCP3008"}).json["data"]


@pytest.fixture
def inspection(passage):
    return {"request_id": "test-inspection", "passage_id": passage["id"], "position": "LEFT",
            "inspection_item": "PIN_CHECK", "judgment": "NG", "criteria_version": "draft-v1",
            "source": "SIMULATOR", "inspected_at": "2026-10-16T10:00:00+09:00", "confidence": 0.95,
            "defects": [{"defect_type": "PIN_MISSING", "pin_number": 3}, {"defect_type": "PIN_MISSING", "pin_number": 5}]}
