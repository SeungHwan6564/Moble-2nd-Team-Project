from sqlalchemy.exc import OperationalError

from app.extensions import db


def test_database_failure_does_not_expose_credentials(client, monkeypatch, caplog):
    def unavailable(*args, **kwargs):
        raise OperationalError("SELECT 1", {}, RuntimeError("private-password-do-not-expose"))
    monkeypatch.setattr(db.session, "execute", unavailable)
    response = client.get("/api/ready")
    assert response.status_code == 503
    assert response.json["error"]["code"] == "DATABASE_UNAVAILABLE"
    assert "private-password" not in response.text
    assert "private-password" not in caplog.text
    assert client.get("/api/health").status_code == 200


def test_payload_size_and_extreme_query(client):
    assert client.post("/api/inspections", data="x" * (1024 * 1024 + 1), content_type="application/json").status_code == 413
    assert client.get("/api/passages?page=" + "9" * 100).status_code == 400
