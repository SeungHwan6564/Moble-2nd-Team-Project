"""전용 임시 API에서 multipart 수신 계약을 검증한다. 실제 DB·로컬 비밀 설정은 읽지 않는다."""
import copy
import contextlib
import shutil
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time
import urllib.error
import urllib.request
import uuid
import zlib

ROOT = Path(__file__).resolve().parents[1]
DLL = ROOT / 'build/bin/Release/net8.0/Manufacturing.Server.dll'
URL = 'http://127.0.0.1:5019'

def chunk(name, payload):
    return struct.pack('>I', len(payload)) + name + payload + struct.pack('>I', zlib.crc32(name + payload))

def png(color=10):
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 1, 1, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes([0, color, 20, 30]))) + chunk(b'IEND', b'')

def fixture(module=False):
    channels = []
    for role in ['TOP', 'LEFT', 'RIGHT']:
        skip = module and role != 'TOP'
        channels.append(dict(position=role, status='NOT_REQUIRED' if skip else 'PASS',
            criteria_version=None if skip else 'test-v1', inspected_at=None if skip else '2026-10-21T10:00:00+09:00',
            image_path=None, reason=None, defects=[]))
    return dict(contract_version='inspection-upload-v1', work_order_id=1, top_model_version='test-model',
        bundle=dict(schema_version=2, inspection_id='a'*32, request_id='b'*32,
            component_type='CAMERA_MODULE' if module else 'MCP3008', process_context=None, cameras=channels))

def post(meta, files, endpoint="/validate"):
    boundary = 'test-' + uuid.uuid4().hex
    parts = []
    def part(name, data, filename=None):
        head = f'--{boundary}\r\nContent-Disposition: form-data; name="{name}"'
        if filename is not None:
            head += f'; filename="{filename}"\r\nContent-Type: image/png'
        parts.append(head.encode() + b'\r\n\r\n' + data + b'\r\n')
    part('metadata', json.dumps(meta, ensure_ascii=False).encode())
    for name, data in files:
        part(name, data, 'image.png')
    body = b''.join(parts) + f'--{boundary}--\r\n'.encode()
    req = urllib.request.Request(URL + '/api/v1/inspection-submissions' + endpoint, body,
        {'Content-Type': 'multipart/form-data; boundary=' + boundary})
    try:
        response = urllib.request.urlopen(req, timeout=10)
    except urllib.error.HTTPError as error:
        response = error
    with response:
        return response.status, json.load(response)

checks = 0
def expect(meta, files, code):
    global checks
    status, body = post(meta, files)
    assert status == code, (status, body)
    assert body['saved'] is False
    checks += 1
    return body

def main():
    global checks
    if not DLL.exists():
        raise SystemExit('먼저 서버 Release 빌드를 실행하세요.')
    with socket.socket() as available:
        available.bind(('127.0.0.1', 5019))
    work = ROOT / 'build/tests'
    work.mkdir(parents=True, exist_ok=True)
    @contextlib.contextmanager
    def test_directory():
        directory = work / ('submission-' + uuid.uuid4().hex)
        directory.mkdir(mode=0o777)
        try:
            yield directory
        finally:
            if directory.resolve().parent != work.resolve():
                raise RuntimeError('시험 경로 범위 불일치')
            shutil.rmtree(directory)
    
    with test_directory() as directory:
        env = {k: v for k, v in os.environ.items() if not k.lower().startswith(('connectionstrings', 'mfcdemo', 'qualitymonitoring', 'inspectionstorage', 'inspectionimages', 'aspnetcore_', 'dotnet_'))}
        env.update(DOTNET_CLI_HOME=str(ROOT / 'build/dotnet_home'), DOTNET_ENVIRONMENT='Production')
        if '--regression' in __import__('sys').argv: env['MfcDemo__Enabled']='true'
        with open(Path(directory) / 'server.log', 'w', encoding='utf-8') as log:
            process = subprocess.Popen(['dotnet', str(DLL), '--urls', URL], cwd=directory, env=env, stdout=log, stderr=subprocess.STDOUT)
            try:
                for _ in range(100):
                    if process.poll() is not None:
                        raise RuntimeError('시험 서버 시작 실패')
                    try:
                        with urllib.request.urlopen(URL + '/api/v1/health', timeout=1) as r:
                            health = json.load(r)
                        assert health['database']['status'] == 'NOT_CONFIGURED'
                        break
                    except (OSError, urllib.error.URLError):
                        time.sleep(.1)
                else:
                    raise RuntimeError('시험 서버 준비 시간 초과')
                files = [(role + '_image', png()) for role in ['top', 'left', 'right']]
                base = fixture()
                good = expect(base, files, 200)
                status, disabled = post(base, files, endpoint='')
                assert status == 503 and disabled['code'] == 'STORAGE_DISABLED' and disabled['saved'] is False
                checks += 1
                assert good['code'] == 'SUBMISSION_VALIDATED_ONLY' and good['database_checked'] is False
                assert good['final_judgment'] == 'PASS'
                expect(fixture(True), [('top_image', png())], 200)
                expect(base, files[:-1], 400)
                expect(base, files + [files[0]], 400)
                expect(fixture(True), files, 400)
                broken = bytearray(png()); broken[45] ^= 1
                expect(base, [('top_image', bytes(broken)), *files[1:]], 400)
                expect(base, [('top_image', b'not png'), *files[1:]], 400)
                meta = copy.deepcopy(base); meta['bundle']['cameras'][1].update(status='DEFECT', defects=[dict(defect_type='MCP_PIN_MISSING', pin_number=9)])
                expect(meta, files, 400)
                meta['bundle']['cameras'][1]['defects'][0]['pin_number'] = 3
                assert expect(meta, files, 200)['final_judgment'] == 'DEFECT'
                meta = copy.deepcopy(base); meta['bundle']['cameras'][0].update(status='HOLD', reason='uncertain')
                assert expect(meta, files, 200)['final_judgment'] == 'HOLD'
                meta['bundle']['cameras'][1].update(status='DEFECT', defects=[dict(defect_type='MCP_PIN_MISSING', pin_number=3)])
                assert expect(meta, files, 200)['final_judgment'] == 'DEFECT'
                meta = copy.deepcopy(base)
                meta['bundle']['cameras'][0].update(status='DEFECT', defects=[dict(defect_type='MCP_LABEL_MISSING')])
                meta['bundle']['cameras'][1].update(status='HOLD', reason='uncertain')
                assert expect(meta, files, 200)['final_judgment'] == 'DEFECT'
                meta['bundle']['cameras'][2].update(status='HOLD', reason='uncertain')
                assert expect(meta, files, 200)['final_judgment'] == 'DEFECT'
                meta = copy.deepcopy(base); meta['bundle']['cameras'][0].update(status='ERROR', reason='inference failed')
                expect(meta, files, 400)
                meta = copy.deepcopy(base); del meta['bundle']['cameras'][0]['defects']
                expect(meta, files, 400)
                meta = copy.deepcopy(base); meta['bundle']['cameras'][0]['image_path'] = 'C:/private/image.png'
                expect(meta, files, 400)
                meta = copy.deepcopy(base); meta['extra'] = 1
                expect(meta, files, 400)
                meta = copy.deepcopy(base); meta['bundle']['cameras'].reverse()
                for camera in meta['bundle']['cameras']:
                    camera['inspected_at'] = '2026-10-21T01:00:00Z'
                assert expect(meta, list(reversed(files)), 200)['payload_hash'] == good['payload_hash']
                assert expect(base, [('top_image', png(11)), *files[1:]], 200)['payload_hash'] != good['payload_hash']
                expect(base, [('top_image', b'x' * (5*1024*1024+1)), *files[1:]], 400)
                header = struct.pack('>IIBBBBB', 1, 1, 8, 2, 0, 0, 0)
                invalid_compression = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', b'not zlib') + chunk(b'IEND', b'')
                expect(base, [('top_image', invalid_compression), *files[1:]], 400)
                invalid_filter = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(bytes([5,10,20,30]))) + chunk(b'IEND', b'')
                expect(base, [('top_image', invalid_filter), *files[1:]], 400)
                short_raster = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(bytes([0,10]))) + chunk(b'IEND', b'')
                expect(base, [('top_image', short_raster), *files[1:]], 400)
                gray = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 1,1,8,0,0,0,0)) + chunk(b'IDAT', zlib.compress(bytes([0,10]))) + chunk(b'IEND', b'')
                expect(base, [('top_image', gray), *files[1:]], 400)
                meta = copy.deepcopy(base); meta['top_model_version'] = ' '
                expect(meta, files, 400)
                meta = copy.deepcopy(base); meta['bundle']['cameras'][0]['inspected_at'] = '0001-01-01T00:00:00Z'
                expect(meta, files, 400)
                meta = copy.deepcopy(base); meta['bundle']['cameras'][0] = None
                expect(meta, files, 400)
                def work_request(method,path,payload=None):
                    data=None if method=='GET' else (b'' if payload is None else json.dumps(payload).encode())
                    request=urllib.request.Request(URL+path,data,{'Content-Type':'application/json'},method=method)
                    try: response=urllib.request.urlopen(request,timeout=5)
                    except urllib.error.HTTPError as error: response=error
                    with response: return response.status,json.load(response)
                valid_start=dict(request_id='c'*32,name='test work',recipe_version=None)
                status,body=work_request('POST','/api/v1/work-orders/start',valid_start)
                assert status==503 and body['code']=='STORAGE_DISABLED' and body['saved'] is False
                checks+=1
                status,body=work_request('POST','/api/v1/work-orders/1/finish')
                assert status==503 and body['code']=='STORAGE_DISABLED'
                checks+=1
                for path,expected in [('/api/v1/work-orders/current',503),('/api/v1/work-orders/1',503),('/api/v1/work-orders/0',400)]:
                    status,_=work_request('GET',path)
                    assert status==expected
                    checks+=1
                assert work_request('POST','/api/v1/work-orders/0/finish')[0]==400
                checks+=1
                assert work_request('POST','/api/v1/work-orders/start',dict(name='missing id'))[0]==400
                checks+=1
                if '--regression' in __import__('sys').argv:
                    status,body=work_request('GET','/api/v1/mfc/inspections/recent')
                    assert status==503 and body['code']=='DATABASE_UNAVAILABLE' and body['status']=='NOT_CONFIGURED'
                    checks+=1
                    for query in ['limit=0','limit=51','limit=','limit=1&limit=2','page=1','source=all','limit=NaN']:
                        status,body=work_request('GET','/api/v1/mfc/inspections/recent?'+query)
                        assert status==400 and body['code']=='INVALID_RECENT_FILTER'
                        checks+=1
                    for script in ['server_api_checks.ps1','database_api_checks.ps1','bundle_api_checks.ps1','mfc_api_checks.ps1','quality_api_checks.ps1']:
                        subprocess.run(['powershell','-NoProfile','-ExecutionPolicy','Bypass','-File',str(ROOT/'검증'/script),'-BaseUrl',URL],check=True,timeout=60)

            finally:
                process.terminate()
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill(); process.wait(timeout=5)
    print(f'검사 업로드 HTTP 검증: {checks}건 통과 (임시 API 종료, 실제 DB 쓰기 없음)')

if __name__ == "__main__":
    main()
