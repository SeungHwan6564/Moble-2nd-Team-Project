"""Actual quality HTTP worker against isolated in-memory responses. No devices/DB."""
from pathlib import Path
import http.server
import json
import os
import subprocess
import tempfile
import threading

ROOT = Path(__file__).resolve().parents[2]
MFC = ROOT / 'mfc/ManufacturingHMI'
OUT = Path(tempfile.mkdtemp(prefix='mfc_quality_merge_'))
observations = []
posts = []

class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def send_json(self, value, status=200):
        raw = json.dumps(value).encode()
        self.send_response(status)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self):
        observations.append(self.path)
        if self.path.startswith('/api/v1/quality/alerts?'):
            item = dict(alert_id=17, component_type='MCP3008', defect_type='MCP_LABEL_MISSING',
                        process_name='label process', occurred_at='2026-10-24T11:00:00Z',
                        severity='WARNING', status='OPEN', valid_count=100, defect_count=3,
                        defect_rate_percent=3, message='fixture', check_guide='fixture')
            self.send_json(dict(data_source='DATABASE', items=[item]))
        elif self.path == '/api/v1/quality/summary':
            self.send_json(dict(data_source='DATABASE', generated_at='2026-10-24T11:00:01Z', items=[
                dict(component_type='MCP3008', defect_type='MCP_LABEL_MISSING', valid_count=100,
                     defect_count=1, sample_status='READY', severity='INSPECTION_REQUEST', defect_rate_percent=1)]))
        else:
            self.send_json({'code': 'NOT_FOUND'}, 404)

    def do_POST(self):
        raw = self.rfile.read(int(self.headers.get('Content-Length', '0')))
        posts.append((self.path, raw))
        if self.path != '/api/v1/quality/alerts/17/acknowledgements':
            self.send_json({'code': 'NOT_FOUND'}, 404)
        elif len(posts) == 1:
            self.send_json({'code': 'QUALITY_UNAVAILABLE'}, 503)
        else:
            self.send_json(dict(saved=True, alert=dict(alert_id=17, status='ACKNOWLEDGED')))

sources = [ROOT / 'tests/integration/quality_reader_merge_check.cpp',
           MFC / 'Communication/CApiClient.cpp', MFC / 'Communication/CQualityReader.cpp',
           MFC / 'Communication/CInspectionParser.cpp',
           MFC / 'Communication/CQualityParser.cpp', MFC / 'Core/CQualityMonitor.cpp']
vc = Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat')
script = OUT / 'build.cmd'
script.write_text('@echo off\ncall "' + str(vc) + '" >nul\n'
                  + 'cl /nologo /std:c++17 /EHsc /MD /D_AFXDLL /DUNICODE /D_UNICODE /utf-8 /W4 '
                  + f'/I"{MFC}" /Fe"{OUT / "quality_reader_merge_check.exe"}" '
                  + ' '.join(f'"{p}"' for p in sources) + ' /link /SUBSYSTEM:CONSOLE\nexit /b %errorlevel%\n', encoding='utf-8')
env = {key.upper(): value for key, value in os.environ.items()}
build = subprocess.run(['cmd', '/c', str(script)], cwd=OUT, env=env, capture_output=True)
(OUT / 'build.log').write_bytes(build.stdout + build.stderr)
if build.returncode:
    print((build.stdout + build.stderr).decode('utf-8', 'replace')[-5000:])
    raise SystemExit(build.returncode)
server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
thread = threading.Thread(target=server.serve_forever, daemon=True)
thread.start()
try:
    run = subprocess.run([str(OUT / 'quality_reader_merge_check.exe'), f'http://127.0.0.1:{server.server_port}'],
                         cwd=OUT, env=env, capture_output=True, timeout=40)
    print((run.stdout + run.stderr).decode('utf-8', 'replace'))
    (OUT / 'result.log').write_bytes(run.stdout + run.stderr)
    if run.returncode:
        raise SystemExit(run.returncode)
    assert len(posts) == 2 and posts[0] == posts[1], 'ACK retry must preserve endpoint and body'
    request = json.loads(posts[0][1])
    assert len(request['request_id']) == 32 and request['actor'] == 'MFC_OPERATOR'
    assert set(observations) <= {'/api/v1/quality/summary', '/api/v1/quality/alerts?status=OPEN&limit=100'}
    (OUT / 'observations.json').write_text(json.dumps({'gets': observations, 'post_count': len(posts),
                                                    'same_ack_body': True}, indent=2), encoding='utf-8')
    print('PASS 4 HTTP-observation checks; logs:', OUT)
finally:
    server.shutdown()
    server.server_close()
