"""Build only the operational Flask files from the current reviewed working tree."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile
from deploy_office_ui import FILES, load_package


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output',type=Path,required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    contents = {name:(root/name).read_bytes() for name in sorted(FILES)}
    hashes = {name:hashlib.sha256(data).hexdigest() for name,data in contents.items()}
    tree_hash = hashlib.sha256(json.dumps(hashes,sort_keys=True).encode()).hexdigest()
    manifest = {'release_id':'office-20261022-'+tree_hash[:12],
                'source':'reviewed local working tree; not a Git commit',
                'profile':'read-only-api-web-no-preview-data','files':hashes}
    output = args.output.resolve()
    output.mkdir(parents=True,exist_ok=False)
    with zipfile.ZipFile(output/'flask-ui.zip','w',zipfile.ZIP_DEFLATED) as package:
        for name,data in contents.items():
            package.writestr(name,data)
        package.writestr('manifest.json',json.dumps(manifest,indent=2)+'\n')
    (output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    (output/'package.sha256').write_text(hashlib.sha256((output/'flask-ui.zip').read_bytes()).hexdigest()+'\n')
    (output/'deploy_office_ui.py').write_bytes(Path(__file__).with_name('deploy_office_ui.py').read_bytes())
    load_package(output)
    print(json.dumps({'release_id':manifest['release_id'],'files':len(FILES),'output':str(output)},indent=2))


if __name__=='__main__':
    main()
