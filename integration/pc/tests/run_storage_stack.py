"""별도 로컬 MySQL/API에서 실제 C++ 전송과 Flask 조회를 검증한다. Pi는 건드리지 않는다."""
from pathlib import Path
import datetime
import json
import os
import socket
import subprocess
import sys
import time
import urllib.request
import uuid

ROOT=Path(__file__).resolve().parents[3]
MYSQL=Path('C:/Program Files/MySQL/MySQL Server 8.2/bin')
MYSQL_PORT=13327
API_PORT=5021
API=f'http://127.0.0.1:{API_PORT}'
OUT=ROOT/'build'/'stack-fixtures'/uuid.uuid4().hex
DATA=OUT/'data'
DLL=ROOT/'server/api/build/bin/Release/net8.0/Manufacturing.Server.dll'

def sql(statement):
    p=subprocess.run([str(MYSQL/'mysql.exe'),'--no-defaults','--host=127.0.0.1',f'--port={MYSQL_PORT}',
        '--user=root','--password=','--batch','--skip-column-names','--default-character-set=utf8mb4'],
        input=statement,text=True,encoding='utf-8',capture_output=True,timeout=15)
    if p.returncode:raise RuntimeError('시험 SQL 실패: '+p.stderr[-600:])
    return p.stdout.strip()

def get(path):
    with urllib.request.urlopen(API+path,timeout=5) as r:return json.load(r)

def main():
    global MYSQL_PORT,API_PORT,API
    # 실행 중인 서버나 직전 시험의 종료 포트와 충돌하지 않는 전용 포트 선택.
    with socket.socket() as mysql_reservation,socket.socket() as api_reservation:
        mysql_reservation.bind(('127.0.0.1',0));api_reservation.bind(('127.0.0.1',0))
        MYSQL_PORT=mysql_reservation.getsockname()[1];API_PORT=api_reservation.getsockname()[1]
    API=f'http://127.0.0.1:{API_PORT}'
    assert MYSQL.joinpath('mysqld.exe').is_file() and DLL.is_file()
    DATA.mkdir(parents=True)
    processes=[];handles=[];checks=0;ids=[];db=None;cleanup_ok=False
    try:
        init=subprocess.run([str(MYSQL/'mysqld.exe'),'--no-defaults','--initialize-insecure',
            '--basedir='+str(MYSQL.parent),'--datadir='+str(DATA),'--log-error='+str(OUT/'mysql-init.log')],
            cwd=OUT,capture_output=True,timeout=90)
        assert init.returncode==0,'시험 MySQL 초기화 실패'
        mysql_log=open(OUT/'mysql.log','w',encoding='utf-8');handles.append(mysql_log)
        db=subprocess.Popen([str(MYSQL/'mysqld.exe'),'--no-defaults','--basedir='+str(MYSQL.parent),
            '--datadir='+str(DATA),f'--port={MYSQL_PORT}','--bind-address=127.0.0.1','--mysqlx=OFF',
            '--skip-log-bin','--innodb-buffer-pool-size=64M','--performance-schema=OFF'],cwd=OUT,stdout=mysql_log,stderr=subprocess.STDOUT)
        processes.append(db)
        for _ in range(200):
            if db.poll() is not None:raise RuntimeError('시험 MySQL 종료됨')
            try:
                actual_port,data_hex=sql('SELECT @@port,HEX(@@datadir);').split('\t')
                actual=Path(bytes.fromhex(data_hex).decode('mbcs'))
                assert int(actual_port)==MYSQL_PORT and actual.resolve()==DATA.resolve()
                break
            except (RuntimeError,subprocess.TimeoutExpired):time.sleep(.1)
        else:raise RuntimeError('시험 DB 준비 시간 초과')
        checks+=1
        sql((ROOT/'server/database/schema.sql').read_text(encoding='utf-8-sig'))
        env={k:v for k,v in os.environ.items() if not k.lower().startswith(('connectionstrings','mfcdemo','inspectionstorage','inspectionimages','qualitymonitoring','aspnetcore_','dotnet_'))}
        env['DOTNET_ENVIRONMENT']='Production'
        api_log=open(OUT/'api.log','w',encoding='utf-8');handles.append(api_log)
        connection=f'Server=127.0.0.1;Port={MYSQL_PORT};Database=component_inspection;UserID=root;Password=;SslMode=None;'
        latest_args=['--QualityMonitoring:Enabled=true','--QualityMonitoring:AutoEvaluate=false',
            '--QualityMonitoring:WindowMinutes=60','--QualityMonitoring:MinimumCount=100',
            '--QualityMonitoring:WarningPercent=3','--QualityMonitoring:InspectionRequestPercent=5',
            '--QualityMonitoring:PolicyStatus=TEMPORARY'] if '--latest-team' in sys.argv else []
        api=subprocess.Popen(['dotnet',str(DLL),'--urls',API,'--AllowedHosts=*','--InspectionStorage:Enabled=true',
            '--InspectionImages:RootPath='+str(OUT/'images'),'--ConnectionStrings:InspectionDb='+connection,*latest_args],
            cwd=OUT,env=env,stdout=api_log,stderr=subprocess.STDOUT)
        processes.append(api)
        for _ in range(150):
            if api.poll() is not None:raise RuntimeError('시험 API 종료됨')
            try:get('/api/v1/health');break
            except OSError:time.sleep(.1)
        else:raise RuntimeError('시험 API 준비 시간 초과')
        request=urllib.request.Request(API+'/api/v1/work-orders/start',json.dumps({'request_id':uuid.uuid4().hex,'name':'독립 PC 혼합 통합 시험','recipe_version':'MIXED_AUTO@qualified-v2'}).encode(),{'Content-Type':'application/json'})
        with urllib.request.urlopen(request,timeout=5) as r:job=json.load(r)
        assert job['work_order']['work_order_id']==1;checks+=1
        binary=ROOT/'build/pc/Release/pipeline_checks.exe'
        run=subprocess.run([str(binary),str(ROOT),API+'/api/v1/inspection-submissions','--store-local'],cwd=ROOT,capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=90)
        (OUT/'native-output.txt').write_text(run.stdout+'\n'+run.stderr,encoding='utf-8')
        print(run.stdout,flush=True)
        assert run.returncode==0,'C++ 저장/재전송 시험 실패';checks+=1
        mfc_test=ROOT/'build/pc-tests/mfc_pipeline_checks.exe'
        assert mfc_test.is_file(),'먼저 tests/run_mfc_checks.cmd로 MFC 모의 시험을 빌드해야 함'
        mfc_run=subprocess.run([str(mfc_test),str(ROOT),API+'/api/v1/inspection-submissions'],cwd=ROOT,
            capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=90,
            env={**os.environ,'PATH':str(Path('C:/opencv/build/x64/vc16/bin'))+os.pathsep+os.environ['PATH']})
        (OUT/'mfc-output.txt').write_text(mfc_run.stdout+'\n'+mfc_run.stderr,encoding='utf-8')
        print(mfc_run.stdout,flush=True)
        assert mfc_run.returncode==0,'MFC 모의 요청→비전→실제 로컬 API 저장 실패';checks+=1
        mfc_id=int((ROOT/'build/pc-fixtures/mfc-receipt.txt').read_text().strip())
        # 최신 Flask 원본을 그대로 사용하고, 이 시험 API만 주입한다.
        sys.path.insert(0,str(ROOT/'server/flask_app'))
        from app import create_app
        app=create_app({'TESTING':True,'API_BASE_URL':API,'SERVER_PORT':'5022','UI_PREVIEW_ENABLED':False})
        client=app.test_client()
        for line in (ROOT/'build/pc-fixtures/receipts.txt').read_text().splitlines():
            product,passage,inspection=line.split();ids.append(int(passage))
            raw=get('/api/v1/passages/'+passage)
            mfc=get('/api/v1/mfc/inspections/'+passage)
            raw_product='CAMERA_MODULE' if raw['component_type']=='RASPBERRY_PI_CAMERA_MODULE' else raw['component_type']
            assert raw_product==product and mfc['passage_id']==int(passage);checks+=1
            assert client.get('/inspections/'+passage).status_code==200;checks+=1
            web=client.get('/api/dashboard/passages/'+passage)
            assert web.status_code==200,web.data[:400]
            data=web.get_json()
            assert data['data']['passage']['passage_id']==int(passage) and data['data']['display']['component_type']==product,data
            checks+=1
            for camera in mfc['cameras']:
                if camera['status']=='NOT_REQUIRED':continue
                with urllib.request.urlopen(API+camera['image_url'],timeout=5) as image:
                    assert image.headers.get_content_type()=='image/png' and image.read().startswith(b'\x89PNG');checks+=1
                result_id=camera['image_url'].rsplit('/',1)[-1]
                assert client.get('/api/images/'+result_id).status_code==200;checks+=1
        assert sql('SELECT COUNT(*) FROM component_inspection.passages;')=='3';checks+=1
        # 카메라 모듈은 TOP 1행이고 비대상 SIDE를 실제 검사 행으로 만들지 않는다.
        assert sql('SELECT COUNT(*) FROM component_inspection.inspection_results;')=='7';checks+=1
        assert len(set(ids))==2;checks+=1
        assert client.get('/api/dashboard/passages/'+str(mfc_id)).status_code==200;checks+=1
        assert get('/api/v1/mfc/inspections/'+str(mfc_id))['component_type']=='MCP3008';checks+=1
        ids.append(mfc_id)
        mixed_result=None
        if '--mixed-auto' in sys.argv:
            exe=ROOT/'build/mixed-checks/mixed_auto_check.exe'
            mixed=subprocess.run([str(exe),str(ROOT),API],cwd=ROOT,capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=120,
                env={**os.environ,'PATH':str(Path('C:/opencv/build/x64/vc16/bin'))+os.pathsep+os.environ['PATH']})
            (OUT/'mixed-auto-output.txt').write_text(mixed.stdout+'\n'+mixed.stderr,encoding='utf-8')
            print(mixed.stdout,flush=True)
            assert mixed.returncode==0,'Mixed real API/DB test failed: '+mixed.stderr[-1000:]
            mixed_ids=[]
            for line in (ROOT/'build/mixed-fixtures/receipts.txt').read_text().splitlines():
                passage,inspection,product=line.split();mixed_ids.append(int(passage))
                row=get('/api/v1/passages/'+passage)
                assert row['work_order_id']==1
                expected='RASPBERRY_PI_CAMERA_MODULE' if product=='CAMERA_MODULE' else product
                assert row['component_type']==expected;checks+=1
                detail=get('/api/v1/mfc/inspections/'+passage)
                # Existing MFC API exposes passage:<DB id>, not the upload UUID.
                assert detail['component_type']==product and detail['inspection_id']=='passage:'+passage;checks+=1
                assert len(inspection)==32 and all(c in '0123456789abcdef' for c in inspection)
                assert sql(f'SELECT request_id FROM component_inspection.passages WHERE id={int(passage)};')==inspection;checks+=1
                assert client.get('/inspections/'+passage).status_code==200;checks+=1
                for camera in detail['cameras']:
                    if camera['status']=='NOT_REQUIRED':continue
                    result_id=camera['image_url'].rsplit('/',1)[-1]
                    assert client.get('/api/images/'+result_id).status_code==200;checks+=1
            assert len(mixed_ids)==len(set(mixed_ids))==4
            assert sql('SELECT COUNT(*) FROM component_inspection.passages;')=='7';checks+=1
            assert sql("SELECT recipe_version FROM component_inspection.work_orders WHERE id=1;")=='MIXED_AUTO@qualified-v2';checks+=1
            mixed_result={'work_order_id':1,'passage_ids':mixed_ids,'physical_hardware':False}
        final025_result=None
        if '--final025' in sys.argv:
            exe=ROOT/'build/final025-checks/final025_work_check.exe'
            assert exe.is_file(),'Build run_final025_checks.cmd first'
            work_run=subprocess.run([str(exe),str(ROOT),API],cwd=ROOT,capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=90,
                env={**os.environ,'PATH':str(Path('C:/opencv/build/x64/vc16/bin'))+os.pathsep+os.environ['PATH']})
            (OUT/'final025-output.txt').write_text(work_run.stdout+'\n'+work_run.stderr,encoding='utf-8')
            print(work_run.stdout,flush=True)
            assert work_run.returncode==0,'FINAL025 actual work binding failed: '+work_run.stderr[-1000:]
            final025_result=json.loads((ROOT/'build/pc-fixtures/final025-work-receipt.json').read_text())
            w=final025_result;pid=w['passage_id'];wid=w['work_order_id']
            assert int(sql(f'SELECT work_order_id FROM component_inspection.passages WHERE id={pid};'))==wid
            assert int(sql(f'SELECT COUNT(*) FROM component_inspection.inspection_results WHERE passage_id={pid};'))==3
            assert client.get('/inspections/'+str(pid)).status_code==200
            assert get('/api/v1/passages/'+str(pid))['work_order_id']==wid
            assert sql(f"SELECT status FROM component_inspection.work_orders WHERE id={wid};")=='COMPLETED'
            binding_path=ROOT/'build/final025-outbox/completed'/w['request_id']/'work_binding.json'
            binding=json.loads(binding_path.read_text(encoding='utf-8'))
            assert binding['work_order_id']==wid and binding['inspection_id']==w['inspection_id'] and binding['upload_request_id']==w['request_id']
            assert binding['mcu_session']=='F02_CASE' and int(binding['mcu_passage'])==1 and int(binding['top_request'])==1 and int(binding['final_request'])==2
            assert binding['local_recipe_token']=='MCP_TOP_SIDE@qualified-v2'
            final025_result['local_binding_checks']=3
            final025_result['sql_and_flask_checks']=5
            print('PASS 5 actual work->passage->3 images/Flask/finished SQL checks',flush=True)
            ui_env={**os.environ,'MOBLE_TEST_WORK_API':API}
            ui_exe=ROOT/'build/ui-check/Release/MfcUiIntegrationChecks.exe'
            ui=subprocess.run([str(ui_exe)],cwd=ROOT,env=ui_env,capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=30,
                creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
            assert ui.returncode==0,'Actual hidden work UI failed; see final025-ui-work-results.txt'
            ui_id=int((ROOT/'build/pc-fixtures/final025-ui-work-id.txt').read_text())
            assert sql(f"SELECT status FROM component_inspection.work_orders WHERE id={ui_id};")=='COMPLETED'
            final025_result['hidden_ui_work_order_id']=ui_id
            print((ROOT/'build/verification/final025-ui-work-results.txt').read_text(encoding='utf-8').splitlines()[-1],flush=True)

        latest_result=None
        if '--latest-team' in sys.argv:
            assert mixed_result is not None,'latest-team requires --mixed-auto'
            from latest_team_storage_checks import verify
            latest_result=verify(ROOT,API,client,sql,mixed_result['passage_ids'])
            print('PASS',latest_result['checks'],'latest history/statistics/CSV/quality/PNG checks',flush=True)
        receipt={'checks':checks,'passage_ids':ids,'native_returncode':run.returncode,'database':'isolated MySQL 8.2','api':API,'flask':'original app test_client','physical_hardware':False,'pi_writes':False}
        if latest_result is not None:receipt['latest_team']=latest_result
        if final025_result is not None:receipt['final025']=final025_result
        if mixed_result is not None:receipt['mixed_auto']=mixed_result
        (OUT/'result.json').write_text(json.dumps(receipt,indent=2),encoding='utf-8')
        print('PASS',checks,'native upload -> isolated API/MySQL -> Flask/image checks',flush=True)
        print('Evidence:',OUT,flush=True)
    finally:
        # Windows mysqld may leave its serving child alive after the launcher exits.
        # Shut down only our verified port/datadir before releasing owned handles.
        if db is not None:
            try:
                actual_port,data_hex=sql('SELECT @@port,HEX(@@datadir);').split('\t')
                actual=Path(bytes.fromhex(data_hex).decode('mbcs'))
                if int(actual_port)!=MYSQL_PORT or actual.resolve()!=DATA.resolve():
                    raise RuntimeError('시험 DB 종료 대상 불일치; 다른 DB에 종료 명령을 보내지 않음')
                shut=subprocess.run([str(MYSQL/'mysqladmin.exe'),'--no-defaults','--host=127.0.0.1',
                    f'--port={MYSQL_PORT}','--user=root','--password=','shutdown'],
                    capture_output=True,timeout=15)
                if shut.returncode:raise RuntimeError('검증된 시험 DB 정상 종료 실패')
            except (RuntimeError,subprocess.TimeoutExpired):
                with socket.socket() as probe:
                    if probe.connect_ex(('127.0.0.1',MYSQL_PORT))==0:
                        raise
        for process in reversed(processes):
            if process.poll() is None:
                process.terminate()
                try:process.wait(timeout=10)
                except subprocess.TimeoutExpired:process.kill();process.wait(timeout=5)
        for handle in handles:handle.close()
        with socket.socket() as probe:
            cleanup_ok=probe.connect_ex(('127.0.0.1',MYSQL_PORT))!=0
        if not cleanup_ok:raise RuntimeError('시험 DB 포트가 남아 있음; 종료 근거 확인 필요')
        result_file=OUT/'result.json'
        if result_file.is_file():
            result=json.loads(result_file.read_text(encoding='utf-8'))
            result['cleanup']={'mysql_port_closed':True,'owned_processes_exited':all(p.poll() is not None for p in processes)}
            result_file.write_text(json.dumps(result,indent=2),encoding='utf-8')
        print('CLEANUP: verified fixture DB port closed; owned processes exited',flush=True)

if __name__=='__main__':main()
