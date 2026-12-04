#!/usr/bin/env python3
"""Build the fixed real-web release from Git; excludes configs, DB tools and preview data."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import zipfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path, help="New local output directory; must not already exist.")
    args = parser.parse_args()
    script = Path(__file__).resolve()
    repo = next(parent for parent in script.parents if (parent / ".git").exists())
    definition = runpy.run_path(str(script.with_name("deploy_ui.py")))
    commit = definition["COMMIT"]
    contents = {}
    for name in sorted(definition["FILES"]):
        contents[name] = ((commit + "\n").encode() if name == "SOURCE_COMMIT.txt" else
                          subprocess.check_output(["git", "-C", str(repo), "show",
                                                   f"{commit}:server/flask_app/{name}"]))
    assert not any("preview_data" in name or "history_export" in name for name in contents)
    manifest = {"commit": commit, "profile": "real-api-web-no-preview-fixtures",
                "files": {name: hashlib.sha256(content).hexdigest() for name, content in contents.items()}}
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    archive_path = output / "flask-ui.zip"
    with zipfile.ZipFile(archive_path, "w", zipfile.ZIP_DEFLATED) as archive:
        for name, content in contents.items():
            archive.writestr(name, content)
        archive.writestr("manifest.json", json.dumps(manifest, indent=2) + "\n")
    (output / "package.sha256").write_text(hashlib.sha256(archive_path.read_bytes()).hexdigest() + "\n", encoding="ascii")
    shutil.copyfile(script.with_name("deploy_ui.py"), output / "deploy_ui.py")
    definition["payload"](archive_path)
    print(f"PASS: {len(contents)} operational files from {commit}; no preview fixtures or private settings.")
    print("PACKAGE: " + str(output))


if __name__ == "__main__":
    main()
