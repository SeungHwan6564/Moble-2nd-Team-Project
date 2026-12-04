"""최신 외부 서버와 실제 MFC/C++ 연결 시험. 신규 loopback MySQL만 사용한다.

운영 설정/COM/카메라를 읽지 않는다. API 소스는 수정하지 않고 명시한 DLL만 실행한다.
"""
from pathlib import Path
import argparse
import ctypes
import hashlib
import json
import os
import socket
import subprocess
import sys
import time
import tempfile
import urllib.error
import urllib.request
import uuid

ROOT = Path(__file__).resolve().parents[3]
MYSQL = Path('C:/Program Files/MySQL/MySQL Server 8.2/bin')
VC = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--workspace', type=Path, required=True)
    parser.add_argument('--opencv-root', type=Path, required=True)
    parser.add_argument('--mfc-pipeline', action='store_true', help='추가로 미리 빌드한 MFC 메모리 통신→비전→실제 API 시험 실행')
    parser.add_argument('--transfer-fixtures', type=Path, help='1600x1200 전송 PNG 시험 결과 폴더')
    parser.add_argument('--evidence-root', type=Path, help='선택 사항: 짧은 시험 보관 경로. 생략하면 Windows 임시 폴더 사용')
    args = parser.parse_args()
    workspace = args.workspace.resolve()
    api_root = workspace/'server/api' if (workspace/'server/api').is_dir() else workspace/'server'
    db_root = workspace/'server/database' if (workspace/'server/database').is_dir() else workspace/'database'
    dll = api_root/'build/bin/Release/net8.0/Manufacturing.Server.dll'
    assert dll.is_file() and (db_root/'schema.sql').is_file()
    sys.path.insert(0, str(api_root/'검증'))
    import submission_api_checks as fixtures
    # 깊게 내려받은 저장소에서는 중첩 UUID/영수증 임시 파일이 Win32 경로 제한을 넘을 수 있다.
    out = args.evidence_root.resolve()/uuid.uuid4().hex if args.evidence_root else Path(tempfile.mkdtemp(prefix='mh-'))
    out.mkdir(parents=True, exist_ok=True)
    (out/'data').mkdir()
    cv = args.opencv_root.resolve()
    app = ROOT/'mfc/ManufacturingHMI'
    # 모든 시험 실행 파일은 실제 운전 UI를 띄우지 않는 콘솔 프로그램이다.
    sources = [Path(__file__).with_name('server_handoff_checks.cpp')]+[
        app/'Communication'/name for name in ['CApiClient.cpp', 'CInspectionParser.cpp',
        'CRecentInspectionReader.cpp', 'CQualityParser.cpp']]
    script = out/'build.cmd'
    script.write_text(f'@echo off\ncall "{VC}" >nul\n'
        f'cl /nologo /std:c++17 /EHsc /MD /D_AFXDLL /DUNICODE /D_UNICODE /utf-8 /W4 '
        f'/I"{app}" /I"{ROOT}/integration/pc/include" /I"{cv}/include" '
        f'/Fe"{out}/server_handoff_checks.exe" '+ ' '.join(f'"{p}"' for p in sources)+
        f' /link "{ROOT}/build/pc/Release/pc_integration.lib" "{cv}/x64/vc16/lib/opencv_world4130.lib" '
        'winhttp.lib bcrypt.lib ole32.lib\nexit /b %errorlevel%\n', encoding='utf-8')
    env = {k.upper():v for k,v in os.environ.items()}
    env['PATH'] = str(cv/'x64/vc16/bin')+os.pathsep+env['PATH']
    build = subprocess.run(['cmd','/c',str(script)], cwd=out, env=env, capture_output=True, timeout=60)
    (out/'build.log').write_bytes(build.stdout+build.stderr)
    assert build.returncode == 0, (build.stdout+build.stderr).decode('utf-8','replace')[-4000:]
    with socket.socket() as s, socket.socket() as t:
        s.bind(('127.0.0.1',0));t.bind(('127.0.0.1',0))
        port, api_port = s.getsockname()[1], t.getsockname()[1]
    base = f'http://127.0.0.1:{api_port}'
    upload = base+'/api/v1/inspection-submissions'
    processes=[];handles=[];api=None;db=None;checks=[]
    def check(ok, name):
        assert ok, name
        checks.append(name);print('PASS',name,flush=True)
    def sql(text):
        r=subprocess.run([str(MYSQL/'mysql.exe'),'--no-defaults','--host=127.0.0.1',f'--port={port}',
            '--user=root','--password=','--batch','--skip-column-names','--default-character-set=utf8mb4'],
            input=text,text=True,encoding='utf-8',capture_output=True,timeout=15)
        if r.returncode:raise RuntimeError(r.stderr[-800:])
        return r.stdout.strip()
    def identity():
        actual, encoded=sql('SELECT @@port,HEX(@@datadir);').split('\t')
        folder=Path(bytes.fromhex(encoded).decode('mbcs'))
        if not folder.is_absolute():folder=out/folder
        assert int(actual)==port and folder.resolve()==(out/'data').resolve()
    def request(path, body=None):
        r=urllib.request.Request(base+path, None if body is None else json.dumps(body).encode(),
            {'Content-Type':'application/json'})
        with urllib.request.urlopen(r,timeout=10) as response:return json.load(response)
    def stop_api():
        nonlocal api
        if api is not None and api.poll() is None:
            api.terminate();api.wait(timeout=10)
    def start_api(storage=True, user='root'):
        nonlocal api
        stop_api()
        clean={k:v for k,v in os.environ.items() if not k.lower().startswith(('connectionstrings','mfcdemo',
            'inspectionstorage','inspectionimages','qualitymonitoring','aspnetcore_','dotnet_'))}
        clean.update(DOTNET_ENVIRONMENT='Production',DOTNET_CLI_HOME=str(api_root/'build/dotnet_home'))
        log=open(out/f'api-{len(handles)}.log','w',encoding='utf-8');handles.append(log)
        api=subprocess.Popen(['dotnet',str(dll),'--urls',base,
            '--InspectionStorage:Enabled='+str(storage).lower(),'--InspectionImages:RootPath='+str(out/'images'),
            f'--ConnectionStrings:InspectionDb=Server=127.0.0.1;Port={port};Database=component_inspection;UserID={user};Password=;SslMode=None;',
            '--QualityMonitoring:Enabled=true','--QualityMonitoring:AutoEvaluate=false',
            '--QualityMonitoring:WindowMinutes=60','--QualityMonitoring:MinimumCount=100',
            '--QualityMonitoring:WarningPercent=3','--QualityMonitoring:InspectionRequestPercent=5',
            '--QualityMonitoring:PolicyStatus=TEMPORARY'],
            cwd=out,env=clean,stdout=log,stderr=subprocess.STDOUT)
        processes.append(api)
        for _ in range(150):
            if api.poll() is not None:raise RuntimeError('Fixture API stopped')
            try:
                request('/api/v1/health')
                # health는 DB를 열지 않는다. 정상 사용자 시험은 SQL 연결도 준비한 뒤 MFC를 시작한다.
                if user=='root':request('/api/v1/database/health')
                return
            except OSError:time.sleep(.1)
        raise RuntimeError('Fixture API readiness timed out')
    def fixture(meta=None, images=None):
        folder=out/uuid.uuid4().hex;folder.mkdir()
        m=fixtures.fixture() if meta is None else json.loads(json.dumps(meta))
        if meta is None:
            m['bundle'].update(inspection_id=uuid.uuid4().hex,request_id=uuid.uuid4().hex)
            m['bundle']['cameras'][1].update(status='DEFECT',defects=[{'defect_type':'MCP_PIN_MISSING','pin_number':3}])
            m['bundle']['cameras'][2].update(status='HOLD',reason='fixture uncertain')
        metadata=json.dumps(m,separators=(',',':')).encode();boundary='test-'+uuid.uuid4().hex
        parts=[]
        def part(name,data,filename=None):
            head=f'--{boundary}\r\nContent-Disposition: form-data; name="{name}"'
            if filename:head+=f'; filename="{filename}"\r\nContent-Type: image/png'
            parts.append(head.encode()+b'\r\n\r\n'+data+b'\r\n')
        part('metadata',metadata)
        for role in ['top','left','right']:
            image=fixtures.png() if images is None else images[role].read_bytes()
            (folder/f'{role}_image.png').write_bytes(image)
            part(role+'_image',image,'image.png')
        (folder/'metadata.json').write_bytes(metadata)
        (folder/'boundary.txt').write_text(boundary)
        (folder/'request.bin').write_bytes(b''.join(parts)+f'--{boundary}--\r\n'.encode())
        return folder,m
    def native(mode,folder,url=None,validate=False):
        if url is None:url=base if mode in ('read','ack') else upload
        if validate and url==upload:url+='/validate'
        run=subprocess.run([str(out/'server_handoff_checks.exe'),mode,str(folder),url,str(int(validate))],
            cwd=out,env=env,capture_output=True,timeout=15)
        with (out/'native.log').open('ab') as log:log.write(run.stdout+run.stderr)
        assert run.returncode==0,(run.stdout+run.stderr).decode('utf-8','replace')[-2000:]
        return json.loads((folder/'native-result.json').read_text())
    try:
        (out/'model.yml').write_bytes((ROOT/'integration/pc/config/yolo.yml').read_bytes())
        check(native('model',out)['model']=='YOLO26n-28aeacd-20261021','model identity loads under Korean project path')
        buffer=ctypes.create_unicode_buffer(32768)
        assert ctypes.windll.kernel32.GetShortPathNameW(str(MYSQL.parent),buffer,len(buffer))
        mysql_base=Path(buffer.value).as_posix()
        init=subprocess.run([str(MYSQL/'mysqld.exe'),'--no-defaults','--initialize-insecure',
            '--basedir='+mysql_base,'--datadir=./data','--log-error=./mysql-init.log'],cwd=out,capture_output=True,timeout=60)
        assert init.returncode==0,'Fixture MySQL initialize failed'
        log=open(out/'mysql-console.log','w');handles.append(log)
        db=subprocess.Popen([str(MYSQL/'mysqld.exe'),'--no-defaults','--basedir='+mysql_base,'--datadir=./data',
            f'--port={port}','--bind-address=127.0.0.1','--mysqlx=OFF','--skip-log-bin',
            '--innodb-buffer-pool-size=64M','--performance-schema=OFF','--log-error=./mysql.log'],
            cwd=out,stdout=log,stderr=subprocess.STDOUT);processes.append(db)
        for _ in range(150):
            try:identity();break
            except (RuntimeError,ValueError):time.sleep(.1)
        else:raise RuntimeError('Fixture DB readiness timed out')
        check(True,'isolated MySQL port/datadir verified')
        sql((db_root/'schema.sql').read_text(encoding='utf-8-sig'))
        sql("INSERT INTO component_inspection.work_orders(name,started_at,created_at,request_id,payload_hash,status) VALUES('handoff',UTC_TIMESTAMP(6),UTC_TIMESTAMP(6),'fixture-work',REPEAT('a',64),'RUNNING');")
        start_api(storage=False)
        check(native('read',out)=={'recent':0,'cards':3,'alerts':0},'actual empty recent and collecting quality parsed by MFC')
        f,m=fixture();rid=m['bundle']['request_id']
        check(native('persist',f)['retryable']==1,'503 retains original upload on disk')
        pending=f/'outbox/pending'/rid
        digest=hashlib.sha256((pending/'request.bin').read_bytes()).hexdigest()
        check(native('scheduled',f)['sent']==0,'retry backoff prevents immediate repeat')
        blocked=native('recover',f,url=upload+'/different')
        check(blocked['blocked']==1 and blocked['sent']==0 and blocked['review']==0,'destination mismatch blocks without sending or discarding')
        # 프로그램을 다시 실행해도 실제 bundle ID로 원래 자료임을 확인해야 한다.
        check(native('recover',f)['pending']==1 and not native('scheduled',f)['error'],'restart restores nested bundle identity instead of moving to review')
        start_api(user='missing_fixture_user')
        check(native('recover',f)['pending']==1,'real DB authentication failure remains retryable')
        start_api()
        recovered=native('recover',f)
        check(recovered['completed']==1 and recovered['saved']==1,'restart retries same request and commits actual DB save')
        pid=int(recovered['passage_id']);complete=f/'outbox/completed'/rid
        receipt=json.loads((complete/'server_receipt.json').read_text())
        check(receipt['code']=='SAVED' and receipt['final_judgment']=='DEFECT','DEFECT plus HOLD final result follows actual server DEFECT priority')
        check(hashlib.sha256((complete/'request.bin').read_bytes()).hexdigest()==digest,'request bytes unchanged across failures and restart')
        detail=request(f'/api/v1/mfc/inspections/{pid}')
        check([c['status'] for c in detail['cameras']]==['PASS','DEFECT','HOLD'],'individual camera HOLD remains preserved')
        for camera in detail['cameras']:
            with urllib.request.urlopen(base+camera['image_url']) as response:
                check(response.read()==fixtures.png(),'stored image API returns identical PNG')
        same,_=fixture(m);duplicate=native('persist',same)
        check(duplicate['saved']==1 and int(duplicate['passage_id'])==pid,'same IDs and same payload return stored passage')
        same_receipt=json.loads(next((same/'outbox/completed').glob('*/server_receipt.json')).read_text())
        check(same_receipt['code']=='ALREADY_SAVED' and sql('SELECT COUNT(*) FROM component_inspection.passages;')=='1','duplicate retry creates no new passage')
        changed=json.loads(json.dumps(m));changed['top_model_version']='conflicting-model'
        conflict,_=fixture(changed)
        check(native('persist',conflict)['saved']==0 and len(list((conflict/'outbox/review').iterdir()))==1,'409 differing payload goes to review without overwriting')
        valid,_=fixture();check(native('persist',valid,validate=True)['validated']==1,'validate-only is separated from completed saves')
        check(sql('SELECT COUNT(*) FROM component_inspection.passages;')=='1','validation and conflict make no extra DB rows')
        start_api(storage=False)
        corrupt,cm=fixture();native('persist',corrupt)
        binding=corrupt/'outbox/pending'/cm['bundle']['request_id']/'work_binding.json'
        audit=json.loads(binding.read_text());audit['work_order_id']=999;binding.write_text(json.dumps(audit))
        check(native('recover',corrupt)['review']==1,'changed work identity stops automatic resend')
        broken,bm=fixture();native('persist',broken)
        raw=broken/'outbox/pending'/bm['bundle']['request_id']/'request.bin';raw.write_bytes(raw.read_bytes()+b'changed')
        check(native('recover',broken)['review']==1,'changed request bytes stop automatic resend')
        start_api()
        if args.transfer_fixtures:
            images={role:args.transfer_fixtures/name for role,name in
                [('top','TOP-synthetic.png'),('left','LEFT-synthetic.png'),('right','RIGHT-ambiguous.png')]}
            meta=fixtures.fixture();meta['bundle'].update(inspection_id=uuid.uuid4().hex,request_id=uuid.uuid4().hex)
            meta['bundle']['cameras'][1].update(status='DEFECT',defects=[{'defect_type':'MCP_PIN_MISSING','pin_number':7}])
            meta['bundle']['cameras'][2].update(status='HOLD',reason='fixture numbering ambiguous')
            large,_=fixture(meta,images);receipt=native('persist',large)
            check(receipt['saved']==1,'actual C++ upload accepts three1600x1200 ROI PNGs with unchanged API')
            detail=request('/api/v1/mfc/inspections/'+receipt['passage_id'])
            for camera in detail['cameras']:
                with urllib.request.urlopen(base+camera['image_url']) as response:
                    check(response.read()==images[camera['camera_role'].lower()].read_bytes(),'stored1600x1200 transfer PNG remains byte-identical')
        # 100개씩의 합성 검사 자료로 세 알림과 최신 50건을 실제 API가 반환하게 한다.
        statements=[]
        for module in [False,True]:
            for i in range(100):
                key=('cam' if module else 'mcp')+str(i);bad=i<5
                component='RASPBERRY_PI_CAMERA_MODULE' if module else 'MCP3008'
                statements.append(f"INSERT INTO component_inspection.passages(work_order_id,component_type,created_at,final_judgment,finalization_source,request_id,payload_hash) VALUES(1,'{component}',UTC_TIMESTAMP(6),'{ 'NG' if bad else 'OK'}','VISION_PC','p-{key}',REPEAT('a',64));SET @p=LAST_INSERT_ID();")
                for role in (['TOP'] if module else ['TOP','LEFT','RIGHT']):
                    defect=bad and role!='RIGHT'
                    statements.append(f"INSERT INTO component_inspection.inspection_results(passage_id,position,inspection_item,judgment,criteria_version,source,inspected_at,received_at,request_id,payload_hash) VALUES(@p,'{role}','QUALITY_TEST','{'NG' if defect else 'OK'}','test','VISION_PC',UTC_TIMESTAMP(6),UTC_TIMESTAMP(6),'r-{key}-{role}',REPEAT('b',64));SET @r=LAST_INSERT_ID();")
                    if defect:
                        code=('LENS_MISSING' if module else 'LABEL_MISSING') if role=='TOP' else 'PIN_MISSING'
                        statements.append(f"INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type,pin_number) VALUES(@r,'{code}',{'3' if role=='LEFT' else 'NULL'});")
        sql(''.join(statements));request('/api/v1/quality/evaluations',{})
        check(native('read',out)=={'recent':50,'cards':3,'alerts':3},'MFC parses actual recent50 and all three process alerts')
        names={x['process_name'] for x in request('/api/v1/quality/alerts?status=OPEN&limit=100')['items']}
        check(names=={'라벨 부착 공정','리드 가공 공정','렌즈 조립 공정'},'three confirmed process names preserved end to end')
        check(native('ack',out)['ack_attempts']==2 and sql('SELECT COUNT(*) FROM component_inspection.alert_actions;')=='1','MFC same-UUID ACK retry records one action')
        if args.mfc_pipeline:
            sql("UPDATE component_inspection.work_orders SET recipe_version='MIXED_AUTO@qualified-v2' WHERE id=1;")
            # 기존 MFC 공동 시험은 바로 앞 PC 시험이 저장한 이전 회차 영수증도 사용한다.
            run=subprocess.run([str(ROOT/'build/pc/Release/pipeline_checks.exe'),str(ROOT),upload,'--store-local'],
                cwd=ROOT,env=env,capture_output=True,timeout=90)
            (out/'pc-pipeline.log').write_bytes(run.stdout+run.stderr)
            check(run.returncode==0,'actual ONNX/SIDE multipart saves and duplicate receipts on latest API')
            run=subprocess.run([str(ROOT/'build/pc-tests/mfc_pipeline_checks.exe'),str(ROOT),upload],
                cwd=ROOT,env=env,capture_output=True,timeout=90)
            (out/'mfc-pipeline.log').write_bytes(run.stdout+run.stderr)
            check(run.returncode==0,'MFC MEMORY request through actual ONNX/SIDE and latest API storage/detail/images')
        (out/'result.json').write_text(json.dumps(dict(checks=len(checks),passed=checks,api_dll=str(dll),
            hardware=False,pi_writes=False),ensure_ascii=False,indent=2),encoding='utf-8')
        print('Evidence:',out,flush=True)
    finally:
        stop_api()
        if db is not None:
            identity()
            subprocess.run([str(MYSQL/'mysqladmin.exe'),'--no-defaults','--host=127.0.0.1',f'--port={port}',
                '--user=root','--password=','shutdown'],capture_output=True,timeout=15,check=True)
        for p in reversed(processes):
            if p.poll() is None:p.wait(timeout=10)
        for h in handles:h.close()
        with socket.socket() as s:assert s.connect_ex(('127.0.0.1',port))!=0
        print('CLEANUP: owned DB and API stopped',flush=True)


if __name__=='__main__':main()
