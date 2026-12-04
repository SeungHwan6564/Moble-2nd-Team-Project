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
    tests = ROOT/'build/tests'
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
        import recent_mysql_checks
        recent_mysql_checks.run(sql, start_api, api_json, check, get)
        files=[(r+'_image',http.png()) for r in ['top','left','right']]
        meta=new_meta()
        meta['bundle']['cameras'][1].update(status='DEFECT',defects=[
            dict(defect_type='MCP_PIN_MISSING',pin_number=3),dict(defect_type='MCP_PIN_MISSING',pin_number=6)])
        status, body=save(meta,files)
        if status!=201: print('첫 저장 응답:', status, body, flush=True)
        check(status==201 and body['saved'] and body['code']=='SAVED','실제 SQL 최초 저장')
        passage=body['passage_id']
        check(counts()=='1\t3\t2','검사 회차1·결과3·상세2')
        check(sql(f'SELECT final_judgment FROM component_inspection.passages WHERE id={passage};')=='NG','최종 NG')
        _,_,payload=get(f'/api/v1/mfc/inspections/{passage}')
        view=json.loads(payload)
        check(view['data_source']=='DATABASE' and view['final_judgment']=='DEFECT','MFC 실제 SQL 조회')
        left=next(c for c in view['cameras'] if c['camera_role']=='LEFT')
        check(left['missing_pin_numbers']==[3,6] and left['defect_codes']==['MCP_PIN_MISSING'],'핀 상세 조회 대응')
        for camera in view['cameras']:
            _,headers,image=get(camera['image_url'])
            check(headers['Content-Type'].startswith('image/png') and image==http.png(),'저장 PNG 실제 API 다운로드')
        status,again=save(meta,files)
        check(status==200 and again['code']=='ALREADY_SAVED' and again['passage_id']==passage and counts()=='1\t3\t2','동일 요청 중복 저장 방지')
        reordered=copy.deepcopy(meta);reordered['bundle']['cameras'].reverse()
        reordered['bundle']['cameras'][1]['defects'].reverse()
        check(save(reordered,list(reversed(files)))[0]==200,'순서가 다른 동일 내용 재전송')
        conflict=copy.deepcopy(meta);conflict['bundle']['request_id']=uuid.uuid4().hex
        check(save(conflict,files)[0]==409,'제품 ID 중복·다른 요청 충돌')
        conflict=copy.deepcopy(meta);conflict['bundle']['inspection_id']=uuid.uuid4().hex
        check(save(conflict,files)[0]==409,'요청 ID 중복·다른 제품 충돌')
        check(save(meta,[('top_image',http.png(11)),*files[1:]])[0]==409,'같은 ID 이미지 변경 충돌')
        # 저장된 이미지가 유실되면 같은 자료 재전송으로 복구.
        image_path=sql(f"SELECT image_path FROM component_inspection.inspection_results WHERE passage_id={passage} AND position='LEFT';")
        local_image=images/image_path
        if not local_image.resolve().is_relative_to(images.resolve()):raise RuntimeError('시험 파일 범위 오류')
        local_image.unlink()
        check(save(meta,files)[0]==200 and local_image.read_bytes()==http.png(),'중복 재전송 이미지 복구')
        module=new_meta(True)
        status,module_body=save(module,[('top_image',http.png())])
        check(status==201 and counts()=='2\t4\t2','카메라 모듈은 TOP 결과만 저장')
        module_view=json.loads(get(f'/api/v1/mfc/inspections/{module_body["passage_id"]}')[2])
        check([c['status'] for c in module_view['cameras']]==['PASS','NOT_REQUIRED','NOT_REQUIRED'],'모듈 MFC 조회 규칙')
        closed=new_meta();closed['work_order_id']=2
        check(save(closed,files)[0]==422,'종료 작업 저장 거부')
        closed['work_order_id']=999
        check(save(closed,files)[0]==422,'없는 작업 저장 거부')
        before=counts()
        sql("""CREATE TRIGGER component_inspection.reject_test_right BEFORE INSERT ON component_inspection.inspection_results
            FOR EACH ROW SET NEW.position=IF(NEW.position='RIGHT','INVALID',NEW.position);""")
        failed=new_meta()
        check(save(failed,files)[0]==503 and counts()==before,'중간 SQL 실패 전체 롤백')
        sql('DROP TRIGGER component_inspection.reject_test_right;')
        status,restored=save(failed,files)
        check(status==201 and restored['saved'],'롤백 후 같은 요청·잔여 파일 재사용')
        # 성공 응답을 받지 못했다고 가정하고 API 자체를 재시작한 뒤 같은 요청 전송.
        start_api()
        check(save(failed,files)[1]['passage_id']==restored['passage_id'],'API 재시작 후 영속 중복 방지')
        parallel=new_meta()
        before=int(sql('SELECT COUNT(*) FROM component_inspection.passages;'))
        with concurrent.futures.ThreadPoolExecutor(max_workers=5) as executor:
            results=list(executor.map(lambda _:save(parallel,files),range(5)))
        check(sum(s==201 for s,_ in results)==1 and sum(s==200 for s,_ in results)==4,'동시 실제 SQL 저장 직렬화')
        check(int(sql('SELECT COUNT(*) FROM component_inspection.passages;'))==before+1,'동시 요청 DB 회차1건')
        # 파일을 의도적으로 손상하면 기존 내용 덮어쓰기·거짓 성공을 막는다.
        data_before=local_image.read_bytes();local_image.write_bytes(b'changed')
        check(save(meta,files)[1]['code']=='IMAGE_STORAGE_CONFLICT','기존 이미지 손상 탐지')
        check(local_image.read_bytes()==b'changed','손상 파일 덮어쓰기 금지')
        local_image.write_bytes(data_before)
        # 작업 관리 API와 기존 검사 저장의 연결을 같은 실제 임시 DB에서 검증한다.
        def start_body():return dict(request_id=uuid.uuid4().hex,name='MCP 시험 작업',recipe_version='recipe-v1')
        check(api_json('GET','/api/v1/work-orders/current')[1]['work_order_id']==1,'기존 진행 작업 조회')
        check(api_json('POST','/api/v1/work-orders/start',start_body())[1]['code']=='WORK_ORDER_ALREADY_RUNNING','기존 작업 중 새 작업 생성 차단')
        finish=api_json('POST','/api/v1/work-orders/1/finish')
        check(finish[0]==200 and finish[1]['code']=='FINISHED','기존 작업 종료')
        repeat=api_json('POST','/api/v1/work-orders/1/finish')
        check(repeat[1]['code']=='ALREADY_FINISHED' and repeat[1]['work_order']['ended_at']==finish[1]['work_order']['ended_at'],'종료 재전송·시각 유지')
        check(api_json('GET','/api/v1/work-orders/current')[1]['code']=='NO_RUNNING_WORK_ORDER','진행 작업 없음')
        check(save(meta,files)[1]['code']=='ALREADY_SAVED','작업 종료 후 기존 저장 요청 재전송')
        check(save(new_meta(),files)[0]==422,'작업 종료 후 새로운 검사 저장 거부')
        new_start=start_body()
        created=api_json('POST','/api/v1/work-orders/start',new_start)
        check(created[0]==201 and created[1]['code']=='STARTED' and created[1]['work_order']['status']=='RUNNING','작업 생성·시작')
        work_id=created[1]['work_order']['work_order_id']
        detail=api_json('GET',f'/api/v1/work-orders/{work_id}')
        check(detail[0]==200 and detail[1]['started_at']==created[1]['work_order']['started_at'],'생성 시각 DB 정밀도 일치')
        check(api_json('GET','/api/v1/work-orders/current')[1]['work_order_id']==work_id,'새 작업 현재 조회')
        replay=api_json('POST','/api/v1/work-orders/start',new_start)
        check(replay[0]==200 and replay[1]['code']=='ALREADY_STARTED' and replay[1]['work_order']['work_order_id']==work_id,'같은 시작 요청 중복 생성 방지')
        changed=copy.deepcopy(new_start);changed['name']='다른 내용'
        check(api_json('POST','/api/v1/work-orders/start',changed)[1]['code']=='WORK_ORDER_REQUEST_CONFLICT','같은 시작ID 다른 내용 충돌')
        check(api_json('POST','/api/v1/work-orders/start',start_body())[1]['code']=='WORK_ORDER_ALREADY_RUNNING','새 시작ID 진행 작업 중복 차단')
        upload=new_meta();upload['work_order_id']=work_id
        check(save(upload,files)[0]==201,'API 생성 작업에 실제 검사 결과 저장')
        bad=start_body();bad['extra']=1
        check(api_json('POST','/api/v1/work-orders/start',bad)[0]==400,'미지원 시작 필드 거부')
        bad=start_body();bad['name']=' '
        check(api_json('POST','/api/v1/work-orders/start',bad)[0]==400,'빈 작업 이름 거부')
        bad=start_body();bad['request_id']='bad'
        check(api_json('POST','/api/v1/work-orders/start',bad)[0]==400,'잘못된 시작 요청 ID 거부')
        check(api_json('GET','/api/v1/work-orders/0')[0]==400,'작업ID 양수 검증')
        check(api_json('GET','/api/v1/work-orders/9999')[0]==404,'없는 작업 상세')
        check(api_json('POST','/api/v1/work-orders/9999/finish')[0]==404,'없는 작업 종료')
        api_json('POST',f'/api/v1/work-orders/{work_id}/finish')
        replay=api_json('POST','/api/v1/work-orders/start',new_start)
        check(replay[1]['code']=='ALREADY_STARTED' and replay[1]['work_order']['status']=='COMPLETED','이전 시작 재전송으로 종료 작업 재개 금지')
        same=start_body()
        with concurrent.futures.ThreadPoolExecutor(max_workers=5) as executor:
            starts=list(executor.map(lambda _:api_json('POST','/api/v1/work-orders/start',same),range(5)))
        check(sum(s==201 for s,_ in starts)==1 and sum(s==200 for s,_ in starts)==4,'동시 동일 시작 요청 작업1건')
        same_id=starts[0][1]['work_order']['work_order_id']
        api_json('POST',f'/api/v1/work-orders/{same_id}/finish')
        with concurrent.futures.ThreadPoolExecutor(max_workers=5) as executor:
            starts=list(executor.map(lambda _:api_json('POST','/api/v1/work-orders/start',start_body()),range(5)))
        check(sum(s==201 for s,_ in starts)==1 and sum(s==409 for s,_ in starts)==4,'동시 서로 다른 시작 요청 작업1건')
        active=next(b['work_order']['work_order_id'] for s,b in starts if s==201)
        sql("""INSERT INTO component_inspection.work_orders(name,started_at,created_at,request_id,payload_hash,status)
            VALUES ('외부 다중 작업 시험',UTC_TIMESTAMP(6),UTC_TIMESTAMP(6),'legacy-extra-running',REPEAT('f',64),'RUNNING');""")
        check(api_json('GET','/api/v1/work-orders/current')[1]['code']=='MULTIPLE_RUNNING_WORK_ORDERS','외부 다중 작업 임의 선택 금지')
        extra_id=int(sql("SELECT id FROM component_inspection.work_orders WHERE request_id='legacy-extra-running';"))
        api_json('POST',f'/api/v1/work-orders/{extra_id}/finish')
        race=new_meta();race['work_order_id']=active
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as executor:
            saving=executor.submit(save,race,files)
            ending=executor.submit(api_json,'POST',f'/api/v1/work-orders/{active}/finish')
            saved_result=saving.result();end_result=ending.result()
        check(saved_result[0] in [201,422] and end_result[0]==200,'작업 종료·검사 저장 동시 처리 일관성')
        check(api_json('GET','/api/v1/work-orders/current')[0]==404,'최종 활성 작업 없음')
        start_api()
        after_restart=api_json('POST','/api/v1/work-orders/start',same)
        check(after_restart[1]['code']=='ALREADY_STARTED' and after_restart[1]['work_order']['work_order_id']==same_id,'API 재시작 후 작업 시작 중복 방지')
        if '--quality' in __import__('sys').argv:
            import quality_mysql_checks
            quality_mysql_checks.run(sql, start_api, api_json, check)
        if '--history' in __import__('sys').argv:
            import history_mysql_checks
            history_mysql_checks.run(sql, api_json, check, URL)
        if '--statistics' in __import__('sys').argv:
            import statistics_mysql_checks
            statistics_mysql_checks.run(sql, start_api, api_json, check)
        import mixed_judgment_mysql_checks
        mixed_judgment_mysql_checks.run(sql, start_api, api_json, check, new_meta, save, files, get)
        print(f'실제 임시 MySQL 통합 검증: {CHECKS}건 통과',flush=True)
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
