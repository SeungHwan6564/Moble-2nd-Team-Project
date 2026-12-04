"""기존 MySQL 서비스·Pi와 분리된 신규 datadir/포트의 실제 SQL 통합 시험."""
import concurrent.futures
import copy
import ctypes
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import time
import urllib.error
import urllib.request
import uuid
import tempfile
import submission_api_checks as http

ROOT = Path(__file__).resolve().parents[1]
WORKSPACE = ROOT.parent
MYSQL_BIN = Path('C:/Program Files/MySQL/MySQL Server 8.2/bin')
PORT = 13317
API_PORT = 5020
URL = f'http://127.0.0.1:{API_PORT}'
http.URL = URL
CHECKS = 0


def short_path(path):
    buffer = ctypes.create_unicode_buffer(32768)
    if not ctypes.windll.kernel32.GetShortPathNameW(str(path), buffer, len(buffer)):
        raise RuntimeError('MySQL 시험용 짧은 경로 확인 실패')
    return Path(buffer.value).as_posix()

def check(ok, name):
    global CHECKS
    if not ok:
        raise AssertionError(name)
    CHECKS += 1

def get(path):
    with urllib.request.urlopen(URL + path, timeout=10) as response:
        return response.status, response.headers, response.read()


def main():
    for port in [PORT, API_PORT]:
        with socket.socket() as s:
            s.bind(('127.0.0.1', port))
    if not (MYSQL_BIN/'mysqld.exe').is_file() or not http.DLL.is_file():
        raise SystemExit('로컬 MySQL 실행 파일과 Release API 빌드가 필요합니다.')
    tests = Path(tempfile.mkdtemp(prefix='unknown34_'))
    folder = tests/('mysql-integration-' + uuid.uuid4().hex)
    folder.mkdir(parents=True, mode=0o777)
    data = folder/'data'
    data.mkdir(mode=0o777)
    # 한글 경로를 명령 인자로 보내지 않고 시험 작업 디렉터리 기준 상대 경로를 사용한다.
    mysql_folder = '.'
    mysql_data = './data'
    mysql_base = short_path(MYSQL_BIN.parent)
    images = folder/'images'
    mysql_process = None
    api = None
    logs = []
    def sql(statement, user='root'):
        result = subprocess.run([str(MYSQL_BIN/'mysql.exe'), '--no-defaults', '--host=127.0.0.1',
            f'--port={PORT}', f'--user={user}', '--password=', '--batch', '--skip-column-names',
            '--default-character-set=utf8mb4'], input=statement, text=True, encoding='utf-8',
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=15)
        if result.returncode:
            raise RuntimeError('시험 MySQL SQL 실패: ' + result.stderr[-1500:])
        return result.stdout.strip()
    def stop_api():
        nonlocal api
        if api is not None:
            api.terminate()
            try: api.wait(timeout=10)
            except subprocess.TimeoutExpired: api.kill(); api.wait(timeout=5)
            api = None
    def start_api(user='root', quality=False, auto=False):
        nonlocal api
        stop_api()
        env = {k:v for k,v in os.environ.items() if not k.lower().startswith(('connectionstrings', 'mfcdemo', 'inspectionstorage', 'inspectionimages', 'qualitymonitoring', 'aspnetcore_', 'dotnet_'))}
        env.update(DOTNET_CLI_HOME=str(ROOT/'build/dotnet_home'), DOTNET_ENVIRONMENT='Production')
        log = open(folder/f'api-{len(logs)}.log','w',encoding='utf-8');logs.append(log)
        connection=f'Server=127.0.0.1;Port={PORT};Database=component_inspection;UserID={user};Password=;Pooling=true;SslMode=None;'
        quality_args = ['--QualityMonitoring:Enabled='+str(quality).lower(),
            '--QualityMonitoring:AutoEvaluate='+str(auto).lower(), '--QualityMonitoring:EvaluationIntervalSeconds=1',
            '--QualityMonitoring:WindowMinutes=60', '--QualityMonitoring:MinimumCount=100',
            '--QualityMonitoring:WarningPercent=3', '--QualityMonitoring:InspectionRequestPercent=5',
            '--QualityMonitoring:PolicyStatus=TEMPORARY']
        api = subprocess.Popen(['dotnet',str(http.DLL),'--urls',URL,
            '--InspectionStorage:Enabled=true',f'--InspectionImages:RootPath={images}',
            f'--ConnectionStrings:InspectionDb={connection}', *quality_args], cwd=folder,env=env,stdout=log,stderr=subprocess.STDOUT)
        for _ in range(150):
            if api.poll() is not None: raise RuntimeError('시험 API 시작 실패')
            try:
                get('/api/v1/health');return
            except (OSError, urllib.error.URLError): time.sleep(.1)
        raise RuntimeError('시험 API 시작 시간 초과')
    def counts():
        return sql('SELECT (SELECT COUNT(*) FROM component_inspection.passages),'
            '(SELECT COUNT(*) FROM component_inspection.inspection_results),'
            '(SELECT COUNT(*) FROM component_inspection.defect_details);')
    def new_meta(module=False):
        meta=http.fixture(module)
        meta['bundle']['inspection_id']=uuid.uuid4().hex
        meta['bundle']['request_id']=uuid.uuid4().hex
        return meta
    def save(meta, files):
        return http.post(meta, files, endpoint='')
    def api_json(method,path,body=None):
        payload = None if method=='GET' else (b'' if body is None else json.dumps(body,ensure_ascii=False).encode())
        request=urllib.request.Request(URL+path,payload,{'Content-Type':'application/json'},method=method)
        try: response=urllib.request.urlopen(request,timeout=10)
        except urllib.error.HTTPError as error: response=error
        with response: return response.status,json.load(response)
    try:
        print('신규 임시 MySQL 데이터 디렉터리 초기화',flush=True)
        init=subprocess.run([str(MYSQL_BIN/'mysqld.exe'),'--no-defaults','--initialize-insecure',
            f'--basedir={mysql_base}',f'--datadir={mysql_data}',
            f'--log-error={mysql_folder}/mysql-init.log'],cwd=folder,capture_output=True,text=True,timeout=60)
        if init.returncode: raise RuntimeError('임시 MySQL 초기화 실패')
        log=open(folder/'mysql-console.log','w',encoding='utf-8');logs.append(log)
        mysql_process=subprocess.Popen([str(MYSQL_BIN/'mysqld.exe'),'--no-defaults',
            f'--basedir={mysql_base}',f'--datadir={mysql_data}',
            f'--port={PORT}','--bind-address=127.0.0.1','--mysqlx=OFF','--skip-log-bin',
            '--innodb-buffer-pool-size=64M','--performance-schema=OFF',
            f'--log-error={mysql_folder}/mysql.log'],cwd=folder,stdout=log,stderr=subprocess.STDOUT)
        for _ in range(200):
            if mysql_process.poll() is not None: raise RuntimeError('시험 MySQL 시작 실패')
            try:
                identity=sql('SELECT @@port,HEX(@@datadir);')
                if identity:break
            except (RuntimeError, subprocess.TimeoutExpired): time.sleep(.15)
        else:raise RuntimeError('시험 MySQL 준비 시간 초과')
        actual_port, path_hex=identity.split('\t')
        actual_path=bytes.fromhex(path_hex).decode('mbcs')
        resolved=Path(actual_path)
        if not resolved.is_absolute(): resolved=folder/resolved
        if int(actual_port)!=PORT or resolved.resolve()!=data.resolve():
            raise RuntimeError(f'시험 데이터 경로 확인 실패: {actual_path!r} / {data}')
        check(True,'시험 인스턴스 식별')
        print('MySQL '+sql('SELECT VERSION();')+' / 기존 데이터와 분리 확인',flush=True)
        sql((WORKSPACE/'database/schema.sql').read_text(encoding='utf-8-sig'))
        sql("""INSERT INTO component_inspection.work_orders
            (name,started_at,created_at,request_id,payload_hash,status) VALUES
            ('시험 작업',UTC_TIMESTAMP(6),UTC_TIMESTAMP(6),'test-work-running',REPEAT('a',64),'RUNNING'),
            ('종료 작업',UTC_TIMESTAMP(6),UTC_TIMESTAMP(6),'test-work-closed',REPEAT('b',64),'COMPLETED');""")
        start_api()
        # 실제 ONNX 검사 → C++ multipart → 새 전용 API/MySQL → 사진 조회.
        cv=Path(os.environ.get('OpenCvRoot','C:/opencv/build')).resolve()
        check((cv/'x64/vc16/bin/opencv_world4130.dll').is_file(),'명시한 시험용 OpenCV SDK 확인')
        env=dict(os.environ)
        env['PATH']=str(cv/'x64/vc16/bin')+os.pathsep+env['PATH']
        # 좁은 argv를 사용하는 C++ 콘솔 시험에 한글 경로를 넘기지 않는다.
        # 모델·두 시험 사진·설정만 ASCII 임시 폴더로 복사한다. 실제 촬영/원본 수정 없음.
        fixture=folder/'native_fixture'
        fixture_files=['integration/pc/config/yolo.yml','integration/pc/config/work_recipes.ini','integration/pc/assets/top_yolo_46fd595.onnx',
            'vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg',
            'vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg']
        for name in fixture_files:
            destination=fixture/name;destination.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(WORKSPACE.parent/name,destination)
        native=subprocess.run([str(WORKSPACE.parent/'build/pc/Release/pipeline_checks.exe'),
            str(fixture),URL+'/api/v1/inspection-submissions','--store-local'],cwd=folder,env=env,capture_output=True,timeout=90)
        (ROOT/'native_unknown34.log').write_bytes(native.stdout+native.stderr)
        check(native.returncode==0,'실제 ONNX C++ 검사/UNKNOWN multipart 저장')
        native_unknown=sql("SELECT COUNT(*) FROM component_inspection.passages WHERE component_type='UNKNOWN' AND final_judgment='UNDECIDABLE';")
        check(native_unknown=='1','실제 C++ UNKNOWN 회차 저장')
        # 실제 MFC 메모리 통신 → 검사 → 같은 PNG 저장 → 특정/최신 회차 사진 조회.
        sql("UPDATE component_inspection.work_orders SET recipe_version='MIXED_AUTO@qualified-v2' WHERE id=1;")
        native_mfc=subprocess.run([str(WORKSPACE.parent/'build/pc-tests/mfc_pipeline_checks.exe'),str(fixture),URL+'/api/v1/inspection-submissions'],cwd=folder,env=env,capture_output=True,timeout=90)
        (ROOT/'combined_mfc_http234.log').write_bytes(native_mfc.stdout+native_mfc.stderr)
        check(native_mfc.returncode==0,'실제 MFC 검사·저장·최신/과거 PNG 조회')
        # 2번의 실제 렌더러 PNG도 저장 후 바이트 단위로 조회 확인한다.
        transfer=folder/'transfer'
        render=subprocess.run([str(WORKSPACE.parent/'build/pc/Release/transfer_image_checks.exe'),str(fixture),str(transfer)],cwd=folder,env=env,capture_output=True,timeout=60)
        (ROOT/'combined_transfer234.log').write_bytes(render.stdout+render.stderr)
        check(render.returncode==0,'4:3 확대/핀 번호/정상·누락 색상·표시/전송 일치 시험')
        image_meta=new_meta()
        image_meta['bundle']['cameras'][1].update(status='DEFECT',defects=[dict(defect_type='MCP_PIN_MISSING',pin_number=7)])
        image_meta['bundle']['cameras'][2].update(status='HOLD',reason='Numbering ambiguous')
        rendered_files=[('top_image',(transfer/'TOP-synthetic.png').read_bytes()),('left_image',(transfer/'LEFT-synthetic.png').read_bytes()),('right_image',(transfer/'RIGHT-ambiguous.png').read_bytes())]
        status,rendered=save(image_meta,rendered_files)
        check(status==201 and rendered['final_judgment']=='DEFECT','핀 검출 PNG와 DEFECT/HOLD 원문 함께 저장')
        rendered_view=api_json('GET',f"/api/v1/mfc/inspections/{rendered['passage_id']}")[1]
        for camera,(_,expected) in zip(rendered_view['cameras'],rendered_files):
            check(get(camera['image_url'])[2]==expected,'4:3/핀 검출 PNG가 서버 조회에서도 동일')
        meta=new_meta(True)
        meta['bundle']['component_type']='UNKNOWN'
        meta['bundle']['cameras'][0].update(status='HOLD',reason='Product not recognized')
        files=[('top_image',http.png())]
        status,body=save(meta,files)
        check(status==201 and body['final_judgment']=='HOLD','UNKNOWN HOLD 실제 SQL 저장')
        pid=body['passage_id']
        check(sql(f"SELECT component_type,final_judgment FROM component_inspection.passages WHERE id={pid};")=='UNKNOWN\tUNDECIDABLE','DB 원시 제품/판정 분리')
        check(sql(f"SELECT COUNT(*) FROM component_inspection.inspection_results WHERE passage_id={pid};")=='1','TOP만 저장, 미촬영 측면 행 생성 안 함')
        status,shown=api_json('GET',f'/api/v1/mfc/inspections/{pid}')
        check(status==200 and shown['execution_status']=='COMPLETED' and shown['final_judgment']=='HOLD','UNKNOWN 회차 상세 완료/보류')
        check([c['status'] for c in shown['cameras']]==['HOLD','NOT_REQUIRED','NOT_REQUIRED'],'미인식 TOP-only 채널 구성')
        check(get(shown['cameras'][0]['image_url'])[2]==http.png(),'서버 저장 UNKNOWN PNG 실제 다운로드')
        check(save(meta,files)[1]['passage_id']==pid,'보류 동일 ID 재전송 회차 유지')
        changed=copy.deepcopy(meta);changed['bundle']['cameras'][0]['reason']='Different original'
        check(save(changed,files)[0]==409,'보류 원문 변경 충돌 유지')
        invalid=new_meta(True);invalid['bundle']['component_type']='UNKNOWN'
        check(save(invalid,files)[0]==400,'UNKNOWN PASS 거부')
        invalid['bundle']['cameras'][0].update(status='HOLD',reason='Not identified')
        invalid['bundle']['cameras'][1].update(status='PASS',criteria_version='v1',inspected_at='2026-10-21T01:00:00Z')
        check(save(invalid,files)[0]==400,'미인식의 가짜 측면 판정 거부')
        invalid=copy.deepcopy(meta);invalid['bundle']['inspection_id']=uuid.uuid4().hex;invalid['bundle']['request_id']=uuid.uuid4().hex;invalid['work_order_id']=2
        check(save(invalid,files)[0]==422,'보류도 종료 작업 저장 거부')
        latest=api_json('GET','/api/v1/mfc/inspections/latest')[1]
        check(latest['passage_id']==pid and latest['component_type']=='UNKNOWN','최신 검사에서 미인식 보류 조회')
        recent=api_json('GET','/api/v1/mfc/inspections/recent?limit=50')[1]
        check(recent['items'][0]['passage_id']==pid and recent['items'][0]['final_judgment']=='HOLD','최근50건에 보류 포함')
        from urllib.parse import urlencode
        q=urlencode(dict(from_date='2026-10-21',to_date='2026-10-21',component_type='UNKNOWN'))
        history=api_json('GET','/api/v1/passages?'+q)[1]
        check(history['items'][0]['passage_id']==pid and history['items'][0]['images'][0]['image_url'],'보류 이력/사진 경로')
        stats=api_json('GET','/api/v1/statistics/inspections?'+q)[1]
        check(stats['counts']['hold_count']>=1 and stats['components'][0]['component_type']=='UNKNOWN','보류 수량 집계, 불량률 분모와 분리')
        start_api()
        check(save(meta,files)[1]['passage_id']==pid,'서버 재시작 후 보류 중복 방지')
        print(f'UNKNOWN 실제 MySQL/C++ 통합 검증: {CHECKS}건 통과',flush=True)
    except Exception:
        for log in logs:log.flush()
        for log_path in folder.glob('*.log'):
            text=log_path.read_text(encoding='utf-8',errors='replace')
            if 'ERROR' in text or 'fail:' in text or 'MySQL 실패' in text:
                print(log_path.name+': '+text[-2500:])
        raise
    finally:
        stop_api()
        if mysql_process is not None and mysql_process.poll() is None:
            try:
                subprocess.run([str(MYSQL_BIN/'mysqladmin.exe'),'--no-defaults','--host=127.0.0.1',f'--port={PORT}','--user=root','--password=','shutdown'],capture_output=True,timeout=10)
                mysql_process.wait(timeout=15)
            except (subprocess.TimeoutExpired, OSError):
                mysql_process.terminate();mysql_process.wait(timeout=10)
        for log in logs:log.close()
        if folder.resolve().parent!=tests.resolve():raise RuntimeError('시험 정리 경로 범위 오류')
        shutil.rmtree(folder)
        print('자체 시험 API·MySQL 종료 및 임시 데이터·경로 정리 완료',flush=True)

if __name__=='__main__':main()
