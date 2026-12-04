"""Bounded loopback fixtures, not the real API/DB or production server."""
from pathlib import Path
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler
import json, os, re, subprocess, threading, time

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'build/verification/final025-mock-http'
OUT.mkdir(exist_ok=True)
EXE=ROOT/'build/final025-checks/final025_work_check.exe'

def work(status='RUNNING', identifier=55):
    return dict(work_order_id=identifier,name='retry fixture',recipe_version='MCP_TOP_SIDE@qualified-v2',status=status,
                started_at='2026-10-22T00:00:00Z',ended_at=None if status=='RUNNING' else '2026-10-22T00:01:00Z',created_at='2026-10-22T00:00:00Z')

results=[]
for case in ['none','invalid-id','bad-json','failure','slow','completed','cancelled','wrong-finish','retry','wrong-storage-receipt','storage-failure']:
    received=[]
    class Handler(BaseHTTPRequestHandler):
        def log_message(self,*args):pass
        def reply(self,status,body):
            payload=body.encode() if isinstance(body,str) else json.dumps(body).encode()
            try:
                self.send_response(status);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(payload)));self.end_headers();self.wfile.write(payload)
            except (BrokenPipeError,ConnectionResetError):pass
        def do_GET(self):
            if case in ('none','retry'):return self.reply(404,dict(code='NO_RUNNING_WORK_ORDER'))
            if case=='bad-json':return self.reply(200,'{broken')
            if case=='failure':return self.reply(503,dict(code='WORK_ORDER_DATABASE_UNAVAILABLE'))
            if case=='slow':time.sleep(3)
            return self.reply(200,work('COMPLETED' if case=='completed' else 'CANCELLED' if case=='cancelled' else 'RUNNING',0 if case=='invalid-id' else 55))
        def do_POST(self):
            body=self.rfile.read(int(self.headers.get('Content-Length','0')))
            if case=='storage-failure':return self.reply(503,dict(code='STORAGE_UNAVAILABLE'))
            if case=='wrong-storage-receipt':return self.reply(201,dict(code='SAVED',saved=True,passage_id=99,inspection_id='c'*32,request_id='d'*32))
            request=json.loads(body or b'{}');received.append(request)
            if case=='retry' and len(received)==1:return self.reply(503,dict(code='WORK_ORDER_DATABASE_UNAVAILABLE'))
            if case=='wrong-finish':return self.reply(200,dict(code='FINISHED',saved=True,work_order=work('COMPLETED',56)))
            return self.reply(201,dict(code='STARTED',saved=True,work_order=work()))
    server=ThreadingHTTPServer(('127.0.0.1',0),Handler);server.daemon_threads=True
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    base='http://127.0.0.1:'+str(server.server_port)
    try:
        env={**os.environ,'PATH':'C:/opencv/build/x64/vc16/bin'+os.pathsep+os.environ['PATH']}
        run=subprocess.run([str(EXE),str(ROOT),base,case],cwd=ROOT,env=env,capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=20)
        (OUT/(case+'.log')).write_text(run.stdout+'\n'+run.stderr,encoding='utf-8')
        assert run.returncode==0,(case,run.stdout,run.stderr)
        if case=='retry':
            assert len(received)==2 and received[0]==received[1]
            assert re.fullmatch('[0-9a-f]{32}',received[0]['request_id'])
        results.append(dict(case=case,passed=True,physical_hardware=False,real_database=False))
    finally:server.shutdown();server.server_close();thread.join(timeout=2)
(OUT/'result.json').write_text(json.dumps(results,indent=2),encoding='utf-8')
print('PASS',len(results),'mock HTTP cases; real DB integration is tested separately')
