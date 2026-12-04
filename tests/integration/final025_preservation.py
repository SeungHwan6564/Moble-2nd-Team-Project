"""Check FINAL-02.5 scope against the pre-change snapshot and protected originals."""
from pathlib import Path
import datetime, hashlib, json, sys
from final01_sources import git, sha

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'build/verification'
ALLOWED=set('''
AGENTS.md README.md PROJECT_STATUS.md docs/HANDOFF.md docs/PROJECT_PLAN.md docs/PROJECT_CONTEXT.md docs/DECISIONS.md docs/INTEGRATION_CHANGELOG.md integration/pc/README.md
mfc/ManufacturingHMI/Core/CDataManager.h mfc/ManufacturingHMI/Core/CDataManager.cpp
mfc/ManufacturingHMI/Core/CCommandManager.cpp mfc/ManufacturingHMI/Core/COperatorManagement.h
mfc/ManufacturingHMI/Core/CVisionIntegration.h mfc/ManufacturingHMI/Core/CVisionIntegration.cpp
mfc/ManufacturingHMI/Communication/CApiClient.h mfc/ManufacturingHMI/Communication/CApiClient.cpp
mfc/ManufacturingHMI/Models/CurrentInspection.h
mfc/ManufacturingHMI/Dialogs/CConfigDlg.h mfc/ManufacturingHMI/Dialogs/CConfigDlg.cpp
mfc/ManufacturingHMI/Dialogs/CJobRecipeDlg.h mfc/ManufacturingHMI/Dialogs/CJobRecipeDlg.cpp
mfc/ManufacturingHMI/Dialogs/CMonitoringDlg.cpp
mfc/ManufacturingHMI/ManufacturingHMI.rc mfc/ManufacturingHMI/ManufacturingHMI.vcxproj mfc/ManufacturingHMI/MfcUiIntegrationChecks.vcxproj
integration/pc/include/IntegrationPipeline.h integration/pc/src/IntegrationPipeline.cpp integration/pc/config/mfc.example.ini
integration/pc/tests/mfc_pipeline_checks.cpp integration/pc/tests/run_mfc_checks.cmd integration/pc/tests/run_storage_stack.py
tests/integration/final02_control_check.cpp tests/integration/run_final02_checks.cmd tests/integration/mfc_ui_integration_check.cpp
'''.split())

def main():
    baseline=json.loads((OUT/'final025-before.json').read_text(encoding='utf-8'))
    originals=json.loads((OUT/'original-preservation-before.json').read_text(encoding='utf-8'))
    errors=[];changes=[]
    for name,before in baseline['files'].items():
        file=ROOT/name
        if not file.is_file():errors.append('Deleted FINAL02 baseline file: '+name);continue
        after=sha(file)
        if before!=after:
            changes.append(dict(path=name,before_sha256=before,after_sha256=after))
            if name not in ALLOWED:errors.append('Outside FINAL025 scope: '+name)
    for source in originals['repositories']:
        path=Path(source['root'])
        if git(path,'rev-parse','HEAD').decode().strip()!=source['head']:errors.append('Original HEAD changed: '+str(path))
        if git(path,'branch','--show-current').decode().strip()!=source['branch']:errors.append('Original branch changed: '+str(path))
        if git(path,'status','--porcelain=v1','--untracked-files=all').decode()!=source['status']:errors.append('Original status changed: '+str(path))
        if hashlib.sha256(git(path,'diff','--binary','HEAD')).hexdigest()!=source['diff_sha256']:errors.append('Original diff changed: '+str(path))
        index=Path(git(path,'rev-parse','--path-format=absolute','--git-path','index').decode().strip())
        if sha(index)!=source['index_sha256']:errors.append('Original index changed: '+str(path))
        for name,expected in source['files'].items():
            file=path/name
            if not file.is_file() or sha(file)!=expected:errors.append('Original file changed: '+str(file))
    firmware=originals['arduino_v03']
    for name,expected in firmware['files'].items():
        file=Path(firmware['root'])/name
        if not file.is_file() or sha(file)!=expected:errors.append('v0.3 changed: '+name)
    if git(ROOT,'rev-parse','HEAD').decode().strip()!='4758be3c22d664cb00632578b6616f0066e1a565':errors.append('Final HEAD changed')
    if git(ROOT,'branch','--show-current').decode().strip()!='codex/final-integration':errors.append('Final branch changed')
    if git(ROOT,'diff','--cached','--name-only').strip():errors.append('Index has staged changes')
    result=dict(phase='FINAL-02.5',at=datetime.datetime.now(datetime.timezone(datetime.timedelta(hours=9))).isoformat(),
                baseline_files=len(baseline['files']),changes=changes,unchanged_baseline_files=len(baseline['files'])-len(changes),
                original_workspaces=len(originals['repositories']),original_files=sum(len(x['files']) for x in originals['repositories']),
                firmware_files=len(firmware['files']),errors=errors,passed=not errors)
    (OUT/'final025-preservation.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:v for k,v in result.items() if k!='changes'},ensure_ascii=False))
    if errors:sys.exit(1)

if __name__=='__main__':main()
