"""Historical database-tool configuration, separate from web configuration."""
import os
import secrets
from pathlib import Path

from dotenv import load_dotenv
from sqlalchemy import URL

ROOT = Path(__file__).resolve().parent.parent


def get_database_config():
    load_dotenv(ROOT / ".env", override=False)
    # URL.create는 비밀번호의 @, #, / 등을 직접 이스케이프하지 않아도 된다.
    return {
        "SECRET_KEY": os.getenv("SECRET_KEY") or secrets.token_hex(32),
        "SESSION_COOKIE_HTTPONLY": True,
        "SESSION_COOKIE_SAMESITE": "Strict",
        "SQLALCHEMY_DATABASE_URI": URL.create(
            "mysql+pymysql",
            username=os.getenv("DB_USER", "inspection_app"),
            password=os.getenv("DB_PASSWORD", ""),
            host=os.getenv("DB_HOST", "127.0.0.1"),
            port=int(os.getenv("DB_PORT", "3306")),
            database=os.getenv("DB_NAME", "component_inspection"),
            query={"charset": "utf8mb4"},
        ),
        "SQLALCHEMY_TRACK_MODIFICATIONS": False,
        "SQLALCHEMY_ENGINE_OPTIONS": {"pool_pre_ping": True},
        "MAX_CONTENT_LENGTH": 1024 * 1024,
    }
