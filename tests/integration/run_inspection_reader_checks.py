"""CInspectionReader의 실제 HTTP 경계 회귀. 장비/운영 API/DB에는 연결하지 않는다."""
from pathlib import Path
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import base64
import json
import subprocess
import threading
import time

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'build/verification'
PNG = base64.b64decode('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAusB9Wl6bWQAAAAASUVORK5CYII=')


def snapshot(passage, image):
    return {'data_source': 'DATABASE', 'inspection_id': f'passage:{passage}', 'passage_id': passage,
            'component_type': 'CAMERA_MODULE', 'execution_status': 'COMPLETED', 'final_judgment': 'PASS',
            'cameras': [{'camera_role': role, 'status': 'PASS' if role == 'TOP' else 'NOT_REQUIRED',
                         'missing_pin_numbers': [], 'defect_codes': [], 'image_url': image if role == 'TOP' else None,
                         'inspected_at': '2026-10-22T00:00:00Z', 'reason': None}
                        for role in ('TOP', 'LEFT', 'RIGHT')]}


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        self.server.requests.append(self.path)
        mode, status, mime = self.server.mode, 200, 'application/json'
        if self.path.startswith('/fixture/mode/'):
            self.server.mode = self.path.rsplit('/', 1)[-1]
            body = {'ok': True}
        elif self.path == '/api/v1/health':
            body = {'service': 'manufacturing-server', 'status': 'RUNNING'}
        elif self.path.startswith('/images/'):
            body, mime = PNG, 'image/png'
            if mode == 'image404': status, body, mime = 404, {'code': 'IMAGE_NOT_FOUND'}, 'application/json'
        else:
            if self.path.endswith('/latest'): passage = 11
            else: passage = int(self.path.rsplit('/', 1)[-1])
            if passage == 12: time.sleep(.3)
            body = snapshot(9 if passage == 8 else passage, '/images/wrong' if passage == 8 else '/images/'+str(passage))
            if passage == 9: status, body = 404, {'code': 'PASSAGE_NOT_FOUND'}
            elif mode in {'empty', 'bad404'}:
                status, body = 404, {'code': 'NO_INSPECTIONS' if mode == 'empty' else 'OTHER_NOT_FOUND'}
            elif mode == 'unavailable': status, body = 503, {'code': 'DATABASE_UNAVAILABLE'}
            elif mode == 'demo': body.update(data_source='DEMO', inspection_id='demo:module', passage_id=None)
            elif mode == 'malformed': body = {'invalid': True}
        payload = body if isinstance(body, bytes) else json.dumps(body).encode()
        try:
            self.send_response(status)
            self.send_header('Content-Type', mime)
            self.send_header('Content-Length', str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError): pass

    def log_message(self, *args): pass


def main():
    server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    server.mode, server.requests = 'normal', []
    worker = threading.Thread(target=server.serve_forever, daemon=True)
    worker.start()
    try:
        run = subprocess.run([str(ROOT/'build/reader-checks/inspection_reader_check.exe'),
                              f'http://127.0.0.1:{server.server_port}'], capture_output=True, timeout=60)
        (OUT/'reader-contract-output.log').write_bytes(run.stdout+b'\n'+run.stderr)
        assert run.returncode == 0, run.stdout+run.stderr
        assert '/images/wrong' not in server.requests, 'Wrong passage image was downloaded'
        assert '/api/v1/mfc/inspections/7' in server.requests
        assert '/api/v1/mfc/inspections/latest' in server.requests
        result = {'passed': True, 'stdout': run.stdout.decode('utf-8', errors='replace').strip(),
                  'wrong_passage_image_requests': 0, 'loopback_only': True, 'requests': server.requests}
        (OUT/'reader-contract-result.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
        print(result['stdout'])
    finally:
        server.shutdown(); server.server_close(); worker.join(timeout=2)


if __name__ == '__main__': main()
