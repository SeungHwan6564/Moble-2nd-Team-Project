#!/usr/bin/env python3
"""Verify a real API, change only the web origin, restart only this Flask. No SQL."""
import argparse
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import re
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
import urllib.request

COMMIT = "b2e103788814bbd5308d70160eb23b31abdb84ef"
TARGET = Path.home() / "flask_web_b2e1037"


def stop(message):
    raise SystemExit("STOP: " + message)


def process_owned(pid, target):
    try:
        proc = Path('/proc') / str(pid)
        return (proc / 'cwd').resolve() == target and str(target / 'run.py').encode() in (proc / 'cmdline').read_bytes().split(b'\0')
    except (OSError, RuntimeError):
        return False


def port_busy():
    with socket.socket() as sock:
        sock.settimeout(1)
        return sock.connect_ex(('127.0.0.1', 5001)) == 0


def local_json(path):
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    with opener.open('http://127.0.0.1:5001' + path, timeout=15) as response:
        return json.load(response)['data']


def change_origin(text, origin):
    pattern = r'^[ \t]*(?:export[ \t]+)?API_BASE_URL[ \t]*=.*$'
    matches = list(re.finditer(pattern, text, flags=re.M))
    if len(matches) > 1:
        stop('Duplicate API_BASE_URL settings. Review .env without posting its contents.')
    replacement = 'API_BASE_URL=' + origin
    return re.sub(pattern, replacement, text, flags=re.M) if matches else text.rstrip() + '\n' + replacement + '\n'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--api-url', required=True)
    args = parser.parse_args()
    if sys.platform != 'linux':
        stop('Run on the Pi using the installed Flask virtual-environment Python.')
    if os.geteuid() == 0:
        stop('Run as moble, without sudo.')
    target = TARGET.resolve()
    if TARGET.is_symlink() or target != Path.home().resolve() / 'flask_web_b2e1037':
        stop('Unexpected application directory.')
    if (target / 'SOURCE_COMMIT.txt').read_text().strip() != COMMIT:
        stop('Unexpected Flask release. Nothing changed.')
    if Path(sys.prefix).resolve() != (target / '.venv').resolve():
        stop('Use ~/flask_web_b2e1037/.venv/bin/python to run this script.')
    sys.path.insert(0, str(target))
    from app.api_client import ApiClient, validate_bundle
    from dotenv import dotenv_values

    client = ApiClient(args.api_url, timeout=5, web_port=5001)
    health = client.get_json('/api/v1/health')
    database = client.get_json('/api/v1/database/health')
    if health.get('service') != 'manufacturing-server' or health.get('status') != 'RUNNING':
        stop('Unexpected API health response. Nothing changed.')
    if database.get('engine') != 'mysql' or database.get('status') != 'CONNECTED':
        stop('API database read connection is not confirmed. Nothing changed.')
    display = client.get_json('/api/v1/mfc/inspections/1')
    raw = client.get_json('/api/v1/passages/1')
    validate_bundle(raw, display, expected_id=1)
    cameras = {c['camera_role']: c for c in display['cameras']}
    if (raw['component_type'] != 'MCP3008' or raw['final_judgment'] != 'NG'
            or display['final_judgment'] != 'DEFECT'
            or [cameras[r]['status'] for r in ('TOP', 'LEFT', 'RIGHT')] != ['PASS', 'DEFECT', 'PASS']
            or cameras['LEFT']['missing_pin_numbers'] != [3, 6]):
        stop('Passage 1 differs from the agreed fixture. Nothing changed; review the actual data.')
    print('PASS: Pi -> API -> database, passage 1 / MCP3008 / LEFT pins 3,6 / final DEFECT.', flush=True)

    config = target / '.env'
    if config.is_symlink() or not config.is_file():
        stop('Unexpected .env path. Nothing changed.')
    values = dotenv_values(config)
    if values.get('SERVER_PORT') != '5001' or values.get('SERVER_HOST') != '0.0.0.0' or values.get('UI_PREVIEW_ENABLED', '').lower() != 'false':
        stop('Unexpected host/port/preview settings. Nothing changed.')
    pid_file = target / 'flask.pid'
    log_file = target / 'flask.log'
    if pid_file.is_symlink() or log_file.is_symlink():
        stop('Unexpected PID/log file. Nothing changed.')
    try:
        pid = int(pid_file.read_text())
    except (OSError, ValueError):
        stop('Flask PID is missing or invalid. Nothing changed.')
    if not process_owned(pid, target):
        stop('PID is not this Flask process. Nothing changed; confirm its current launcher.')

    old_text = config.read_text(encoding='utf-8')
    new_text = change_origin(old_text, client.base_url)
    backup = None
    if new_text != old_text:
        backup = target / ('.env.before-api-' + datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S%fZ'))
        shutil.copy2(config, backup)
        os.chmod(backup, 0o600)
        descriptor, temporary = tempfile.mkstemp(dir=target, prefix='.env.api-link-')
        with os.fdopen(descriptor, 'w', encoding='utf-8') as output:
            output.write(new_text)
        os.replace(temporary, config)
        print('BACKUP: ' + str(backup), flush=True)

    # Ownership is checked again immediately before signaling a process.
    if not process_owned(pid, target):
        stop('Process ownership changed. Config prepared; no process was stopped.')
    os.kill(pid, signal.SIGTERM)
    for _ in range(30):
        if not port_busy():
            break
        time.sleep(0.2)
    else:
        stop('Port 5001 did not become free. No other process was stopped; inspect Flask logs.')
    environment = os.environ.copy()
    for key in ('API_BASE_URL', 'API_TIMEOUT_SECONDS', 'SERVER_HOST', 'SERVER_PORT', 'UI_PREVIEW_ENABLED'):
        environment.pop(key, None)
    python = target / '.venv/bin/python'
    with log_file.open('ab') as log:
        process = subprocess.Popen([str(python), str(target / 'run.py')], cwd=target,
                                   env=environment, stdin=subprocess.DEVNULL,
                                   stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
    pid_file.write_text(str(process.pid) + '\n')
    for _ in range(20):
        if process.poll() is not None:
            stop('Flask exited. Check ' + str(log_file))
        try:
            web = local_json('/api/health')
            if web.get('service') == 'flask-web':
                break
        except (OSError, ValueError, KeyError):
            pass
        time.sleep(0.2)
    else:
        stop('Flask health not confirmed. Config retained; inspect logs.')
    connection = local_json('/api/dashboard/connection')
    if not connection['api']['ok'] or not connection['database']['ok']:
        stop('Flask is running, but API connection is not confirmed. Inspect web connection message.')
    result = local_json('/api/dashboard/passages/1')
    roles = {c['camera_role']: c for c in result['display']['cameras']}
    if (result['passage']['passage_id'] != 1 or result['passage']['component_type'] != 'MCP3008'
            or result['passage']['final_judgment'] != 'NG' or result['display']['final_judgment'] != 'DEFECT'
            or roles['LEFT']['missing_pin_numbers'] != [3, 6]):
        stop('Post-restart passage mismatch. Inspect response; no DB modifications were made.')
    print('SUCCESS: Pi Flask -> PC API -> database read confirmed.')
    print('API_BASE_URL=' + client.base_url)
    print('Flask PID=' + str(process.pid))
    print('Open: http://192.168.0.204:5001/inspections/1')
    print('Only Flask API origin and its process were changed. No DB/schema/data/privilege changes.')


if __name__ == '__main__':
    try:
        main()
    except SystemExit:
        raise
    except Exception as error:
        # Do not print config, raw exceptions or connection credentials.
        message = getattr(error, 'message', 'Check connectivity and Flask logs; do not post passwords.')
        stop(type(error).__name__ + ': ' + message)
