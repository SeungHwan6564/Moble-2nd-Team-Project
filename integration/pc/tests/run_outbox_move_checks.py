"""Check actual Windows outbox locks using the already built PC library; no HTTP."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
OUT = Path(tempfile.mkdtemp(prefix='mfc_outbox_move_'))
VC = Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat')
CV = Path(os.environ.get('OpenCvRoot', r'C:\opencv\build'))
library = ROOT / 'build/pc/Release/pc_integration.lib'
if not library.is_file():
    raise SystemExit('Build integration/pc/build.ps1 -Configuration Release first.')
script = OUT / 'build.cmd'
script.write_text(f'@echo off\ncall "{VC}" >nul\n'
    f'cl /nologo /std:c++17 /EHsc /MD /utf-8 /W4 /I"{ROOT / "vision/runtime"}" /I"{CV / "include"}" '
    f'"{ROOT / "integration/pc/tests/outbox_move_checks.cpp"}" /Fe"{OUT / "outbox_move_checks.exe"}" '
    f'/link "{library}" /LIBPATH:"{CV / "x64/vc16/lib"}" opencv_world4130.lib bcrypt.lib ole32.lib winhttp.lib\n'
    'exit /b %errorlevel%\n', encoding='utf-8')
environment = {key.upper(): value for key, value in os.environ.items()}
environment['PATH'] = str(CV / 'x64/vc16/bin') + os.pathsep + environment.get('PATH', '')
build = subprocess.run(['cmd', '/c', str(script)], cwd=OUT, env=environment, capture_output=True)
(OUT / 'build.log').write_bytes(build.stdout + build.stderr)
if build.returncode:
    print((build.stdout + build.stderr).decode('utf-8', 'replace'))
    raise SystemExit(build.returncode)
run = subprocess.run([str(OUT / 'outbox_move_checks.exe'), str(OUT / 'new-fixture')],
                     cwd=OUT, env=environment, capture_output=True, timeout=20)
(OUT / 'result.log').write_bytes(run.stdout + run.stderr)
print((run.stdout + run.stderr).decode('utf-8', 'replace'))
print('Isolated fixture and logs:', OUT)
raise SystemExit(run.returncode)
