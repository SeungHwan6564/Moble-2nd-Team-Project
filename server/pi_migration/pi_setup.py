#!/usr/bin/env python3
"""Pi 이전 도구. DB 생성/초기화/자료 삭제와 기존 프로그램 종료는 수행하지 않는다."""
import argparse
import ctypes.util
import getpass
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import platform
import shutil
import socket
import subprocess
import sys
import urllib.error
import urllib.request
import venv

BUNDLE = Path(__file__).resolve().parent
DEFAULT_TARGET = Path.home() / 'moble-server-pi'


def fail(message):
    raise RuntimeError(message)


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def verify_bundle():
    manifest = json.loads((BUNDLE / 'manifest.json').read_text(encoding='utf-8-sig'))
    for name, expected in manifest['files'].items():
        relative = Path(name)
        if relative.is_absolute() or '..' in relative.parts:
            fail('잘못된 묶음 경로')
        path = BUNDLE / relative
        if path.is_symlink() or not path.is_file() or digest(path) != expected:
            fail('복사 누락/변경 파일: ' + name)
    print('USB 묶음 무결성 확인:', len(manifest['files']), '개 파일')
    return manifest


def platform_check():
    if platform.system() != 'Linux' or platform.machine().lower() not in ('aarch64', 'arm64'):
        fail('이 실행본은 64비트 Raspberry Pi OS(ARM64)용입니다. uname -m이 aarch64인지 확인하세요.')
    if sys.version_info[:2] not in ((3, 11), (3, 13)):
        fail('동봉 Python 의존성은 3.11/3.13용입니다. OS/Python 버전을 확인하세요.')
    missing = [name for name in ('icuuc', 'ssl', 'z', 'stdc++', 'gcc_s') if not ctypes.util.find_library(name)]
    if missing:
        fail('OS 라이브러리 부족: ' + ', '.join(missing) + '. 안내서의 apt 설치 단계를 먼저 실행하세요.')
    result = subprocess.run(['ldd', str(BUNDLE / 'payload/api/Manufacturing.Server')], capture_output=True, text=True)
    if result.returncode or 'not found' in result.stdout:
        fail('API의 Linux 라이브러리를 확인하지 못했습니다. ldd 결과와 OS 버전을 확인하세요.')
    print('Linux ARM64 · Python · OS 라이브러리 확인 완료')


def require_user():
    if hasattr(os, 'geteuid') and os.geteuid() == 0:
        fail('sudo로 실행하지 마세요. 일반 Pi 계정으로 실행합니다. 필요한 systemd 작업만 sudo를 사용합니다.')


def usable_target(value):
    target = Path(value).expanduser().absolute()
    # 이미지 보관 서비스는 링크 경로를 거부하므로 설치 도구도 상위 링크를 허용하지 않는다.
    if any(p.is_symlink() for p in (target, *target.parents)):
        fail('설치 경로에 심볼릭 링크를 사용할 수 없습니다.')
    if target == Path('/') or target == Path.home() or BUNDLE == target or BUNDLE in target.parents:
        fail('별도 설치 폴더를 지정하세요. USB 묶음 폴더 안에는 설치하지 않습니다.')
    return target


def install(target):
    verify_bundle()
    platform_check()
    require_user()
    if target.exists():
        fail('설치 폴더가 이미 있습니다. 기존 설정/자료를 덮어쓰지 않습니다: ' + str(target))
    target.mkdir(parents=True, mode=0o700)
    # USB/NTFS 실행 권한에 의존하지 않고 Pi의 로컬 디스크에 복사한다.
    shutil.copytree(BUNDLE / 'payload/api', target / 'api')
    shutil.copytree(BUNDLE / 'payload/web', target / 'web')
    shutil.copytree(BUNDLE / 'payload/images', target / 'storage/inspection-images')
    (target / 'logs').mkdir()
    for p in (target / 'api').iterdir():
        if p.is_file():
            with p.open('rb') as stream:
                if stream.read(4) == b'\x7fELF':
                    p.chmod(0o755)
    executable = target / 'api/Manufacturing.Server'
    if not executable.is_file():
        fail('Pi용 API 실행본 누락')
    venv.EnvBuilder(with_pip=True).create(target / '.venv')
    subprocess.run([str(target / '.venv/bin/python'), '-m', 'pip', 'install', '--no-index', '--find-links',
                    str(BUNDLE / 'wheels'), '-r', str(target / 'web/requirements-lock.txt')], check=True)
    (target / 'INSTALL_SOURCE.json').write_text(json.dumps({'bundle_id': 'pi-migration-20261024',
        'image_count': len(list((target / 'storage/inspection-images').rglob('*.png')))}, indent=2)+'\n', encoding='utf-8')
    print('설치 완료:', target)
    print('아직 서버를 시작하지 않았습니다. 다음: python3 pi_setup.py configure')


def ask(label, default):
    value = input(f'{label} [{default}]: ').strip() or str(default)
    if any(ord(c) < 32 for c in value):
        fail('설정에는 제어 문자를 넣을 수 없습니다.')
    return value


def connection_value(value):
    # 세미콜론/따옴표가 들어간 암호도 연결 문자열의 다른 항목으로 해석되지 않도록 인용한다.
    if any(ord(c) < 32 for c in value):
        fail('DB 설정에 제어 문자를 사용할 수 없습니다.')
    return '"' + value.replace('"', '""') + '"'


def write_private(path, content):
    if path.exists():
        fail('기존 설정을 덮어쓰지 않습니다: ' + str(path))
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, 'w', encoding='utf-8', newline='\n') as stream:
        stream.write(content)


def configure(target):
    require_user()
    if not (target / 'INSTALL_SOURCE.json').is_file():
        fail('install을 먼저 실행하세요.')
    api_config = target / 'api/appsettings.Local.json'
    web_config = target / 'web/.env'
    if api_config.exists() or web_config.exists():
        fail('이미 설정 파일이 있습니다. 안내서대로 해당 파일을 직접 수정하세요. 자동 덮어쓰기하지 않습니다.')
    defaults = json.loads((BUNDLE / 'config-defaults.json').read_text(encoding='utf-8-sig'))
    ip = str(ipaddress.IPv4Address(ask('Pi 내부망 IP', defaults['pi_ip'])))
    host = ask('Pi에서 접근할 MySQL 주소 (기존 Pi DB이면 그대로)', '127.0.0.1')
    port = int(ask('MySQL 포트 (PC의 SSH 포트 13306이 아님)', 3306))
    if not 1 <= port <= 65535:
        fail('MySQL 포트 범위 오류')
    name = ask('기존 DB 이름', 'component_inspection')
    user = ask('기존 MySQL 앱 계정', 'inspection_app')
    password = getpass.getpass('기존 MySQL 앱 계정 비밀번호 (화면에 표시 안 됨): ')
    if not password:
        fail('DB 비밀번호를 입력하세요.')
    connection = ';'.join(f'{key}={connection_value(value)}' for key, value in
        [('Server', host), ('Port', str(port)), ('Database', name), ('User ID', user), ('Password', password)])
    quality = dict(defaults['quality_monitoring'])
    settings = {'Urls':'http://0.0.0.0:5000', 'AllowedHosts':f'localhost;127.0.0.1;{ip};{socket.gethostname()}',
        'ConnectionStrings':{'InspectionDb':connection},
        'InspectionImages':{'RootPath':str(target / 'storage/inspection-images')},
        'InspectionStorage':{'Enabled':True}, 'QualityMonitoring':quality, 'MfcDemo':{'Enabled':False}}
    write_private(api_config, json.dumps(settings, ensure_ascii=False, indent=2)+'\n')
    write_private(web_config, 'API_BASE_URL=http://127.0.0.1:5000\nAPI_TIMEOUT_SECONDS=5\nSERVER_HOST=0.0.0.0\nSERVER_PORT=5001\nUI_PREVIEW_ENABLED=false\n')
    print('설정 완료. DB 비밀번호는 Pi 설정 파일(소유자만 읽기/쓰기)에만 기록했습니다.')
    print('API http://'+ip+':5000 / Flask http://'+ip+':5001')
    print('검사 저장 ON / 품질 감시:', quality['Enabled'], '/ 자동 평가:', quality['AutoEvaluate'])
    print('시작 전 PC API와 기존 Pi Flask를 종료하세요. 이 도구는 기존 프로세스를 종료하지 않습니다.')


def port_free(port):
    # Windows에서는 loopback 리스너와 wildcard bind가 함께 허용될 수 있어 실제 접속도 확인한다.
    with socket.socket() as connection:
        connection.settimeout(0.5)
        if connection.connect_ex(('127.0.0.1', port)) == 0:
            fail(f'{port} 포트 사용 중입니다. 기존 프로그램 소유를 확인하고 종료한 뒤 실행하세요.')
    with socket.socket() as probe:
        try:
            probe.bind(('0.0.0.0', port))
        except OSError:
            fail(f'{port} 포트 사용 중입니다. 기존 프로그램 소유를 확인하고 종료한 뒤 실행하세요.')


def run_environment():
    # 현재 터미널의 PC 시험용 환경변수가 Pi 설정을 덮어쓰지 않게 한다.
    prefixes = ('connectionstrings__', 'inspectionimages__', 'inspectionstorage__', 'qualitymonitoring__', 'mfcdemo__')
    keys = {'urls','aspnetcore_urls','api_base_url','api_timeout_seconds','server_host','server_port','ui_preview_enabled'}
    env = {k:v for k,v in os.environ.items() if k.lower() not in keys and not k.lower().startswith(prefixes)}
    env.update(DOTNET_ENVIRONMENT='Production', ASPNETCORE_ENVIRONMENT='Production')
    return env


def launch(target, kind):
    require_user()
    if not (target / 'api/appsettings.Local.json').is_file() or not (target / 'web/.env').is_file():
        fail('configure를 먼저 실행하세요.')
    port_free(5000 if kind == 'api' else 5001)
    folder = target / kind
    command = [str(folder / 'Manufacturing.Server')] if kind == 'api' else [str(target / '.venv/bin/python'), str(folder / 'run.py')]
    os.chdir(folder)
    print(kind, '시작 / 이 터미널에서 Ctrl+C로 종료', flush=True)
    os.execve(command[0], command, run_environment())


def read_http(url):
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    try:
        with opener.open(url, timeout=15) as response:
            return response.status, response.read(6 * 1024 * 1024)
    except urllib.error.HTTPError as error:
        return error.code, error.read(65536)


def status():
    # 연결/조회만 검사한다. 검사 POST와 품질 평가/확인/해제는 호출하지 않는다.
    endpoints = [('API 실행','http://127.0.0.1:5000/api/v1/health'),
                 ('DB 연결','http://127.0.0.1:5000/api/v1/database/health'),
                 ('최근 검사 목록','http://127.0.0.1:5000/api/v1/mfc/inspections/recent?limit=1'),
                 ('Flask 알림 화면','http://127.0.0.1:5001/alerts')]
    ok = True
    for label, url in endpoints:
        try:
            code, body = read_http(url)
            passed = code == 200
            if label == 'DB 연결' and passed:
                passed = json.loads(body).get('status') == 'CONNECTED'
            if label == 'Flask 알림 화면' and passed:
                passed = '가상 데이터로 시험'.encode() not in body and b'quality-alert-form' in body
            print(label, ': HTTP', code, '통과' if passed else '확인 필요')
            ok &= passed
        except (OSError, ValueError):
            print(label, ': 연결/응답 확인 필요')
            ok = False
    print('DB health의 schema_verified/ready_for_inspections=false는 설계상 기본값입니다. 저장 성공 증거가 아닙니다.')
    if not ok:
        fail('일부 조회 실패. 안내서의 오류 해결 항목을 확인하세요.')
    print('읽기 점검 완료. 실제 검사 1건 저장·해당 품종의 필수 사진 조회는 별도로 확인해야 합니다.')


def systemd_quote(value):
    return '"' + str(value).replace('\\','\\\\').replace('"','\\"').replace('%','%%') + '"'


def service_text(target, kind, user):
    if kind == 'api':
        after = 'network-online.target mysql.service'
        requires = ''
        command = systemd_quote(target / 'api/Manufacturing.Server')
    else:
        after = 'network-online.target moble-api.service'
        requires = 'Requires=moble-api.service\n'
        command = systemd_quote(target / '.venv/bin/python') + ' ' + systemd_quote(target / 'web/run.py')
    return f'''[Unit]
Description=Moble inspection {kind}
Wants=network-online.target
After={after}
{requires}
[Service]
Type=simple
User={user}
WorkingDirectory={systemd_quote(target / kind)}
ExecStart={command}
Environment=DOTNET_ENVIRONMENT=Production ASPNETCORE_ENVIRONMENT=Production
Restart=on-failure
RestartSec=5
UMask=0077
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
'''


def enable_services(target):
    require_user()
    if not (target / 'api/appsettings.Local.json').is_file() or not (target / 'web/.env').is_file():
        fail('설정과 수동 실행 점검을 먼저 완료하세요.')
    port_free(5000)
    port_free(5001)
    names = ['moble-api.service', 'moble-web.service']
    for name in names:
        if Path('/etc/systemd/system', name).exists():
            fail('같은 이름의 서비스가 있습니다. 자동으로 덮어쓰지 않습니다: ' + name)
        unit = subprocess.run(['systemctl','cat',name], capture_output=True)
        if unit.returncode == 0:
            fail('기존 시스템 서비스와 이름이 겹칩니다: ' + name)
    generated = target / 'systemd'
    generated.mkdir(exist_ok=True)
    for kind, name in zip(('api','web'), names):
        file = generated / name
        file.write_text(service_text(target,kind,getpass.getuser()),encoding='utf-8')
        subprocess.run(['sudo','install','-m','644',str(file),'/etc/systemd/system/'+name],check=True)
    subprocess.run(['sudo','systemctl','daemon-reload'],check=True)
    subprocess.run(['sudo','systemctl','enable','--now',*names],check=True)
    print('자동 시작 등록 완료. 로그: journalctl -u moble-api -u moble-web -f')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',choices=['verify','check','install','configure','start-api','start-web','status','enable-services'])
    parser.add_argument('--target',default=str(DEFAULT_TARGET))
    args = parser.parse_args()
    target = usable_target(args.target)
    if args.action == 'verify': verify_bundle()
    elif args.action == 'check': verify_bundle(); platform_check()
    elif args.action == 'install': install(target)
    elif args.action == 'configure': configure(target)
    elif args.action == 'start-api': launch(target,'api')
    elif args.action == 'start-web': launch(target,'web')
    elif args.action == 'status': status()
    elif args.action == 'enable-services': enable_services(target)


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, OSError, ValueError, subprocess.CalledProcessError) as error:
        # subprocess의 암호·전체 환경을 출력하지 않는다.
        print('중단:', str(error), file=sys.stderr)
        sys.exit(1)
