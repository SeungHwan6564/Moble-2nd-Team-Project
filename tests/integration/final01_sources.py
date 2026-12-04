"""FINAL-01 출처 대조. 원본은 읽기만 하며 승인된 새 작업 영역에서만 실행한다."""
from pathlib import Path
import argparse
import datetime
import hashlib
import json
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
GIT = r'C:\Users\Moble\.cache\codex-runtimes\codex-primary-runtime\dependencies\native\git\cmd\git.exe'
BASE = '4758be3c22d664cb00632578b6616f0066e1a565'
EVIDENCE = ROOT / 'build/verification'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def git(root, *args):
    result = subprocess.run([GIT, '--no-optional-locks', '-c', 'core.safecrlf=false',
                             '-C', str(root), *args], capture_output=True, check=True)
    return result.stdout


def now():
    return datetime.datetime.now(datetime.timezone(datetime.timedelta(hours=9))).isoformat()


def read_before():
    return json.loads((EVIDENCE / 'original-preservation-before.json').read_text(encoding='utf-8'))


def capture():
    # Write UTF-8 directly: Windows redirected stdout may otherwise damage Korean paths.
    if (EVIDENCE/'original-preservation-before-console-encoding.json').exists():
        raise RuntimeError('보존 기준 재작성 금지. 기존 기록으로 verify를 실행할 것.')
    old = read_before()
    report = {'recorded_at': now(), 'repositories': []}
    for item in old['repositories']:
        root = Path(item['root'])
        names = git(root, 'ls-files', '-c', '-o', '--exclude-standard', '-z').decode('utf-8').split('\0')
        files = {name: sha(root/name) for name in sorted(set(filter(None, names))) if (root/name).is_file()}
        index = Path(git(root, 'rev-parse', '--path-format=absolute', '--git-path', 'index').decode().strip())
        report['repositories'].append({'root': str(root), 'head': git(root, 'rev-parse', 'HEAD').decode().strip(),
            'branch': git(root, 'branch', '--show-current').decode().strip(),
            'status': git(root, 'status', '--porcelain=v1', '--untracked-files=all').decode('utf-8'),
            'diff_sha256': hashlib.sha256(git(root, 'diff', '--binary', 'HEAD')).hexdigest(),
            'index_sha256': sha(index), 'files': files})
    root = Path(old['arduino_v03']['root'])
    report['arduino_v03'] = {'root': str(root), 'files': {f.relative_to(root).as_posix(): sha(f)
        for f in root.rglob('*') if f.is_file() and not any(p in {'build', '.git', '__pycache__'} for p in f.relative_to(root).parts)}}
    shutil.copyfile(EVIDENCE/'original-preservation-before.json', EVIDENCE/'original-preservation-before-console-encoding.json')
    (EVIDENCE/'original-preservation-before.json').write_text(json.dumps(report, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    print('Original UTF-8 paths captured; source roots were read only.')


def assemble():
    assert ROOT.name == 'final-integration-20261022'
    assert git(ROOT, 'rev-parse', 'HEAD').decode().strip() == BASE
    if (ROOT/'docs/FINAL01_SOURCES.json').exists():
        raise RuntimeError('이미 결합된 영역이다. 원본 재복사 대신 verify를 실행할 것.')
    before = read_before()
    source = next(r for r in before['repositories'] if r['root'].endswith('integration-vision-api'))
    src = Path(source['root'])
    changed = set(git(src, 'diff', '--name-only', '-z', 'HEAD').decode().split('\0'))
    changed.update(git(src, 'ls-files', '-o', '--exclude-standard', '-z').decode().split('\0'))
    base_files = []
    for name in sorted(filter(None, git(ROOT, 'ls-files', '-z').decode().split('\0'))):
        target = ROOT / name
        if target.is_file():
            base_files.append({'path': name, 'sha256_before_import': sha(target)})
    imports = []
    extras = {'integration/pc/tests/run_storage_stack.py',
              'docs/PC_INTEGRATION_REPORT_20261021.md',
              'docs/PC_INTEGRATION_SOURCES_20261021.json',
              'docs/INT03_CAMERA_TEST_RESULTS_20261021.md'}
    for name, expected in sorted(source['files'].items()):
        if not (name.startswith('server/') or name in extras):
            continue
        parts = Path(name).parts
        assert not any(p in {'build', 'bin', 'obj', '__pycache__', '.venv', 'venv'} for p in parts)
        assert Path(name).name not in {'.env', 'appsettings.Local.json', 'appsettings.Development.json'}
        origin, target = src / name, ROOT / name
        assert sha(origin) == expected, f'원본 기준 변경: {name}'
        previous = sha(target) if target.is_file() else None
        action = 'identical' if previous == expected else ('replace' if previous else 'add')
        if action != 'identical':
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(origin, target)
        assert sha(target) == expected
        imports.append({'path': name, 'source_workspace': 'integration-vision-api',
                        'source_head': source['head'], 'source_branch': source['branch'],
                        'source_uncommitted': name in changed, 'sha256': expected,
                        'base_sha256': previous, 'action': action})
    manifest = {'recorded_at': now(), 'phase': 'FINAL-01', 'base_commit': BASE,
                'base_branch': 'feature/mfc', 'branch': 'codex/final-integration',
                'git_strategy': 'FINAL-01..05 로컬 미커밋 통합; 최종 검증 후 사용자 별도 승인 전 게시 금지',
                'base_files': base_files, 'imports': imports,
                'excluded': ['기존 build/bin/obj/캐시/환경/운영 데이터/개인 설정',
                             '기존 PC의 오래된 mfc 전체', '독립 비전 SerialBoard 공정 루프',
                             'Arduino v0.3 소스 교체 및 펌웨어 업로드']}
    (ROOT / 'docs/FINAL01_SOURCES.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    print(json.dumps({'base_files': len(base_files), 'import_files': len(imports),
                      'copied': sum(x['action'] != 'identical' for x in imports),
                      'from_uncommitted': sum(x['source_uncommitted'] for x in imports)}, ensure_ascii=False))


def verify():
    before = read_before()
    errors = []
    for item in before['repositories']:
        root = Path(item['root'])
        for key, args in [('head', ('rev-parse', 'HEAD')), ('branch', ('branch', '--show-current'))]:
            if git(root, *args).decode().strip() != item[key]: errors.append(f'{root.name}: {key}')
        status = git(root, 'status', '--porcelain=v1', '--untracked-files=all').decode('utf-8')
        if status != item['status']: errors.append(f'{root.name}: git status')
        index = Path(git(root, 'rev-parse', '--path-format=absolute', '--git-path', 'index').decode().strip())
        if sha(index) != item['index_sha256']: errors.append(f'{root.name}: index')
        if hashlib.sha256(git(root, 'diff', '--binary', 'HEAD')).hexdigest() != item['diff_sha256']:
            errors.append(f'{root.name}: diff')
        for name, expected in item['files'].items():
            target = root / name
            if not target.is_file() or sha(target) != expected: errors.append(f'{root.name}: {name}')
    arduino = before['arduino_v03']
    for name, expected in arduino['files'].items():
        path = Path(arduino['root']) / name
        if not path.is_file() or sha(path) != expected: errors.append(f'Arduino v0.3: {name}')
    manifest = json.loads((ROOT/'docs/FINAL01_SOURCES.json').read_text(encoding='utf-8'))
    for item in manifest['imports']:
        if sha(ROOT/item['path']) != item.get('final_sha256', item['sha256']): errors.append('반영 파일 변경: '+item['path'])
    protected_prefixes = ('vision/', 'arduino/', 'sorting/', 'mfc/')
    approved_mfc_edits = {'mfc/ManufacturingHMI/Communication/CInspectionReader.cpp',
                          'mfc/ManufacturingHMI/Communication/CInspectionReader.h'}
    protected_files = {'integration/pc/src/IntegrationPipeline.cpp', 'integration/pc/include/IntegrationPipeline.h',
                       'integration/pc/config/yolo.yml', 'integration/pc/assets/top_yolo_46fd595.onnx',
                       'mfc/ManufacturingHMI/Core/CVisionIntegration.cpp', 'mfc/ManufacturingHMI/Core/CVisionIntegration.h',
                       'mfc/ManufacturingHMI/Communication/CSerialManager.cpp', 'mfc/ManufacturingHMI/Communication/CSerialManager.h'}
    protected = 0
    for item in manifest['base_files']:
        name = item['path']
        if (name.startswith(protected_prefixes) or name in protected_files) and name not in approved_mfc_edits:
            protected += 1
            if sha(ROOT/name) != item.get('sha256_at_assembly', item.get('sha256_before_import')): errors.append('보호 소스 변경: '+name)
    report = {'recorded_at': now(), 'original_repositories': len(before['repositories']),
              'original_files': sum(len(x['files']) for x in before['repositories']),
              'arduino_v03_files': len(arduino['files']), 'import_files': len(manifest['imports']),
              'protected_base_files': protected, 'errors': errors, 'passed': not errors}
    (EVIDENCE/'source-preservation-result.json').write_text(json.dumps(report, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(report, ensure_ascii=False))
    if errors: raise SystemExit(1)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('mode', choices=['capture', 'assemble', 'verify'])
    mode = parser.parse_args().mode
    {'capture': capture, 'assemble': assemble, 'verify': verify}[mode]()
