#!/usr/bin/env python3
"""Deploy the real API web UI without preview fixtures. No DB/admin commands."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import signal
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request
import zipfile

COMMIT = "eac8b096dacc29ed08106990abb4c539ce163056"
BASE = "b2e103788814bbd5308d70160eb23b31abdb84ef"
OLD_NAME = "flask_web_b2e1037"
NEW_NAME = "flask_web_eac8b09"
FILES = {
    "run.py", "wsgi.py", "requirements-lock.txt", "SOURCE_COMMIT.txt",
    "app/__init__.py", "app/config.py", "app/api_client.py", "app/api_web.py", "app/validation.py",
    "app/templates/api_dashboard.html", "app/templates/_history_panel.html", "app/templates/_icons.html",
    "app/static/api_dashboard.css", "app/static/api_dashboard.js", "app/static/brand.svg",
}
ENV_KEYS = ("API_BASE_URL", "API_TIMEOUT_SECONDS", "SERVER_HOST", "SERVER_PORT", "UI_PREVIEW_ENABLED")


def stop(message):
    raise SystemExit("STOP: " + message)


def digest(content):
    return hashlib.sha256(content).hexdigest()


def payload(archive):
    expected = archive.with_name("package.sha256").read_text().strip()
    if digest(archive.read_bytes()) != expected:
        stop("Package checksum mismatch.")
    with zipfile.ZipFile(archive) as package:
        names = package.namelist()
        if len(names) != len(set(names)) or set(names) != FILES | {"manifest.json"}:
            stop("Unexpected package files; preview data is not permitted.")
        manifest = json.loads(package.read("manifest.json"))
        if manifest["commit"] != COMMIT or set(manifest["files"]) != FILES:
            stop("Unexpected manifest.")
        contents = {}
        for name in FILES:
            p = PurePosixPath(name)
            if p.is_absolute() or ".." in p.parts or "\\" in name or ":" in name:
                stop("Unsafe package path.")
            contents[name] = package.read(name)
            if digest(contents[name]) != manifest["files"][name]:
                stop("File checksum mismatch: " + name)
        if contents["SOURCE_COMMIT.txt"].decode().strip() != COMMIT:
            stop("Wrong source commit.")
        return contents


def clean_env():
    env = os.environ.copy()
    for key in ENV_KEYS:
        env.pop(key, None)
    env["UI_PREVIEW_ENABLED"] = "false"
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    env["PYTHONUNBUFFERED"] = "1"
    return env


def owned(pid, directory):
    try:
        proc = Path("/proc") / str(pid)
        if proc.stat().st_uid != os.getuid() or (proc / "cwd").resolve() != directory:
            return False
        args = (proc / "cmdline").read_bytes().split(b"\0")
        # Accept both the earlier absolute launch and the user's 'python run.py'.
        return any(arg and (directory / os.fsdecode(arg)).resolve() == directory / "run.py"
                   for arg in args[1:])
    except (OSError, RuntimeError, ValueError):
        return False


def busy():
    with socket.socket() as probe:
        probe.settimeout(0.5)
        return probe.connect_ex(("127.0.0.1", 5001)) == 0


def listener(old, new):
    result = subprocess.run(["ss", "-H", "-ltnp", "sport = :5001"], capture_output=True, text=True, check=True)
    if not result.stdout.strip():
        if busy():
            stop("Port 5001 is busy but its owner could not be identified. Nothing stopped.")
        return None
    pids = {int(value) for value in re.findall(r"pid=(\d+)", result.stdout)}
    if len(pids) != 1:
        stop("Port 5001 has an unknown/multiple owner. Nothing stopped.")
    pid = pids.pop()
    for directory in (old, new):
        if owned(pid, directory):
            return pid, directory
    stop("Port 5001 is not the expected Flask process. Nothing stopped.")


def launch(directory, python, env):
    log = directory / "flask.log"
    pid_file = directory / "flask.pid"
    if log.is_symlink() or pid_file.is_symlink():
        stop("Unexpected log/PID symlink.")
    with log.open("ab") as output:
        process = subprocess.Popen([str(python), str(directory / "run.py")], cwd=directory,
                                   env=env, stdin=subprocess.DEVNULL, stdout=output,
                                   stderr=subprocess.STDOUT, start_new_session=True)
    pid_file.write_text(str(process.pid) + "\n")
    return process


def web(path):
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    try:
        with opener.open("http://127.0.0.1:5001" + path, timeout=2) as response:
            return response.status, response.read(2 * 1024 * 1024)
    except urllib.error.HTTPError as error:
        return error.code, b""


def verify_web(contents):
    status, body = web("/api/health")
    info = json.loads(body)["data"]
    if status != 200 or info.get("service") != "flask-web" or info.get("database_access") is not False:
        raise RuntimeError("Web health mismatch")
    status, body = web("/inspections")
    text = body.decode()
    if status != 200 or 'id="csv-dialog"' in text or 'data-mode="live"' not in text:
        raise RuntimeError("Real web page mismatch")
    if 'id="history-csv"' not in text or "검사 조회" not in text or "연동 준비" not in text:
        raise RuntimeError("New UI missing")
    for name in ("api_dashboard.css", "api_dashboard.js"):
        status, body = web("/static/" + name)
        if status != 200 or body != contents["app/static/" + name]:
            raise RuntimeError("Static file mismatch")
    for path in ("/preview/data", "/preview/inspections", "/preview/inspections/9002",
                 "/preview/inspections.csv?date=2026-10-20"):
        if web(path)[0] != 404:
            raise RuntimeError("Preview must be disabled")
    if web("/api/dashboard/export.csv")[0] != 501:
        raise RuntimeError("Real export is not connected yet")


def install(contents):
    if sys.platform != "linux" or os.geteuid() == 0:
        stop("Run on the Pi as moble, without sudo.")
    import fcntl
    home = Path.home().resolve()
    old, new = home / OLD_NAME, home / NEW_NAME
    if old.is_symlink() or new.is_symlink() or old.resolve() != old or new.resolve() != new:
        stop("Unexpected deployment directory.")
    if (old / "SOURCE_COMMIT.txt").read_text().strip() != BASE:
        stop("Unexpected existing release; nothing stopped.")
    if (old / ".env").is_symlink() or (old / ".venv").is_symlink():
        stop("Unexpected old config/runtime symlink.")
    old_config = (old / ".env").read_bytes()
    if contents["requirements-lock.txt"] != (old / "requirements-lock.txt").read_bytes():
        stop("Runtime dependencies changed; review before deployment.")
    if not (old / ".venv/bin/python").is_file():
        stop("Existing Python runtime is missing.")
    with (home / ".flask_ui_deploy.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        previous = listener(old, new)
        if new.exists() and (not (new / "SOURCE_COMMIT.txt").is_file()
                             or (new / "SOURCE_COMMIT.txt").read_text().strip() != COMMIT):
            stop("New release folder already contains unrelated files.")
        new.mkdir(mode=0o700, exist_ok=True)
        for name, content in contents.items():
            destination = new / name
            if destination.is_symlink() or not destination.resolve().is_relative_to(new):
                stop("Unexpected destination file: " + name)
            if destination.exists() and destination.read_bytes() != content:
                stop("New release was edited; nothing overwritten: " + name)
            destination.parent.mkdir(parents=True, exist_ok=True)
            if not destination.exists():
                destination.write_bytes(content)
        # No old app/ directory or fixtures are copied into the new release.
        forbidden = ("app/preview_data.py", "app/history_export.py", "app/models.py", ".env.example")
        if any((new / name).exists() for name in forbidden):
            stop("Unexpected development/DB files in operational release.")
        config = new / ".env"
        if config.is_symlink():
            stop("Unexpected new config symlink.")
        if not config.exists():
            config.write_bytes(old_config)
        config.chmod(0o600)
        config_hash = digest(config.read_bytes())
        runtime = new / ".venv"
        if not runtime.exists():
            runtime.symlink_to(old / ".venv", target_is_directory=True)
        if runtime.resolve() != (old / ".venv").resolve():
            stop("Unexpected new runtime.")
        python = runtime / "bin/python"
        env = clean_env()
        check = '''
import os
from pathlib import Path
from app import create_app
app=create_app()
assert str(app.config['SERVER_PORT'])=='5001'
assert os.getenv('SERVER_HOST')=='0.0.0.0'
assert app.config['UI_PREVIEW_ENABLED'] is False
assert not Path('app/preview_data.py').exists()
assert not Path('app/history_export.py').exists()
assert 'sqlalchemy' not in app.extensions
client=app.test_client()
for path in ('/','/inspections','/inspections/1'):
    assert client.get(path).status_code==200
for path in ('/preview/data','/preview/inspections','/preview/inspections.csv?date=2026-10-20'):
    assert client.get(path).status_code==404
assert client.get('/api/dashboard/export.csv').status_code==501
'''
        result = subprocess.run([str(python), "-c", check], cwd=new, env=env, capture_output=True)
        if result.returncode:
            stop("New release preflight failed. Existing Flask was not stopped; check local configuration.")
        if previous and previous[1] == new:
            verify_web(contents)
            print("ALREADY RUNNING: verified operational UI " + COMMIT[:7])
            return
        if previous:
            pid, directory = previous
            if not owned(pid, directory):
                stop("Process ownership changed. Nothing stopped.")
            os.kill(pid, signal.SIGTERM)
            for _ in range(40):
                if not busy():
                    break
                time.sleep(0.2)
            else:
                stop("Port 5001 did not become free; no forced kill was used.")
        elif busy():
            stop("Port 5001 became occupied. Nothing stopped.")
        process = launch(new, python, env)
        try:
            for _ in range(30):
                if process.poll() is not None:
                    raise RuntimeError("New Flask exited")
                try:
                    verify_web(contents)
                    break
                except (OSError, ValueError, KeyError, RuntimeError):
                    time.sleep(0.3)
            else:
                raise RuntimeError("New UI verification failed")
            if digest(config.read_bytes()) != config_hash or (old / ".env").read_bytes() != old_config:
                raise RuntimeError("Configuration changed unexpectedly")
        except Exception:
            if process.poll() is None and owned(process.pid, new):
                process.terminate()
                try:
                    process.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    stop("New process did not stop; inspect locally before rollback.")
            if previous and not busy():
                restored = launch(old, old / ".venv/bin/python", clean_env())
                print("ROLLBACK: previous Flask restarted; PID=" + str(restored.pid))
            stop("Deployment verification failed. No database changes; inspect local Flask logs.")
        summary = {"commit": COMMIT, "profile": "real-api-web-no-preview-fixtures", "pid": process.pid,
                   "config_preserved": True, "preview_files_absent": True, "database_changed": False,
                   "real_csv_connected": False, "reboot_autostart": False}
        (new / "DEPLOYMENT_RESULT.json").write_text(json.dumps(summary, indent=2) + "\n")
        print("SUCCESS: latest operational Flask UI verified on port 5001.")
        print("SOURCE_COMMIT=" + COMMIT)
        print("FOLDER=" + str(new))
        print("PID=" + str(process.pid))
        print("Open: http://192.168.0.204:5001/inspections")
        print("API settings preserved. No DB/schema/data/account/privilege changes.")
        print("No preview fixture/export modules deployed; preview routes return 404.")
        print("Real CSV still requires the real history API. No API-readiness claim.")
        print("Process survives SSH logout; reboot auto-start is not configured.")
        print("Old folder retained for rollback and shared Python runtime; do not remove it.")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    contents = payload(Path(__file__).resolve().with_name("flask-ui.zip"))
    if args.verify_only:
        print("PASS: package paths/checksums/source; " + str(len(contents)) + " operational files; no preview fixtures.")
    else:
        install(contents)


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except Exception as error:
        # Never print raw config, environment, subprocess output or secret values.
        stop(type(error).__name__ + ": deployment stopped; inspect locally without posting credentials.")
