from pathlib import Path
import subprocess
import sys
from uuid import uuid4
import os

import pymysql
import pytest

from app.extensions import db
from scripts.setup_database import provision


def test_new_database_account_and_nine_tables(app, tmp_path):
    with app.app_context():
        if db.engine.dialect.name != "mysql":
            pytest.skip("프로젝트 DB·사용자 생성은 격리된 MySQL에서만 검증한다")
        database = "inspection_test_setup_" + uuid4().hex[:8]
        env_file = tmp_path / ".env"
        environment = None
        with db.engine.raw_connection() as connection:
            try:
                environment = provision(connection, database, env_file, port=3307)
                result = subprocess.run([sys.executable, "-X", "utf8", "scripts/initialize_schema.py"],
                    cwd=Path(__file__).resolve().parents[1], env={**os.environ, **environment},
                    capture_output=True, text=True, encoding="utf-8")
                assert result.returncode == 0, result.stderr
                with pymysql.connect(host="127.0.0.1", port=3307, user=environment["DB_USER"],
                    password=environment["DB_PASSWORD"], database=database) as app_connection:
                    with app_connection.cursor() as cursor:
                        cursor.execute("SHOW TABLES")
                        from app.schema import BUSINESS_TABLES
                        assert {row[0] for row in cursor.fetchall()} == set(BUSINESS_TABLES)
                with pytest.raises(FileExistsError):
                    provision(connection, database, env_file, port=3307)
                with pytest.raises(ValueError):
                    provision(connection, database, tmp_path / "another.env", port=3307)
            finally:
                with connection.cursor() as cursor:
                    cursor.execute(f"DROP DATABASE IF EXISTS `{database}`")
                    if environment:
                        cursor.execute("DROP USER %s@%s", (environment["DB_USER"], "127.0.0.1"))
                if env_file.exists():
                    env_file.unlink()
