"""FINAL-02 변경 범위·원본 보존 대조. Git 게시·장비 연결은 하지 않는다."""
from pathlib import Path
import hashlib
import json
import datetime
from final01_sources import git, sha

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'build/verification'
ALLOWED={
 'mfc/ManufacturingHMI/Models/MachineStatus.h',
 'mfc/ManufacturingHMI/Core/CDataManager.h','mfc/ManufacturingHMI/Core/CDataManager.cpp',
 'mfc/ManufacturingHMI/Core/CCommandManager.h','mfc/ManufacturingHMI/Core/CCommandManager.cpp',
 'mfc/ManufacturingHMI/Communication/CMegaBenchProtocol.h','mfc/ManufacturingHMI/Communication/CMegaBenchProtocol.cpp',
 'mfc/ManufacturingHMI/Communication/CSerialManager.h','mfc/ManufacturingHMI/Communication/CSerialManager.cpp',
 'mfc/ManufacturingHMI/Dialogs/CConfigDlg.h','mfc/ManufacturingHMI/Dialogs/CConfigDlg.cpp',
 'mfc/ManufacturingHMI/Dialogs/CManualDlg.cpp',
 'tests/integration/mfc_mega_serial_check.cpp','tests/integration/mfc_ui_integration_check.cpp',
 'integration/pc/tests/mfc_pipeline_checks.cpp',
 'AGENTS.md','README.md','PROJECT_STATUS.md','docs/HANDOFF.md','docs/PROJECT_PLAN.md',
 'docs/PROJECT_CONTEXT.md','docs/DECISIONS.md','docs/INTEGRATION_CHANGELOG.md','integration/pc/README.md',
}


def main():
    before=json.loads((OUT/'final02-before.json').read_text(encoding='utf-8'))
    originals=json.loads((OUT/'original-preservation-before.json').read_text(encoding='utf-8'))
    changed=[];errors=[]
    for name,expected in before['files'].items():
        file=ROOT/name
        if not file.is_file():errors.append('FINAL-01 파일 삭제: '+name);continue
        actual=sha(file)
        if actual!=expected:
            changed.append({'path':name,'before_sha256':expected,'after_sha256':actual})
            if name not in ALLOWED:errors.append('승인 범위 밖 변경: '+name)
    for source in originals['repositories']:
        path=Path(source['root'])
        if git(path,'rev-parse','HEAD').decode().strip()!=source['head']:errors.append('원본 HEAD 변경: '+str(path))
        if git(path,'branch','--show-current').decode().strip()!=source['branch']:errors.append('원본 브랜치 변경: '+str(path))
        if git(path,'status','--porcelain=v1','--untracked-files=all').decode()!=source['status']:errors.append('원본 상태 변경: '+str(path))
        if hashlib.sha256(git(path,'diff','--binary','HEAD')).hexdigest()!=source['diff_sha256']:errors.append('원본 diff 변경: '+str(path))
        index=Path(git(path,'rev-parse','--path-format=absolute','--git-path','index').decode().strip())
        if sha(index)!=source['index_sha256']:errors.append('원본 index 변경: '+str(path))
        for name,expected in source['files'].items():
            f=path/name
            if not f.is_file() or sha(f)!=expected:errors.append('원본 파일 변경: '+str(path/name))
    firmware=originals['arduino_v03']
    for name,expected in firmware['files'].items():
        f=Path(firmware['root'])/name
        if not f.is_file() or sha(f)!=expected:errors.append('v0.3 변경: '+name)
    if git(ROOT,'rev-parse','HEAD').decode().strip()!=before['head']:errors.append('통합 HEAD 변경')
    if git(ROOT,'branch','--show-current').decode().strip()!='codex/final-integration':errors.append('통합 브랜치 변경')
    if git(ROOT,'diff','--cached','--name-only').strip():errors.append('stage된 파일 존재')
    result={'recorded_at':datetime.datetime.now(datetime.timezone(datetime.timedelta(hours=9))).isoformat(),
            'phase':'FINAL-02','original_git_workspaces':len(originals['repositories']),
            'original_files':sum(len(x['files']) for x in originals['repositories']),
            'firmware_files':len(firmware['files']),'final01_baseline_files':len(before['files']),
            'unchanged_final01_files':len(before['files'])-len(changed),'changed':changed,'errors':errors,'passed':not errors}
    (OUT/'final02-preservation.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:v for k,v in result.items() if k!='changed'},ensure_ascii=False))
    if errors:raise SystemExit(1)


if __name__=='__main__':main()
