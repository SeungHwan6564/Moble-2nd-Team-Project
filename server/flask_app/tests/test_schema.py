import pytest
from sqlalchemy import create_engine, inspect, text

from app.extensions import db
from app.models import WorkOrder
from app.schema import BUSINESS_TABLES, initialize_schema, validate_schema


def test_nine_table_initialization_preserves_rows_and_disables_migration_cli(app):
    with app.app_context():
        row = WorkOrder(request_id="schema-preserve", payload_hash="test", name="preserve")
        db.session.add(row)
        db.session.commit()
        identifier = row.id
        assert initialize_schema() == {"tables": 9, "columns": 105}
        assert initialize_schema() == {"tables": 9, "columns": 105}
        assert set(inspect(db.engine).get_table_names()) == set(BUSINESS_TABLES)
        assert db.session.get(WorkOrder, identifier).name == "preserve"
    assert "db" not in app.cli.commands


def test_schema_validation_refuses_legacy_or_partial_tables():
    engine = create_engine("sqlite://")
    try:
        with engine.begin() as connection:
            connection.execute(text("CREATE TABLE alembic_version (version_num VARCHAR(32) PRIMARY KEY)"))
        with pytest.raises(RuntimeError, match="extra: alembic_version"):
            validate_schema(engine)
        assert inspect(engine).get_table_names() == ["alembic_version"]
    finally:
        engine.dispose()
