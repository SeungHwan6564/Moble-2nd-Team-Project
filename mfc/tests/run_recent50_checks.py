from pathlib import Path
import subprocess,os,json,threading,http.server,time,struct,tempfile,shutil
SOURCE=Path(__file__).resolve().parent;A=SOURCE.parent/'ManufacturingHMI'
H=Path(tempfile.mkdtemp(prefix='mfc_recent50_checks_'));shutil.copyfile(SOURCE/'recent50_checks.cpp',H/'recent50_checks.cpp')
observations=[];recent=0
def item(p):return dict(passage_id=p,inspection_id=f'passage:{p}',component_type='MCP3008',execution_status='COMPLETED',final_judgment='PASS',created_at='2026-10-23T05:20:00Z')
def listing(items):return dict(data_source='DATABASE',source_filter='VISION_PC',limit=50,count=len(items),sort='PASSAGE_ID_DESC',time_basis='PASSAGE_CREATED_AT_UTC',generated_at='2026-10-23T05:21:00Z',items=items)
class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def do_POST(self):raise AssertionError('No POST permitted')
    def do_GET(self):
        global recent
        observations.append(self.path);status=200;body={}
        if self.path=='/api/v1/mfc/inspections/recent?limit=50':
            index=recent;recent+=1
            if index==0:body=listing([item(102)])
            elif index==1:body=listing([])
            elif index==2:status=503;body={'code':'DATABASE_UNAVAILABLE','status':'UNAVAILABLE','message':'fixture'}
            elif index==3:status=404;body={'code':'NOT_FOUND'}
            elif index==4:body=b'{malformed'
            else:time.sleep(2);body=listing([])
        elif self.path=='/api/v1/health':body={'status':'ok'}
        elif self.path.startswith('/api/v1/mfc/inspections/'):
            p=int(self.path.rsplit('/',1)[1]);body=dict(data_source='DATABASE',inspection_id=f'passage:{p}',passage_id=p,component_type='MCP3008',execution_status='COMPLETED',final_judgment='PASS',cameras=[dict(camera_role=role,status='PASS',missing_pin_numbers=[],defect_codes=[],image_url=f'/api/v1/mfc/fixture/images/{p}/{role}',inspected_at='2026-10-23T05:20:00Z',reason=None) for role in ['TOP','LEFT','RIGHT']])
            if p==123:
                body.update(component_type='UNKNOWN',final_judgment='HOLD')
                for camera in body['cameras']:
                    camera.update(status='HOLD' if camera['camera_role']=='TOP' else 'NOT_REQUIRED',image_url='/api/v1/mfc/fixture/images/123/TOP' if camera['camera_role']=='TOP' else None)
        elif self.path.startswith('/api/v1/mfc/fixture/images/'):
            pixels=b'\x40\x80\xc0'*12
            body=struct.pack('<2sIHHI',b'BM',54+len(pixels),0,0,54)+struct.pack('<IiiHHIIiiII',40,4,3,1,24,0,len(pixels),0,0,0,0)+pixels
        else:status=404;body={'code':'NOT_FOUND'}
        data=body if isinstance(body,bytes) else json.dumps(body).encode()
        try:self.send_response(status);self.send_header('Content-Type','image/bmp' if self.path.startswith('/api/v1/mfc/fixture/images/') else 'application/json');self.send_header('Cache-Control','no-store');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
        except (BrokenPipeError,ConnectionResetError):pass
sources=[H/'recent50_checks.cpp',A/'ManufacturingHMIDlg.cpp']
for folder in ['Dialogs','Communication','Core','EnvironmentMonitoring']:sources.extend(p for p in (A/folder).glob('*.cpp') if p.name!='CVisionIntegration.cpp')
obj=H/'recent_checks_obj';obj.mkdir(exist_ok=True)
vc=r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat'
cmd=f'@echo off\ncall "{vc}" >nul\nrc /nologo /I "{A}" /fo "{H}/recent_fixture.res" "{A}/ManufacturingHMI.rc"\nif errorlevel 1 exit /b 1\ncl /nologo /std:c++17 /EHsc /MD /D_AFXDLL /DUNICODE /D_UNICODE /utf-8 /W4 /I"{A}" /Fo"{obj}/" /Fe"{H}/recent50_checks.exe" '+' '.join(f'"{p}"' for p in sources)+f' "{H}/recent_fixture.res" /link /SUBSYSTEM:CONSOLE\nexit /b %errorlevel%\n'
script=H/'build_recent50_checks.cmd';script.write_text(cmd,encoding='utf-8');env={k.upper():v for k,v in os.environ.items()}
run=subprocess.run(['cmd','/c',str(script)],cwd=H,env=env,capture_output=True);(H/'build_recent50_checks.log').write_bytes(run.stdout+run.stderr)
if run.returncode:print((run.stdout+run.stderr).decode('utf-8','replace')[-6000:]);raise SystemExit(run.returncode)
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
try:
    run=subprocess.run([str(H/'recent50_checks.exe'),f'http://127.0.0.1:{server.server_port}'],cwd=H,env=env,timeout=90)
    print((H/'recent50_checks.log').read_text()[-3500:]);print('Test logs:',H);(H/'recent50_observations.json').write_text(json.dumps(observations,indent=2))
    raise SystemExit(run.returncode)
finally:server.shutdown();server.server_close()
