"""Deploy the approved operational Flask UI, preserving settings and shared runtime.

Run as the existing SSH user, without sudo. No database access or package installs.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import signal
import socket
import subprocess
import sys
import time
from urllib.error import HTTPError
from urllib.request import build_opener, ProxyHandler
import zipfile

FILES = {'run.py','wsgi.py','requirements-lock.txt'} | {
    'app/'+p for p in ['__init__.py','config.py','api_client.py','api_web.py','validation.py',
                       'quality_contract.py','history_contract.py','statistics_contract.py']
} | {'app/templates/'+p for p in ['api_dashboard.html','_history_panel.html','_icons.html',
    '_workspace_operations.html','_workspace_analytics.html','_workspace_alerts.html',
    '_workspace_criteria.html','_workspace_lookup.html','_quality_summary.html','_period_statistics.html']
} | {'app/static/'+p for p in ['api_dashboard.css','api_dashboard.js','brand.svg','live_history.js',
    'quality_chart.js','period_statistics.js','inspection_images.js','period_csv.js','compact.css','compact_ui.js']}
OLD = 'flask_web_8df1e7a'
OLD_COMMIT = '8df1e7a14ed79d728a728174f7c18bc389ef9cf7'
digest = lambda b: hashlib.sha256(b).hexdigest()


def load_package(folder):
    archive = folder / 'flask-ui.zip'
    assert digest(archive.read_bytes()) == (folder / 'package.sha256').read_text().strip(), 'Package checksum'
    with zipfile.ZipFile(archive) as package:
        names = package.namelist()
        assert len(names) == len(set(names)) and set(names) == FILES | {'manifest.json'}, 'Package file list'
        manifest = json.loads(package.read('manifest.json'))
        assert set(manifest['files']) == FILES and manifest['profile'] == 'read-only-api-web-no-preview-data'
        assert re.fullmatch(r'office-20261022-[0-9a-f]{12}',manifest['release_id'])
        contents = {name:package.read(name) for name in FILES}
        assert all(digest(data) == manifest['files'][name] for name,data in contents.items()), 'File hash'
        assert all(not PurePosixPath(n).is_absolute() and '..' not in PurePosixPath(n).parts for n in FILES)
    return manifest,contents


def owned(pid, directory):
    try:
        proc = Path('/proc') / str(pid)
        return proc.stat().st_uid == os.getuid() and (proc/'cwd').resolve() == directory and any(
            a and (directory / os.fsdecode(a)).resolve() == directory/'run.py'
            for a in (proc/'cmdline').read_bytes().split(b'\0')[1:])
    except (OSError, ValueError):
        return False


def listener(directory):
    result = subprocess.run(['ss','-H','-ltnp','sport = :5001'],capture_output=True,text=True,check=True)
    pids = {int(p) for p in re.findall(r'pid=(\d+)',result.stdout)}
    if result.stdout.strip():
        assert len(pids) == 1 and owned(next(iter(pids)),directory), 'Unknown process on port 5001'
        return next(iter(pids))
    with socket.socket() as probe:
        probe.settimeout(.5)
        assert probe.connect_ex(('127.0.0.1',5001)) != 0, 'Port owner unknown'
    return None


def launch(directory, python, env):
    assert not (directory/'flask.log').is_symlink() and not (directory/'flask.pid').is_symlink()
    with (directory/'flask.log').open('ab') as log:
        process = subprocess.Popen([str(python),str(directory/'run.py')],cwd=directory,env=env,
            stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
    (directory/'flask.pid').write_text(str(process.pid)+'\n')
    return process


def verify_web(contents):
    opener = build_opener(ProxyHandler({}))
    def web(path):
        try:
            response = opener.open('http://127.0.0.1:5001'+path,timeout=3)
        except HTTPError as error:
            response = error
        with response:
            return response.status,response.read()
    status,body = web('/api/health')
    assert status == 200 and json.loads(body)['data']['database_access'] is False
    for page,marker in [('/','connection-open'),('/inspections','csv-dialog'),
                        ('/inspections/1','record-info-dialog'),('/operations','work-order-form'),
                        ('/analytics','stats-day-dialog'),('/alerts','alert-evidence-dialog'),
                        ('/criteria','workspace-versions')]:
        status,body = web(page)
        assert status == 200 and marker.encode() in body and b'5005' not in body, page
    for name,data in contents.items():
        if name.startswith('app/static/'):
            status,body = web('/static/'+name.rsplit('/',1)[1])
            assert status == 200 and body == data, name
    for page in ['/preview/data','/preview/inspections','/preview/inspections.csv?date=2026-10-20','/equipment']:
        assert web(page)[0] == 404, page


def install(folder):
    assert sys.platform == 'linux' and os.getuid() != 0, 'Run as the existing user without sudo'
    import fcntl
    manifest,contents = load_package(folder)
    home = Path.home().resolve()
    old = home / OLD
    new = home / ('flask_web_'+manifest['release_id'])
    assert not old.is_symlink() and old.resolve() == old and old.parent == home
    assert (old/'SOURCE_COMMIT.txt').read_text().strip() == OLD_COMMIT, 'Unexpected existing release'
    assert not (old/'.env').is_symlink(), 'Config link not allowed'
    runtime = (old/'.venv').resolve()
    assert runtime == home/'flask_web_b2e1037/.venv' and (runtime/'bin/python').is_file()
    assert contents['requirements-lock.txt'] == (old/'requirements-lock.txt').read_bytes(), 'Dependency change'
    settings = (old/'.env').read_bytes()
    env = os.environ.copy()
    for key in ['API_BASE_URL','API_TIMEOUT_SECONDS','SERVER_PORT','SERVER_HOST','UI_PREVIEW_ENABLED']:
        env.pop(key,None)
    env.update(PYTHONDONTWRITEBYTECODE='1',PYTHONUNBUFFERED='1')
    with (home/'.flask_ui_deploy.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX | fcntl.LOCK_NB)
        previous = listener(old)
        assert not new.exists() and not new.is_symlink(), 'Release folder already exists'
        new.mkdir(mode=0o700)
        for name,data in contents.items():
            target = new/name
            target.parent.mkdir(parents=True,exist_ok=True)
            target.write_bytes(data)
        (new/'.env').write_bytes(settings)
        (new/'.env').chmod(0o600)
        (new/'.venv').symlink_to(runtime,target_is_directory=True)
        (new/'SOURCE_RELEASE.json').write_text(json.dumps(manifest,indent=2)+'\n')
        python = runtime/'bin/python'
        preflight = '''
import os
from pathlib import Path
from app import create_app
app=create_app()
assert str(app.config['SERVER_PORT'])=='5001'
assert os.getenv('SERVER_HOST')=='0.0.0.0'
assert app.config['UI_PREVIEW_ENABLED'] is False
assert 'sqlalchemy' not in app.extensions
for p in ['app/preview_data.py','app/demo_data.py','app/history_export.py','app/models.py']:
    assert not Path(p).exists()
for path in ['/','/inspections','/inspections/1','/operations','/analytics','/alerts','/criteria']:
    assert app.test_client().get(path).status_code==200
'''
        check = subprocess.run([str(python),'-c',preflight],cwd=new,env=env,capture_output=True)
        assert check.returncode == 0, 'Preflight failed; old process not stopped'
        assert digest((old/'.env').read_bytes()) == digest(settings)
        if previous:
            assert owned(previous,old)
            os.kill(previous,signal.SIGTERM)
            for _ in range(50):
                if not owned(previous,old):
                    break
                time.sleep(.1)
            assert not owned(previous,old), 'Old process did not exit'
        process = None
        try:
            process = launch(new,python,env)
            for _ in range(50):
                assert process.poll() is None, 'New process exited'
                try:
                    verify_web(contents)
                    break
                except (OSError,TimeoutError):
                    time.sleep(.2)
            else:
                raise RuntimeError('Web did not become ready')
            assert digest((new/'.env').read_bytes()) == digest(settings), 'Settings changed'
        except Exception:
            if process and process.poll() is None and owned(process.pid,new):
                process.terminate()
                process.wait(timeout=5)
            if previous:
                launch(old,python,env)
            raise
        result = {'release_id':manifest['release_id'],'directory':str(new),'pid':process.pid,
                  'port':5001,'verified_files':len(contents),'settings_preserved':True,
                  'preview_deployed':False,'reboot_autostart':False,
                  'db_touched':False,'previous_running':previous is not None}
        (new/'deployment-result.json').write_text(json.dumps(result,indent=2)+'\n')
        print(json.dumps(result,indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--package-dir',type=Path,required=True)
    args = parser.parse_args()
    try:
        install(args.package_dir.resolve())
    except Exception as error:
        # Never print config contents, subprocess logs or server error bodies.
        raise SystemExit('STOP: '+type(error).__name__+': '+str(error) if isinstance(error,AssertionError)
                         else 'STOP: '+type(error).__name__+'; inspect locally without posting credentials')
