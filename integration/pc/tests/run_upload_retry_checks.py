"""Device-free retry checks: Windows/MSVC, temporary disk fixtures, no API/COM."""
from pathlib import Path
import os
import subprocess
import tempfile
import uuid

source = Path(__file__).resolve().parent
root = source.parent
output = Path(tempfile.mkdtemp(prefix="mfc_upload_retry_checks_"))
vc = Path(os.environ.get("VSINSTALLDIR", r"C:\Program Files\Microsoft Visual Studio\2022\Community")) / "VC/Auxiliary/Build/vcvars64.bat"
if not vc.is_file():
    raise SystemExit("VS 2022 C++ build tools required; set VSINSTALLDIR if installed elsewhere.")
environment = {key.upper(): value for key, value in os.environ.items()}
for name in ("upload_retry_state_checks", "upload_recovery_checks"):
    script = output / (name + ".cmd")
    fixture = output / uuid.uuid4().hex
    script.write_text(
        f'@echo off\ncall "{vc}" >nul\n'
        f'cl /nologo /std:c++17 /EHsc /utf-8 /W4 /I "{root / "include"}" '
        f'"{source / (name + ".cpp")}" /Fo"{output / (name + ".obj")}" /Fe"{output / (name + ".exe")}"\n'
        f'if errorlevel 1 exit /b 1\n"{output / (name + ".exe")}" "{fixture}"\nexit /b %errorlevel%\n',
        encoding="utf-8",
    )
    result = subprocess.run(["cmd", "/c", str(script)], cwd=output, env=environment, capture_output=True)
    (output / (name + ".log")).write_bytes(result.stdout + result.stderr)
    print((result.stdout + result.stderr).decode("utf-8", "replace"))
    if result.returncode:
        raise SystemExit(result.returncode)
print("Logs and isolated fixtures:", output)
