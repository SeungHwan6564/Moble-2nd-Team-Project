"""현재 승인 후보의 출처·원본 보존을 검사한다. Git/장비/네트워크를 사용하지 않는다."""
from pathlib import Path
import argparse
import datetime
import hashlib
import json
import re

ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'docs/UI_MCU_BASELINE_20261023.json'
INDEX=ROOT/'docs/UI_MCU_SOURCES_20261023.json'
META={'docs/UI_MCU_SOURCES_20261023.json','docs/UI_MCU_CHANGES_20261023.md'}
PROTECTED=('arduino/','sorting/','vision/','server/','integration/pc/src/',
    'integration/pc/include/','integration/pc/config/',
    'mfc/ManufacturingHMI/Communication/','mfc/ManufacturingHMI/Core/CVisionIntegration',
    'mfc/ManufacturingHMI/Core/CInspectionWorker','mfc/ManufacturingHMI/Core/COperatorManagement',
    'mfc/ManufacturingHMI/Models/CurrentInspection')
EXCLUDED={'.git','.vs','build','bin','obj','debug','release','x64','__pycache__','.pytest_cache'}
LAYOUT=ROOT/'tests/fixtures/source_layout_20261023.json'

def preserved_path(relative):
    """Resolve pre-layout evidence without replacing the historical manifests."""
    if LAYOUT.exists():
        moves=json.loads(LAYOUT.read_text(encoding='utf-8'))['moves']
        relative=next((m['to'] for m in moves if m['from']==relative),relative)
    return ROOT/relative

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def current_paths():
    return {p.relative_to(ROOT).as_posix():p for p in ROOT.rglob('*') if p.is_file()
        and not any(x.lower() in EXCLUDED for x in p.relative_to(ROOT).parts)
        # Per-PC settings are intentionally excluded by the shared .gitignore.
        and not (p.relative_to(ROOT).as_posix().startswith('integration/pc/config/')
                 and p.name.endswith('.local.ini'))}

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--capture',action='store_true');args=parser.parse_args()
    b=json.loads(BASE.read_text(encoding='utf-8'));source=(ROOT/b['source_relative']).resolve()
    original={f['path']:f for f in b['files']};paths=current_paths()
    source_changes=[p for p,f in original.items() if digest(source/p)!=f['sha256']]
    protected=[p for p in original if p.startswith(PROTECTED)]
    protected_changes=[p for p in protected if not preserved_path(p).is_file() or digest(preserved_path(p))!=original[p]['sha256']]
    assert not source_changes,source_changes
    manual_base=ROOT/'docs/MANUAL_CONTROL_BASELINE_20261023.json'
    approved={}
    if manual_base.exists():
        manual=json.loads(manual_base.read_text(encoding='utf-8'))
        approved={f['path']:f for f in manual['approved_existing_changes']}
        # Explicit per-file approval, not a blanket relaxation of the old protection.
        assert set(approved)=={'mfc/ManufacturingHMI/Communication/CSerialManager.cpp','mfc/ManufacturingHMI/Communication/CSerialManager.h'}
        assert all(original[p]['sha256']==f['before_sha256'] for p,f in approved.items())
        v03=(ROOT/manual['source_relative']).resolve();candidate=ROOT/manual['candidate']
        allowed_v03={'arduino/integration/main_aux_sorting/MainAuxController.cpp',
            'arduino/integration/main_aux_sorting/compile.ps1', # deployment: reject wrong sibling source dependencies
            'tests/final_handoff/run_checks.cmd',
            'tests/final_handoff/README.md'} # approved canonical path documentation
        for f in manual['source_files']:
            assert digest(v03/f['path'])==f['sha256'],f['path']
            if f['path'] not in allowed_v03:
                relative=(candidate/f['path']).relative_to(ROOT).as_posix()
                assert digest(preserved_path(relative))==f['sha256'],f['path']
    assert not set(protected_changes)-set(approved),protected_changes
    if args.capture:
        zip_rows={f['path']:f for f in b['zip_source_files']};rows=[]
        for p,path in sorted(paths.items()):
            if p in META:continue
            h=digest(path);prior=original.get(p);z=zip_rows.get(p.removeprefix('mfc/')) if p.startswith('mfc/ManufacturingHMI/') else None
            if prior and h==prior['sha256']:continue
            row={'path':p,'status':'modified' if prior else 'added','sha256':h,
                'before_sha256':prior['sha256'] if prior else None,
                'zip_sha256':z['sha256'] if z else None,
                'source':('ZIP exact' if h==z['sha256'] else 'ZIP UI + integrated runtime / documented merge')
                    if z else 'integrated baseline + current request'}
            if path.suffix.lower() in {'.cpp','.h'}:
                row['functions']=sorted(set(re.findall(r'\b([A-Z]\w*::[A-Za-z_]\w*)\s*\(',path.read_text(encoding='utf-8-sig'))))
            rows.append(row)
        result={'at':datetime.datetime.now().astimezone().isoformat(),'baseline':BASE.name,
            'changed_or_added':rows,'metadata_not_self_hashed':sorted(META),
            'preservation':{'original_files_checked':len(original),'original_changes':source_changes,
                'protected_files_checked':len(protected),'protected_changes':protected_changes,
                'approved_manual_transport_changes':sorted(approved)},
            'physical_hardware':False,'operational_writes':False,'git_publish':False}
        INDEX.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
        change_doc=ROOT/'docs/UI_MCU_CHANGES_20261023.md'
        text=change_doc.read_text(encoding='utf-8');start=text.index('| 파일 |');end=text.index('\n## 주요 수정',start)
        table=['| 파일 | 구분 | 출처 |','| --- | --- | --- |']
        table += [f"| `{f['path']}` | {f['status']} | {f['source']} |" for f in rows]
        table += [f'| `{p}` | generated metadata | 출처 명세 자체·목록 (자기 해시 제외) |' for p in sorted(META)]
        change_doc.write_text(text[:start]+'\n'.join(table)+'\n'+text[end:],encoding='utf-8')
    result=json.loads(INDEX.read_text(encoding='utf-8'));rows=result['changed_or_added']
    drift=[f['path'] for f in rows if f['path'] not in paths or digest(paths[f['path']])!=f['sha256']]
    assert not drift,drift
    known=set(original)|set(META)|{f['path'] for f in rows}
    unknown=set(paths)-known
    assert not unknown,sorted(unknown)
    print(json.dumps({'original_preserved':len(original),'protected_preserved':len(protected)-len(protected_changes),
        'approved_manual_transport_changes':protected_changes,
        'candidate_files_verified':len(rows),'drift':drift,'no_git_or_device_access':True},ensure_ascii=False))

if __name__=='__main__':main()
