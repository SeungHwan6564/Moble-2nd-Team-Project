#!/usr/bin/env python3
"""Build a fixed Git release; adapt the previously used installer for its known venv link."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import runpy
import subprocess
import zipfile

TEMPLATE_COMMIT = '3f4ea44c18887dfe0b1c8acdf42aa5846003b175'
OLD_SOURCE = 'eac8b096dacc29ed08106990abb4c539ce163056'
ADDITIONS = ['_workspace_operations.html', '_workspace_analytics.html', '_workspace_alerts.html',
             '_workspace_equipment.html', '_workspace_criteria.html', '_workspace_lookup.html', '_quality_summary.html']


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--commit', required=True, help='Exact reviewed 40-character source commit.')
    parser.add_argument('--output', type=Path, required=True, help='New output folder, not a Pi application folder.')
    args = parser.parse_args()
    if not re.fullmatch('[0-9a-f]{40}', args.commit):
        parser.error('An exact lowercase commit SHA is required.')
    repo = next(p for p in Path(__file__).resolve().parents if (p / '.git').exists())

    def git_file(commit, path):
        return subprocess.check_output(['git', '-C', str(repo), 'show', f'{commit}:{path}'])

    source = git_file(TEMPLATE_COMMIT, 'server/flask_app/scripts/pi/deploy_ui_eac8b09/deploy_ui.py').decode()

    def replace(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError('Installer template changed; review before building.')
        source = source.replace(old, new)

    replace(f'COMMIT = "{OLD_SOURCE}"', f'COMMIT = "{args.commit}"')
    replace('BASE = "b2e103788814bbd5308d70160eb23b31abdb84ef"', f'BASE = "{OLD_SOURCE}"')
    replace('OLD_NAME = "flask_web_b2e1037"', 'OLD_NAME = "flask_web_eac8b09"')
    replace('NEW_NAME = "flask_web_eac8b09"', f'NEW_NAME = "flask_web_{args.commit[:7]}"')
    history_files = []
    if subprocess.run(['git', '-C', str(repo), 'cat-file', '-e',
                       f'{args.commit}:server/flask_app/app/history_contract.py'],
                      stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0:
        history_files = ['app/history_contract.py', 'app/static/live_history.js']
    chart_files = []
    if subprocess.run(['git', '-C', str(repo), 'cat-file', '-e',
                       f'{args.commit}:server/flask_app/app/static/quality_chart.js'],
                      stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0:
        chart_files = ['app/static/quality_chart.js']
    statistics_files = []
    if subprocess.run(['git', '-C', str(repo), 'cat-file', '-e',
                       f'{args.commit}:server/flask_app/app/statistics_contract.py'],
                      stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0:
        statistics_files = ['app/statistics_contract.py', 'app/static/period_statistics.js',
                            'app/templates/_period_statistics.html']
    image_files = []
    if subprocess.run(['git', '-C', str(repo), 'cat-file', '-e',
                       f'{args.commit}:server/flask_app/app/static/inspection_images.js'],
                      stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0:
        image_files = ['app/static/inspection_images.js']
    equipment_page = subprocess.run(['git', '-C', str(repo), 'cat-file', '-e',
                                    f'{args.commit}:server/flask_app/app/templates/_workspace_equipment.html'],
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0
    templates = [name for name in ADDITIONS if equipment_page or name != '_workspace_equipment.html']
    replace('    "app/static/api_dashboard.css",',
            '    "app/quality_contract.py",\n' + ''.join(f'    "{name}",\n' for name in history_files + chart_files + statistics_files + image_files)
            + ''.join(f'    "app/templates/{name}",\n' for name in templates) + '    "app/static/api_dashboard.css",')
    if history_files:
        replace("if status != 200 or 'id=\"csv-dialog\"' in text or 'data-mode=\"live\"' not in text:",
                "if status != 200 or 'id=\"csv-dialog\"' not in text or 'data-mode=\"live\"' not in text:")
        replace('if web("/api/dashboard/export.csv")[0] != 501:',
                'if web("/api/dashboard/export.csv")[0] != 400:')
        replace('raise RuntimeError("Real export is not connected yet")',
                'raise RuntimeError("CSV input validation mismatch")')
        replace("assert client.get('/api/dashboard/export.csv').status_code==501",
                "assert client.get('/api/dashboard/export.csv').status_code==400")
        replace('"real_csv_connected": False', '"real_csv_connected": True')
        replace('"reboot_autostart": False}',
                '"reboot_autostart": False, "real_api_responses_verified": False}')
    replace('if (old / ".env").is_symlink() or (old / ".venv").is_symlink():\n        stop("Unexpected old config/runtime symlink.")',
            'if (old / ".env").is_symlink():\n        stop("Unexpected old config symlink.")\n'
            '    base_runtime = home / "flask_web_b2e1037" / ".venv"\n'
            '    if base_runtime.is_symlink() or base_runtime.resolve() != base_runtime or not base_runtime.is_dir() or (old / ".venv").resolve() != base_runtime:\n'
            '        stop("Existing runtime is not the previously verified b2e1037 runtime.")')
    replace('"연동 준비" not in text', '"업무 조회" not in text')
    replace('    for name in ("api_dashboard.css", "api_dashboard.js"):',
            '    for page, marker in (("operations", "work-order-form"), ("analytics", "workspace-defects"),\n'
            '                         ("alerts", "quality-alert-form"), ("equipment", "service-diagnostics"),\n'
            '                         ("criteria", "workspace-versions")):\n'
            '        status, body = web("/" + page)\n'
            '        if status != 200 or marker.encode() not in body:\n'
            '            raise RuntimeError("Workspace page mismatch: " + page)\n'
            '    for name in ("api_dashboard.css", "api_dashboard.js"):')
    if history_files:
        replace('    for name in ("api_dashboard.css", "api_dashboard.js"):',
                '    for name in ("api_dashboard.css", "api_dashboard.js", "live_history.js"):')
    if chart_files:
        if equipment_page:
            replace('("equipment", "service-diagnostics")', '("equipment", "equipment-from")')
        old_static = '    for name in ("api_dashboard.css", "api_dashboard.js"' + (', "live_history.js"' if history_files else '') + '):'
        replace(old_static, old_static[:-2] + ', "quality_chart.js"):')
    if not equipment_page:
        replace(', ("equipment", "service-diagnostics")', '')
    if statistics_files:
        old_static = '    for name in ("api_dashboard.css", "api_dashboard.js"' + (', "live_history.js"' if history_files else '') + (', "quality_chart.js"' if chart_files else '') + '):'
        replace(old_static, old_static[:-2] + ', "period_statistics.js"):')
    if image_files:
        old_static = '    for name in ("api_dashboard.css", "api_dashboard.js"' + (', "live_history.js"' if history_files else '') + (', "quality_chart.js"' if chart_files else '') + (', "period_statistics.js"' if statistics_files else '') + '):'
        replace(old_static, old_static[:-2] + ', "inspection_images.js"):')
    replace("for path in ('/','/inspections','/inspections/1'):",
            "for path in ('/','/inspections','/inspections/1','/operations','/analytics','/alerts'," +
            ("'/equipment'," if equipment_page else '') + "'/criteria'):")
    replace('print("Real CSV still requires the real history API. No API-readiness claim.")',
            'print("Workspace pages verified. Real API responses are not tested by this installer.")\n'
            '        print("Quality GET is wired; server activation/database readiness must be checked separately.")\n'
            '        print("History/CSV GET is wired; real server validation is separate. Period aggregate/event/rule APIs remain pending.")'
            if history_files else
            'print("Workspace pages verified. Real API responses are not tested by this installer.")\n'
            '        print("Quality GET is wired; server activation/database readiness must be checked separately.")\n'
            '        print("Real history/CSV/period aggregate/event/rule APIs remain separate work.")')
    if statistics_files:
        source = source.replace('Period aggregate/event/rule APIs remain pending.',
                                'Period statistics GET is wired; actual server validation is separate. Event/rule APIs remain pending.')
    ast.parse(source)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    installer = output / 'deploy_ui.py'
    installer.write_text(source, encoding='utf-8', newline='\n')
    definition = runpy.run_path(str(installer))
    contents = {name: ((args.commit + '\n').encode() if name == 'SOURCE_COMMIT.txt' else
                      git_file(args.commit, 'server/flask_app/' + name)) for name in sorted(definition['FILES'])}
    assert not any('preview_data' in name or 'history_export' in name for name in contents)
    manifest = {'commit': args.commit, 'profile': 'real-api-web-no-preview-fixtures',
                'files': {name: hashlib.sha256(data).hexdigest() for name, data in contents.items()}}
    archive = output / 'flask-ui.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as package:
        for name, data in contents.items():
            package.writestr(name, data)
        package.writestr('manifest.json', json.dumps(manifest, indent=2) + '\n')
    (output / 'package.sha256').write_text(hashlib.sha256(archive.read_bytes()).hexdigest() + '\n', encoding='ascii')
    definition['payload'](archive)
    print(f'PASS: {len(contents)} operational files from {args.commit}; no preview fixtures, SQL, credentials or DB tools.')
    print('PACKAGE: ' + str(output))
    print('This only built a local package. Pi has not been changed.')


if __name__ == '__main__':
    main()
