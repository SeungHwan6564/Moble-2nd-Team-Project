"""Exercise native UI fixture cleanup; saved images/MemoryChannel only, no devices or API."""
from pathlib import Path
import argparse,concurrent.futures,json,os,shutil,subprocess,time

ROOT=Path(__file__).resolve().parents[2]
PHASES=['MCP_TOP_PENDING','MCP_SIDE_PENDING','MCP_SIDE_COMPLETE','MCP_TIMEOUT_PENDING']
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable',type=Path,required=True)
parser.add_argument('--evidence',type=Path,required=True)
parser.add_argument('--normal-rounds',type=int,default=2)
parser.add_argument('--parallel',type=int,choices=[1,2],default=2)
parser.add_argument('--phases',nargs='*',choices=PHASES,default=PHASES)
args=parser.parse_args()
assert args.executable.name=='MfcUiIntegrationChecks.exe' and args.executable.is_file(),'Only the device-free fixture executable is permitted'
assert 0<=args.normal_rounds<=10 and not args.evidence.exists(),'Use a new evidence directory'
args.evidence.mkdir(parents=True)
files=['integration/pc/config/yolo.yml','integration/pc/config/work_recipes.ini',
    'integration/pc/assets/top_yolo_46fd595.onnx',
    'vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg',
    'vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg',
    'build/pc-fixtures/left.png','build/pc-fixtures/right.png']

def run(index,phase):
    folder=args.evidence/f'{index:02d}-{phase or "NORMAL"}';folder.mkdir()
    for name in files:
        target=folder/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(ROOT/name,target)
    (folder/'build/verification').mkdir(parents=True,exist_ok=True)
    env={k.upper():v for k,v in os.environ.items()}
    for name in ['MOBLE_PIPELINE_CONFIG','MOBLE_UI_TEST_FAIL_AT','MOBLE_MEMORY_FAIL_SIDE']:env.pop(name,None)
    if phase:env['MOBLE_UI_TEST_FAIL_AT']=phase
    runtime=r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64'
    env['PATH']=runtime+';C:/opencv/build/x64/vc16/bin;'+env['PATH']
    env['ASAN_OPTIONS']='log_path=build/verification/asan-error'
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    start=time.monotonic()
    with (folder/'stdout.log').open('wb') as stdout,(folder/'stderr.log').open('wb') as stderr:
        process=subprocess.Popen([str(args.executable.resolve())],cwd=folder,env=env,stdout=stdout,stderr=stderr,
            startupinfo=startup,creationflags=subprocess.CREATE_NO_WINDOW)
        try:code=process.wait(timeout=90)
        except subprocess.TimeoutExpired:raise RuntimeError(f'Diagnostic timeout: PID={process.pid}; evidence={folder}')
    log=folder/'build/verification/ui-compatibility-results.txt'
    text=log.read_text(encoding='utf-8',errors='replace') if log.exists() else ''
    reports=list((folder/'build/verification').glob('asan-error*'))
    success=not reports and (code==2 and 'HARNESS_ERROR INJECTED_UI_FAILURE' in text and 'compatibility_failures=1;' in text
        if phase else code==0 and 'SUMMARY checks=122 compatibility_failures=0;' in text)
    result=dict(phase=phase or 'NORMAL',exit=code,expected_exit=2 if phase else 0,passed=success,
        seconds=round(time.monotonic()-start,2),summary=text.splitlines()[-1] if text else '',
        sanitizer_reports=[str(p) for p in reports])
    (folder/'result.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    print(json.dumps(result),flush=True)
    if not success:
        for report in reports:print(report.read_text(encoding='utf-8',errors='replace')[:14000],flush=True)
    return result

jobs=list(enumerate(args.phases+['']*args.normal_rounds))
with concurrent.futures.ThreadPoolExecutor(max_workers=args.parallel) as executor:
    results=list(executor.map(lambda item:run(*item),jobs))
summary=dict(cases=results,passed=sum(r['passed'] for r in results),failed=sum(not r['passed'] for r in results),
    injected_errors_are_expected=True,device_or_api_access=False)
(args.evidence/'summary.json').write_text(json.dumps(summary,indent=2),encoding='utf-8')
print(f"PASS {summary['passed']} / {len(results)} UI lifetime scenarios" if not summary['failed'] else 'FAILED UI lifetime scenarios',flush=True)
raise SystemExit(bool(summary['failed']))
