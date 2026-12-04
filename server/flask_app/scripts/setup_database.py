"""root 비밀번호는 사용자 PC의 터미널에서만 입력받는다."""

import getpass
import os
from pathlib import Path
import re
import secrets
import subprocess
import sys

import pymysql

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))


def provision(connection, database, env_file, host="127.0.0.1", port=3306):
    if not re.fullmatch(r"[a-z][a-z0-9_]{0,63}", database):
        raise ValueError("Invalid database name.")
    if env_file.exists():
        raise FileExistsError("Local configuration already exists; refusing to replace it.")
    # 기존 계정의 암호를 변경하지 않고, 프로젝트 전용 계정을 새로 만든다.
    username = "inspection_" + secrets.token_hex(4)
    password = secrets.token_hex(24)
    with connection.cursor() as cursor:
        cursor.execute("SELECT SCHEMA_NAME FROM information_schema.SCHEMATA WHERE SCHEMA_NAME=%s", (database,))
        if cursor.fetchone():
            raise ValueError("Database already exists. No existing database was modified. See docs/SETUP.md.")
        cursor.execute(f"CREATE DATABASE `{database}` CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci")
        cursor.execute("CREATE USER %s@%s IDENTIFIED BY %s", (username, "127.0.0.1", password))
        cursor.execute(f"GRANT ALL PRIVILEGES ON `{database}`.* TO %s@%s", (username, "127.0.0.1"))
    # root 비밀번호는 저장하지 않는다. 애플리케이션 계정만 .env에 저장한다.
    content = (f"DB_HOST={host}\nDB_PORT={port}\nDB_NAME={database}\nDB_USER={username}\n"
               f"DB_PASSWORD={password}\nSERVER_HOST=127.0.0.1\nSERVER_PORT=5000\n")
    with env_file.open("x", encoding="utf-8", newline="\n") as output:
        output.write(content)
    return {"DB_HOST": host, "DB_PORT": str(port), "DB_NAME": database,
            "DB_USER": username, "DB_PASSWORD": password}


def main():
    env_file = ROOT / ".env"
    environment = os.environ.copy()
    try:
        if not env_file.exists():
            print("Creating a NEW project database: component_inspection")
            password = getpass.getpass("MySQL root password (input is hidden): ")
            with pymysql.connect(host="127.0.0.1", port=3306, user="root", password=password,
                                 charset="utf8mb4", connect_timeout=5, autocommit=True) as connection:
                environment.update(provision(connection, "component_inspection", env_file))
        else:
            print("Using existing .env; credentials will not be replaced.")
        result = subprocess.run([sys.executable, "-X", "utf8", "scripts/initialize_schema.py"],
                                cwd=ROOT, env=environment, check=False)
        if result.returncode:
            print("Schema check failed. Keep .env and all existing tables; check the reported mismatch.")
            return result.returncode
        print("Setup complete. Run start.cmd, then open http://127.0.0.1:5000/")
        return 0
    except pymysql.MySQLError as error:
        print(f"MySQL connection/setup failed (error code {error.args[0]}). Check password and MySQL service.")
        return 1
    except (ValueError, FileExistsError, OSError) as error:
        print(str(error))
        return 1
    except (KeyboardInterrupt, EOFError):
        print("Setup cancelled.")
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
