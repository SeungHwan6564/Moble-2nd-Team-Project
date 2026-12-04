"""Web configuration: ASP.NET Core is the sole database gateway."""
import os
from pathlib import Path
from dotenv import load_dotenv


def get_config():
    load_dotenv(Path(__file__).resolve().parents[1] / ".env", override=False)
    return {
        "API_BASE_URL": os.getenv("API_BASE_URL", "http://127.0.0.1:5000"),
        "API_TIMEOUT_SECONDS": os.getenv("API_TIMEOUT_SECONDS", "5"),
        "SERVER_PORT": os.getenv("SERVER_PORT", "5001"),
        "UI_PREVIEW_ENABLED": os.getenv("UI_PREVIEW_ENABLED", "false").lower() == "true",
        "MAX_CONTENT_LENGTH": 1024 * 1024,
    }
