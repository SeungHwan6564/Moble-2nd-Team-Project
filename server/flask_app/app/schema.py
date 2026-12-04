"""Exactly nine business tables. Existing schemas are never auto-migrated.

Create only in an empty database; apply future reviewed ALTER SQL explicitly.
No schema-version table is created.
"""
from sqlalchemy import inspect

from .extensions import db

BUSINESS_TABLES = (
    "work_orders", "passages", "inspection_results", "defect_details",
    "sort_results", "equipment_events", "alert_rules", "alerts", "alert_actions",
)


def validate_schema(engine=None):
    engine = engine or db.engine
    inspector = inspect(engine)
    actual = set(inspector.get_table_names())
    expected = set(BUSINESS_TABLES)
    if actual != expected:
        raise RuntimeError("Expected exactly 9 business tables. Missing: "
                           + ", ".join(sorted(expected - actual)) + "; extra: "
                           + ", ".join(sorted(actual - expected))
                           + ". No existing table was changed.")
    for name in BUSINESS_TABLES:
        model = db.metadata.tables[name]
        columns = {c["name"]: c for c in inspector.get_columns(name)}
        if set(columns) != set(model.columns.keys()):
            raise RuntimeError(f"Column mismatch: {name}. Apply reviewed SQL; no automatic migration.")
        for column in model.columns:
            if columns[column.name]["nullable"] != column.nullable:
                raise RuntimeError(f"NULL policy mismatch: {name}.{column.name}")
        expected_pk = [c.name for c in model.primary_key.columns]
        if inspector.get_pk_constraint(name)["constrained_columns"] != expected_pk:
            raise RuntimeError(f"Primary key mismatch: {name}")
    return {"tables": 9, "columns": sum(len(db.metadata.tables[n].columns) for n in BUSINESS_TABLES)}


def initialize_schema():
    # Refuse partial/legacy/foreign schemas rather than filling or altering them.
    if not inspect(db.engine).get_table_names():
        db.create_all()
    return validate_schema()
